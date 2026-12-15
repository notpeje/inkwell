#include "editor/EditorTab.h"

#include "editor/CodeFont.h"
#include "editor/Autocomplete.h"
#include "editor/LexerFactory.h"
#include "editor/MultiCursor.h"
#include "editor/SnippetLibrary.h"
#include "editor/SnippetSession.h"

#include <QImage>
#include <QPainter>
#include <Qsci/qscicommand.h>
#include <Qsci/qscicommandset.h>
#include <Qsci/qscilexer.h>

#include <QContextMenuEvent>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QSaveFile>
#include <QStringDecoder>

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
    setFrameShape(QFrame::NoFrame);
    // Un espace entre les marges et le texte.
    SendScintilla(SCI_SETMARGINLEFT, 0UL, 8L);
    // Barre horizontale seulement si une ligne affichée dépasse (2000 px par défaut).
    setScrollWidth(1);
    setScrollWidthTracking(true);
    applySettings(m_settings, m_theme);

    MultiCursor::enable(this);
    m_multiCursor = std::make_unique<MultiCursor>(this);
    m_snippets = std::make_unique<SnippetSession>(this);
    m_autocomplete = std::make_unique<Autocomplete>(this);
    // Les champs d'un snippet suivent le texte ; annuler / rétablir met fin au snippet.
    connect(this, &QsciScintillaBase::SCN_MODIFIED, this,
            [this](int position, int type, const char *, int length, int, int, int, int, int, int) {
                if (!(type & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT)))
                    return;
                m_autocomplete->markDirty();
                if (type & (SC_PERFORMED_UNDO | SC_PERFORMED_REDO))
                    m_snippets->end();
                else if (type & SC_MOD_INSERTTEXT)
                    m_snippets->textInserted(position, length);
                else
                    m_snippets->textDeleted(position, length);
            });
    connect(this, &QsciScintilla::cursorPositionChanged, this, [this] { m_snippets->caretMoved(); });
    connect(this, &QsciScintilla::userListActivated, this,
            [this](int id, const QString &text) { m_autocomplete->choose(id, text); });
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

void EditorTab::setContextActions(const QList<QAction *> &actions)
{
    m_contextActions.clear();
    for (QAction *action : actions)
        m_contextActions << action;
}

std::unique_ptr<QMenu> EditorTab::contextMenu()
{
    // Seulement les actions ajoutées : couper, copier, coller… passent par le clavier.
    auto menu = std::make_unique<QMenu>();
    for (QAction *action : std::as_const(m_contextActions)) {
        if (action)
            menu->addAction(action);
    }
    return menu;
}

void EditorTab::contextMenuEvent(QContextMenuEvent *event)
{
    // Clic droit dans une marge : comportement de QScintilla (signal de marge).
    if (event->reason() == QContextMenuEvent::Mouse && !contextMenuNeeded(event->pos().x(), event->pos().y())) {
        QsciScintilla::contextMenuEvent(event);
        return;
    }
    const std::unique_ptr<QMenu> menu = contextMenu();
    if (!menu->isEmpty())
        menu->exec(event->globalPos());
    event->accept();
}

bool EditorTab::event(QEvent *event)
{
    if (event->type() == QEvent::ShortcutOverride) {
        const auto *key = static_cast<QKeyEvent *>(event);
        if (key->key() == Qt::Key_Escape && key->modifiers() == Qt::NoModifier
            && (isListActive() || m_snippets->isActive())) {
            event->accept();
            return true;
        }
    }
    return QsciScintilla::event(event);
}

void EditorTab::keyPressEvent(QKeyEvent *event)
{
    const int key = event->key();
    const Qt::KeyboardModifiers mods = event->modifiers() & ~Qt::KeypadModifier;
    const bool listOpen = isListActive();
    if (key == Qt::Key_Escape && mods == Qt::NoModifier && (listOpen || m_snippets->isActive())) {
        if (listOpen)
            cancelList();
        else
            m_snippets->end();
        event->accept();
        return;
    }
    // Tab : la liste ouverte la reçoit (choix) ; sinon champ suivant, sinon snippet.
    if (key == Qt::Key_Tab && mods == Qt::NoModifier && !listOpen
        && (m_snippets->nextField() || expandSnippet())) {
        event->accept();
        return;
    }
    if (key == Qt::Key_Backtab && !listOpen && m_snippets->previousField()) {
        event->accept();
        return;
    }

    QsciScintilla::keyPressEvent(event);

    const QString typed = event->text();
    if (!typed.isEmpty() && typed.front().isPrint() && !(mods & (Qt::ControlModifier | Qt::AltModifier)))
        m_autocomplete->textTyped(typed);
    else if (listOpen && (key == Qt::Key_Backspace || key == Qt::Key_Delete))
        m_autocomplete->textErased();
}

bool EditorTab::expandSnippet()
{
    if (!m_library || SendScintilla(SCI_GETSELECTIONS) != 1 || !SendScintilla(SCI_GETSELECTIONEMPTY))
        return false;
    int line = 0;
    int index = 0;
    getCursorPosition(&line, &index);
    const QString before = text(line).left(index);
    const auto entry = m_library->matchBefore(m_language, before);
    if (!entry)
        return false;
    const long caret = SendScintilla(SCI_GETCURRENTPOS);
    m_snippets->insert(entry->body, caret - entry->prefix.toUtf8().size(), caret);
    return true;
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
    return CodeFont::font(m_settings.fontFamily, m_settings.fontSize);
}

