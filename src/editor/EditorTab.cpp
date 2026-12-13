#include "editor/EditorTab.h"

#include "editor/LexerFactory.h"
#include "editor/MultiCursor.h"

#include <Qsci/qscicommand.h>
#include <Qsci/qscicommandset.h>
#include <Qsci/qscilexer.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QMouseEvent>
#include <QSaveFile>

#include <algorithm>

EditorTab::EditorTab(QWidget *parent)
    : QsciScintilla(parent)
{
    setUtf8(true);
    setEolMode(EolUnix);
    setAutoIndent(true);
    setBackspaceUnindents(true);
    setTabIndents(true);
    setMarginWidth(1, 0);   // marge des symboles : inutilisée pour l'instant
    setMarginType(0, NumberMargin);
    connect(this, &QsciScintilla::linesChanged, this, &EditorTab::updateLineNumberWidth);
    applySettings(m_settings, m_theme);

    MultiCursor::enable(this);
    m_multiCursor = std::make_unique<MultiCursor>(this);
    for (const QsciCommand *cmd : standardCommands()->commands())
        m_defaultCommandKeys << std::pair{cmd->key(), cmd->alternateKey()};
}

EditorTab::~EditorTab() = default;

void EditorTab::mousePressEvent(QMouseEvent *event)
{
    const QPoint p = event->position().toPoint();
    // Dans le texte seulement : la marge (numéros, pliage) garde son comportement.
    const bool inText = p.x() >= static_cast<int>(SendScintilla(SCI_GETMARGINLEFT))
                                     + static_cast<int>(SendScintilla(SCI_GETMARGINWIDTHN, 0UL))
                                     + static_cast<int>(SendScintilla(SCI_GETMARGINWIDTHN, 1UL))
                                     + static_cast<int>(SendScintilla(SCI_GETMARGINWIDTHN, 2UL));
    if (event->button() == Qt::LeftButton && event->modifiers() == Qt::ControlModifier && inText) {
        setFocus();
        m_multiCursor->toggleCaretAt(SendScintilla(SCI_POSITIONFROMPOINT, static_cast<unsigned long>(p.x()),
                                                   static_cast<long>(p.y())));
        event->accept();
        return;
    }
    QsciScintilla::mousePressEvent(event);
}

LineOps::CommentSyntax EditorTab::commentSyntax() const
{
    const LexerFactory::Language *lang = LexerFactory::language(m_language);
    if (!lang)
        return {};
    return {lang->lineComment, lang->blockStart, lang->blockEnd};
}

void EditorTab::setReservedKeys(const QList<QKeySequence> &keys)
{
    // Toutes les frappes d'une séquence : pendant « ctrl-k ctrl-d », Scintilla
    // recevrait aussi ctrl-d.
    QList<int> reserved;
    for (const QKeySequence &seq : keys) {
        for (int i = 0; i < seq.count(); ++i)
            reserved << seq[i].toCombined();
    }
    const QList<QsciCommand *> &cmds = standardCommands()->commands();
    for (qsizetype i = 0; i < cmds.size() && i < m_defaultCommandKeys.size(); ++i) {
        const auto [key, alt] = m_defaultCommandKeys.at(i);
        cmds.at(i)->setKey(reserved.contains(key) ? 0 : key);
        cmds.at(i)->setAlternateKey(reserved.contains(alt) ? 0 : alt);
    }
}

void EditorTab::applySettings(const EditorSettings &settings, const Theme &theme)
{
    m_settings = settings;
    m_theme = theme;

    setTabWidth(settings.tabWidth);
    setIndentationsUseTabs(!settings.softTabs);
    setIndentationGuides(settings.indentGuides);
    setCaretLineVisible(settings.highlightCurrentLine);
    setBraceMatching(settings.matchBraces ? SloppyBraceMatch : NoBraceMatch);
    setWhitespaceVisibility(settings.showWhitespace ? WsVisible : WsInvisible);
    setWrapMode(settings.wordWrap ? WrapWord : WrapNone);
    applyStyle();
}

QFont EditorTab::editorFont() const
{
    QFont font = m_settings.fontFamily.isEmpty() ? QFontDatabase::systemFont(QFontDatabase::FixedFont)
                                                 : QFont(m_settings.fontFamily);
    font.setStyleHint(QFont::Monospace);
    font.setPointSize(m_settings.fontSize);
    return font;
}

void EditorTab::applyStyle()
{
    const QFont font = editorFont();
    if (m_lexer) {
        m_theme.applyToLexer(m_lexer, font);
        setLexer(m_lexer);   // recopie les styles du lexer dans Scintilla
    } else {
        setLexer(nullptr);
        setFont(font);
    }
    // Le pliage n'a de sens qu'avec un lexer. Avant le thème : setFolding remet
    // les couleurs des marqueurs à leurs valeurs d'origine.
    setFolding(m_settings.folding && m_lexer ? BoxedTreeFoldStyle : NoFoldStyle, 2);
    // Après setLexer, qui réinitialise marges et accolades.
    m_theme.applyToEditor(this);
    setMarginsFont(font);
    m_lineNumberDigits = 0;   // la police a pu changer : recalculer la largeur
    updateLineNumberWidth();
}