void EditorTab::applyStyle()
{
    const QFont font = editorFont();
    const int spacing = CodeFont::extraLineSpacing(font);
    setExtraAscent((spacing + 1) / 2);
    setExtraDescent(spacing / 2);
    if (m_lexer) {
        m_theme.applyToLexer(m_lexer, font);
        setLexer(m_lexer);   // recopie les styles du lexer dans Scintilla
        // `…` de JavaScript : chaînes, aussi sur plusieurs lignes (pas de réglage dans QsciLexer).
        if (m_language == QLatin1String("javascript"))
            SendScintilla(SCI_SETPROPERTY, "lexer.cpp.backquoted.strings", "1");
    } else {
        setLexer(nullptr);
        setFont(font);
    }
    // Le pliage n'a de sens qu'avec un lexer. Avant le thème : setFolding remet
    // les couleurs des marqueurs à leurs valeurs d'origine.
    setFolding(m_settings.folding && m_lexer ? BoxedTreeFoldStyle : NoFoldStyle, 2);
    // Après setLexer, qui réinitialise marges et accolades.
    m_theme.applyToEditor(this);
    applyFoldMarkers();
    setMarginsFont(font);
    m_lineNumberDigits = 0;   // la police a pu changer : recalculer la largeur
    updateLineNumberWidth();
}

void EditorTab::applyFoldMarkers()
{
    if (folding() == NoFoldStyle)
        return;
    const qreal ratio = devicePixelRatioF();
    constexpr int size = 12;
    auto chevron = [&](bool open) {
        QImage image(QSize(size, size) * ratio, QImage::Format_ARGB32);
        image.setDevicePixelRatio(ratio);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(m_theme.marginForeground, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        if (open)
            painter.drawPolyline(QPolygonF{QPointF(2.5, 4.5), QPointF(6, 8), QPointF(9.5, 4.5)});
        else
            painter.drawPolyline(QPolygonF{QPointF(4.5, 2.5), QPointF(8, 6), QPointF(4.5, 9.5)});
        return image;
    };
    SendScintilla(SCI_RGBAIMAGESETSCALE, static_cast<unsigned long>(qRound(ratio * 100)));
    const QImage open = chevron(true);
    const QImage closed = chevron(false);
    for (int marker : {SC_MARKNUM_FOLDEROPEN, SC_MARKNUM_FOLDEROPENMID})
        markerDefine(open, marker);
    for (int marker : {SC_MARKNUM_FOLDER, SC_MARKNUM_FOLDEREND})
        markerDefine(closed, marker);
    for (int marker : {SC_MARKNUM_FOLDERSUB, SC_MARKNUM_FOLDERTAIL, SC_MARKNUM_FOLDERMIDTAIL})
        markerDefine(Invisible, marker);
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
    // Fichier ordinaire seulement (lien suivi) : un tube nommé bloquerait l'ouverture, un
    // périphérique (/dev/zero) se lirait sans fin. Au-delà de MaxFileSize, refusé aussi.
    const QFileInfo info(path);
    if (!info.isFile()) {
        if (error)
            *error = tr("Ce n'est pas un fichier ordinaire");
        return false;
    }
    if (info.size() > MaxFileSize) {
        if (error)
            *error = tr("Fichier trop gros (plus de %1 Mo)").arg(MaxFileSize / (1024 * 1024));
        return false;
    }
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
    Q_EMIT eolModeChanged();
}

void EditorTab::setLineEndings(EolMode mode)
{
    beginUndoAction();
    convertEols(mode);
    endUndoAction();
    setEolMode(mode);
    Q_EMIT eolModeChanged();
}

QString EditorTab::decode(const QByteArray &data)
{
    // Le décodeur retire le BOM initial ; il est remis à l'enregistrement.
    QStringDecoder decoder(QStringDecoder::Utf8);
    QString text = decoder(data);
    setEncodingState(decoder.hasError(), data.startsWith("\xEF\xBB\xBF"));
    return text;
}

void EditorTab::setEncodingState(bool invalidUtf8, bool bom)
{
    if (invalidUtf8 == m_invalidUtf8 && bom == m_bom)
        return;
    m_invalidUtf8 = invalidUtf8;
    m_bom = bom;
    Q_EMIT encodingChanged();
}

bool EditorTab::load(const QString &path, QString *error)
{
    if (!QFile::exists(path)) {
        clear();
        setEncodingState(false, false);
    } else {
        QByteArray data;
        if (!readFile(path, &data, error))
            return false;
        setEolModeFrom(data);
        setText(decode(data));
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
    const QByteArray utf8 = decode(data).toUtf8();   // octets invalides remplacés, sans BOM
    SendScintilla(SCI_TARGETWHOLEDOCUMENT);
    SendScintilla(SCI_REPLACETARGET, static_cast<unsigned long>(utf8.size()), utf8.constData());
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
    QByteArray data = text().toUtf8();
    if (m_bom)
        data.prepend("\xEF\xBB\xBF");
    if (file.write(data) != data.size() || !file.commit()) {
        if (error)
            *error = file.errorString();
        file.cancelWriting();
        return false;
    }
    setModified(false);
    setDiskState(DiskState::Synced);
    setEncodingState(false, m_bom);   // le texte écrit est de l'UTF-8 valide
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