void EditorTab::updateLineNumberWidth()
{
    if (!m_settings.showLineNumbers) {
        m_lineNumberDigits = 0;
        setMarginWidth(0, 0);
        return;
    }
    // Au moins 3 chiffres, pour éviter que la marge bouge sans arrêt sur les petits fichiers.
    const int digits = std::max(3, static_cast<int>(QString::number(lines()).size()));
    if (digits == m_lineNumberDigits)
        return;
    m_lineNumberDigits = digits;
    setMarginWidth(0, QString(digits + 1, QLatin1Char('9')));
}

void EditorTab::forceLanguage(const QString &id)
{
    if (!id.isEmpty() && !LexerFactory::language(id))
        return;
    m_forcedLanguage = id;
    m_languageForced = true;
    updateLanguage();
}

void EditorTab::clearForcedLanguage()
{
    if (!m_languageForced)
        return;
    m_forcedLanguage.clear();
    m_languageForced = false;
    updateLanguage();
}

void EditorTab::updateLanguage()
{
    QString id;
    if (m_languageForced)
        id = m_forcedLanguage;
    else if (!isUntitled())
        id = LexerFactory::languageForFile(m_filePath, text(0).trimmed());
    if (id == m_language && (m_lexer != nullptr) == !id.isEmpty())
        return;
    m_language = id;
    QsciLexer *old = m_lexer;
    m_lexer = LexerFactory::createLexer(id, this);
    applyStyle();          // détache l'ancien lexer
    if (old)
        old->deleteLater();
    Q_EMIT languageChanged(id);
}

QString EditorTab::normalizedPath(const QString &path)
{
    const QFileInfo info(path);
    const QString canonical = info.canonicalFilePath();   // vide si le fichier n'existe pas
    return canonical.isEmpty() ? QDir::cleanPath(info.absoluteFilePath()) : canonical;
}

QString EditorTab::displayName() const
{
    return isUntitled() ? tr("sans titre") : QFileInfo(m_filePath).fileName();
}

bool EditorTab::readFile(const QString &path, QByteArray *data, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = file.errorString();
        return false;
    }
    *data = file.readAll();
    return true;
}

void EditorTab::setEolModeFrom(const QByteArray &data)
{
    if (data.contains("\r\n"))
        setEolMode(EolWindows);
    else if (data.contains('\r') && !data.contains('\n'))
        setEolMode(EolMac);
    else
        setEolMode(EolUnix);
}

bool EditorTab::load(const QString &path, QString *error)
{
    if (!QFile::exists(path)) {
        clear();
    } else {
        QByteArray data;
        if (!readFile(path, &data, error))
            return false;
        setEolModeFrom(data);
        setText(QString::fromUtf8(data));
    }
    // Le chargement ne doit pas pouvoir être annulé (ctrl-z viderait le fichier).
    SendScintilla(SCI_EMPTYUNDOBUFFER);
    setModified(false);
    setFilePath(normalizedPath(path));
    setDiskState(DiskState::Synced);
    updateLanguage();
    return true;
}

bool EditorTab::reload(QString *error)
{
    if (isUntitled()) {
        if (error)
            *error = tr("Fichier sans titre.");
        return false;
    }
    QByteArray data;
    if (!readFile(m_filePath, &data, error))
        return false;

    int line = 0;
    int index = 0;
    getCursorPosition(&line, &index);
    const int firstLine = firstVisibleLine();

    // Remplacement de tout le texte comme une seule modification : ctrl-z rend la
    // version d'avant le rechargement (comme Pulsar).
    setEolModeFrom(data);
    SendScintilla(SCI_TARGETWHOLEDOCUMENT);
    SendScintilla(SCI_REPLACETARGET, static_cast<unsigned long>(data.size()), data.constData());
    setModified(false);

    line = std::min(line, std::max(0, lines() - 1));
    index = std::min(index, static_cast<int>(SendScintilla(SCI_LINELENGTH, static_cast<unsigned long>(line))));
    setCursorPosition(line, index);
    setFirstVisibleLine(firstLine);
    setDiskState(DiskState::Synced);
    updateLanguage();   // la ligne #! a pu changer
    return true;
}

void EditorTab::setDiskState(DiskState state)
{
    if (state == m_diskState)
        return;
    m_diskState = state;
    Q_EMIT diskStateChanged(state);
}

bool EditorTab::save(QString *error)
{
    if (isUntitled()) {
        if (error)
            *error = tr("Fichier sans titre : choisir un nom.");
        return false;
    }
    return writeTo(m_filePath, error);
}

bool EditorTab::saveAs(const QString &path, QString *error)
{
    if (!writeTo(path, error))
        return false;
    setFilePath(normalizedPath(path));
    updateLanguage();   // l'extension a pu changer
    return true;
}

bool EditorTab::writeTo(const QString &path, QString *error)
{
    // QSaveFile écrit dans un fichier temporaire puis le renomme : jamais de fichier
    // à moitié écrit. Repli en écriture directe si le dossier n'accepte pas de
    // fichier temporaire (fichier modifiable dans un dossier protégé).
    QSaveFile file(path);
    file.setDirectWriteFallback(true);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = file.errorString();
        return false;
    }
    const QByteArray data = text().toUtf8();
    if (file.write(data) != data.size() || !file.commit()) {
        if (error)
            *error = file.errorString();
        file.cancelWriting();
        return false;
    }
    setModified(false);
    setDiskState(DiskState::Synced);
    Q_EMIT saved(normalizedPath(path));
    return true;
}

void EditorTab::setFilePath(const QString &path)
{
    if (path == m_filePath)
        return;
    m_filePath = path;
    Q_EMIT filePathChanged(path);
}
