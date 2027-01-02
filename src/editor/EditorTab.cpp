#include "editor/EditorTab.h"

#include "editor/CodeFont.h"
#include "editor/Autocomplete.h"
#include "editor/EditorAccessibility.h"
#include "editor/LexerFactory.h"
#include "editor/MultiCursor.h"
#include "editor/SnippetLibrary.h"
#include "editor/SnippetSession.h"
#include "ui/ToolTip.h"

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
#include <QToolTip>

#include <algorithm>
#include <limits>

EditorTab::EditorTab(QWidget *parent)
    : QsciScintilla(parent)
{
    EditorAccessibility::install();
    // Pas de curseur à la molette (WheelFocus de Scintilla) : on lit l'autre colonne sans quitter la sienne.
    setFocusPolicy(Qt::StrongFocus);
    setUtf8(true);
    setEolMode(EolUnix);
    setAutoIndent(true);
    setBackspaceUnindents(true);
    setTabIndents(true);
    // Marge des changements Git : toujours là, pour que le texte ne bouge pas.
    setMarginWidth(1, 4);
    setMarginType(1, SymbolMargin);
    setMarginMarkerMask(1, 1 << AddedMarker | 1 << ModifiedMarker | 1 << DeletedMarker);
    for (int marker : {AddedMarker, ModifiedMarker, DeletedMarker})
        markerDefine(FullRectangle, marker);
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
            [this](int position, int type, const char *text, int length, int, int, int, int, int, int) {
                if (!(type & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT)))
                    return;
                m_autocomplete->markDirty();
                if (type & SC_MOD_INSERTTEXT)
                    fitMeasureCache(position, text, length);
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
    // Message d'un problème au survol.
    SendScintilla(SCI_SETMOUSEDWELLTIME, 400);
    connect(this, &QsciScintillaBase::SCN_DWELLSTART, this, [this](int position, int x, int y) {
        const QString text = position < 0 ? QString() : problemTextAt(position);
        if (!text.isEmpty())
            QToolTip::showText(viewport()->mapToGlobal(QPoint(x, y)), ToolTip::plain(text), this);
    });
    connect(this, &QsciScintillaBase::SCN_DWELLEND, this, [] { QToolTip::hideText(); });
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

    const QString typed = event->text();
    const bool printable = !typed.isEmpty() && typed.front().isPrint();
    // Raccourci sans commande (alt-shift-c, ctrl-²) : QScintilla écrirait son caractère. Ctrl et
    // Alt ensemble : AltGr, une vraie frappe.
    if (printable && mods.testFlag(Qt::ControlModifier) != mods.testFlag(Qt::AltModifier)
        && !standardCommands()->boundTo(QKeyCombination(mods, Qt::Key(key)).toCombined())) {
        event->accept();
        return;
    }

    QsciScintilla::keyPressEvent(event);

    if (printable && !(mods & (Qt::ControlModifier | Qt::AltModifier)))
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

void EditorTab::goTo(int line, int column)
{
    line = std::clamp(line, 0, std::max(0, lines() - 1));
    const auto l = static_cast<unsigned long>(line);
    const long end = SendScintilla(SCI_GETLINEENDPOSITION, l);
    const long target = SendScintilla(SCI_POSITIONRELATIVE, SendScintilla(SCI_POSITIONFROMLINE, l), std::max(0, column));
    SendScintilla(SCI_ENSUREVISIBLE, l);
    // Colonne trop grande : fin de la ligne (0 : au-delà du document).
    SendScintilla(SCI_GOTOPOS, static_cast<unsigned long>(target > end || (target == 0 && column > 0) ? end : target));
    // Une ligne hors de la vue arrive au milieu, pas au bord.
    const long visible = SendScintilla(SCI_VISIBLEFROMDOCLINE, l);
    const long first = SendScintilla(SCI_GETFIRSTVISIBLELINE);
    const long shown = SendScintilla(SCI_LINESONSCREEN);
    if (visible < first + 2 || visible > first + shown - 3)
        SendScintilla(SCI_SETFIRSTVISIBLELINE, static_cast<unsigned long>(std::max(0L, visible - shown / 2)));
}

void EditorTab::setProblems(const QList<LintProblem> &problems)
{
    const long length = SendScintilla(SCI_GETLENGTH);
    for (int i = 0; i < 3 && !m_problems.isEmpty(); ++i) {
        SendScintilla(SCI_SETINDICATORCURRENT, static_cast<unsigned long>(ProblemIndicator + i));
        SendScintilla(SCI_INDICATORCLEARRANGE, 0UL, length);
    }
    m_problems.clear();
    // Ligne et colonne en caractères → octets ; hors du texte : fin de la ligne.
    auto position = [this](int line, int column) {
        if (line >= lines())
            return SendScintilla(SCI_GETLENGTH);
        const auto l = static_cast<unsigned long>(line);
        const long start = SendScintilla(SCI_POSITIONFROMLINE, l);
        const long end = SendScintilla(SCI_GETLINEENDPOSITION, l);
        // Un caractère fait au moins un octet : inutile de compter plus loin que la ligne.
        if (column >= end - start)
            return end;
        return std::min(end, SendScintilla(SCI_POSITIONRELATIVE, static_cast<unsigned long>(start), column));
    };
    for (const LintProblem &problem : problems) {
        LocatedProblem located{position(problem.line, problem.column), position(problem.endLine, problem.endColumn), problem};
        // Étendue vide : un caractère, sinon rien ne serait visible (le dernier en fin de ligne).
        if (located.end <= located.start) {
            const long lineEnd = position(problem.line, std::numeric_limits<int>::max());
            const long lineStart = position(problem.line, 0);
            if (located.start < lineEnd)
                located.end = SendScintilla(SCI_POSITIONAFTER, located.start);
            else if (lineStart < located.start) {
                located.end = located.start;
                located.start = SendScintilla(SCI_POSITIONBEFORE, located.start);
            } else if (located.start < SendScintilla(SCI_GETLENGTH)) {
                // Ligne vide : son saut de ligne.
                located.end = SendScintilla(SCI_POSITIONAFTER, located.start);
            } else if (located.start > 0) {
                // Ligne vide en fin de fichier : le saut de ligne qui précède.
                located.end = located.start;
                located.start = SendScintilla(SCI_POSITIONBEFORE, located.start);
            }
        }
        m_problems << located;
        SendScintilla(SCI_SETINDICATORCURRENT, static_cast<unsigned long>(ProblemIndicator + static_cast<int>(problem.severity)));
        SendScintilla(SCI_INDICATORFILLRANGE, static_cast<unsigned long>(located.start), located.end - located.start);
    }
}

const LintProblem *EditorTab::goToProblem(int step)
{
    if (m_problems.isEmpty())
        return nullptr;
    // Où mène un problème : son début, sauf souligné sur la ligne d'avant (ligne vide en fin
    // de fichier) : le début de sa ligne, ramenée au texte.
    auto arrival = [this](const LocatedProblem &p) {
        const long problemLine = std::clamp<long>(p.problem.line, 0, lines() - 1);
        if (SendScintilla(SCI_LINEFROMPOSITION, static_cast<unsigned long>(p.start)) < problemLine)
            return SendScintilla(SCI_POSITIONFROMLINE, static_cast<unsigned long>(problemLine));
        return p.start;
    };
    const long caret = SendScintilla(SCI_GETCURRENTPOS);
    const LocatedProblem *target = nullptr;
    if (step > 0) {
        for (const LocatedProblem &p : std::as_const(m_problems)) {
            if (arrival(p) > caret) {
                target = &p;
                break;
            }
        }
        if (!target)
            target = &m_problems.constFirst();
    } else {
        for (const LocatedProblem &p : std::as_const(m_problems)) {
            if (arrival(p) < caret)
                target = &p;
        }
        if (!target)
            target = &m_problems.constLast();
    }
    const long position = arrival(*target);
    const long line = SendScintilla(SCI_LINEFROMPOSITION, static_cast<unsigned long>(position));
    const long start = SendScintilla(SCI_POSITIONFROMLINE, static_cast<unsigned long>(line));
    goTo(static_cast<int>(line), static_cast<int>(SendScintilla(SCI_COUNTCHARACTERS, static_cast<unsigned long>(start), position)));
    return &target->problem;
}

QString EditorTab::problemTextAt(long position) const
{
    QStringList lines;
    for (const LocatedProblem &p : m_problems) {
        // Le souligné fait foi : il suit le texte depuis l'analyse.
        const auto indicator = static_cast<unsigned long>(ProblemIndicator + static_cast<int>(p.problem.severity));
        if (position >= p.start && position < p.end && SendScintilla(SCI_INDICATORVALUEAT, indicator, position))
            lines << (p.problem.code.isEmpty() ? p.problem.message : QObject::tr("%1 : %2").arg(p.problem.code, p.problem.message));
    }
    return lines.join(QLatin1Char('\n'));
}

void EditorTab::setChanges(const QList<LineDiff::Hunk> &hunks)
{
    if (hunks == m_changes && hunks.isEmpty())
        return;
    for (int marker : {AddedMarker, ModifiedMarker, DeletedMarker})
        markerDeleteAll(marker);
    m_changes = hunks;
    for (const LineDiff::Hunk &h : hunks) {
        if (h.newCount == 0)
            markerAdd(std::max(0, h.newStart - 1), DeletedMarker);
        // Autant de lignes modifiées que d'anciennes, le reste est ajouté.
        for (int i = 0; i < h.newCount; ++i)
            markerAdd(h.newStart + i, i < h.oldCount ? ModifiedMarker : AddedMarker);
    }
}

void EditorTab::replaceLines(int first, int count, const QStringList &lines)
{
    const QByteArray eol = eolMode() == EolWindows ? "\r\n" : eolMode() == EolMac ? "\r" : "\n";
    QByteArray text = lines.join(QLatin1Char('\n')).toUtf8().replace('\n', eol);
    const int total = this->lines();
    auto startOf = [this](int line) { return SendScintilla(SCI_POSITIONFROMLINE, static_cast<unsigned long>(line)); };
    const long length = SendScintilla(SCI_GETLENGTH);
    long from = first < total ? startOf(first) : length;
    long to = from;
    if (count > 0 && !lines.isEmpty()) {
        to = SendScintilla(SCI_GETLINEENDPOSITION, static_cast<unsigned long>(first + count - 1));
    } else if (count > 0) {
        // Lignes retirées avec leur saut de ligne : le suivant, ou le précédent en fin de texte.
        if (first + count < total) {
            to = startOf(first + count);
        } else {
            to = length;
            if (first > 0)
                from = SendScintilla(SCI_GETLINEENDPOSITION, static_cast<unsigned long>(first - 1));
        }
    } else if (!lines.isEmpty()) {
        text = first < total ? QByteArray(text + eol) : QByteArray(eol + text);
    }
    SendScintilla(SCI_BEGINUNDOACTION);
    SendScintilla(SCI_SETTARGETRANGE, static_cast<unsigned long>(from), to);
    SendScintilla(SCI_REPLACETARGET, static_cast<unsigned long>(text.size()), text.constData());
    SendScintilla(SCI_ENDUNDOACTION);
    goTo(std::min(first, this->lines() - 1));
}

void EditorTab::setReservedKeys(const QList<QKeySequence> &keys)
{
    // Première frappe seulement : une séquence commencée, Qt donne la suite aux raccourcis
    // sans consulter l'éditeur. Réserver « down » pour « alt-g down » couperait la flèche.
    QList<int> reserved;
    for (const QKeySequence &seq : keys) {
        if (!seq.isEmpty())
            reserved << seq[0].toCombined();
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

QString EditorTab::readRange(long from, long to) const
{
    const long length = to - from;
    if (length <= 0)
        return {};
    QByteArray bytes(length + 1, Qt::Uninitialized);   // Scintilla ajoute un zéro
    SendScintilla(SCI_GETTEXTRANGE, from, to, bytes.data());
    return QString::fromUtf8(bytes.constData(), length);
}

void EditorTab::fitMeasureCache(long position, const char *text, int length)
{
    // Chaque frappe remesure toute la ligne, morceau par morceau. Les mesures sont gardées, mais
    // 1024 au plus : une ligne de JSON minifié les chasse toutes avant qu'elles ne resservent.
    const auto lineLength = [this](long at) {
        return SendScintilla(SCI_LINELENGTH, static_cast<unsigned long>(
            SendScintilla(SCI_LINEFROMPOSITION, static_cast<unsigned long>(at))));
    };
    long longest = std::max(lineLength(position), lineLength(position + length));
    const QByteArrayView inserted(text, text ? length : 0);
    for (qsizetype from = 0; inserted.size() - from > longest;) {   // lignes entières au milieu
        const qsizetype end = inserted.indexOf('\n', from);
        if (end < 0)
            break;
        longest = std::max(longest, static_cast<long>(end - from));
        from = end + 1;
    }
    if (longest < LongLine)
        return;
    const long wanted = std::min<long>(longest / 2, MaxMeasuredSegments);
    if (wanted <= m_measuredSegments)
        return;
    m_measuredSegments = std::min<long>(wanted * 2, MaxMeasuredSegments);   // marge : pas à chaque frappe
    SendScintilla(SCI_SETPOSITIONCACHE, static_cast<unsigned long>(m_measuredSegments));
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
    const TextEncoding::Decoded decoded = TextEncoding::decode(data);
    setEncodingState(decoded.encoding, decoded.invalid, decoded.bom);
    return decoded.text;
}

void EditorTab::setEncodingState(TextEncoding::Id encoding, bool invalidUtf8, bool bom)
{
    if (encoding == m_encoding && invalidUtf8 == m_invalidUtf8 && bom == m_bom)
        return;
    m_encoding = encoding;
    m_invalidUtf8 = invalidUtf8;
    m_bom = bom;
    Q_EMIT encodingChanged();
}

void EditorTab::setEncoding(TextEncoding::Id encoding)
{
    if (!m_invalidUtf8 && encoding != m_encoding)
        setEncodingState(encoding, false, false);
}

std::optional<QByteArray> EditorTab::encodedText(QString *error) const
{
    const QString content = text();
    qsizetype at = 0;
    std::optional<QByteArray> data = TextEncoding::encode(content, m_encoding, m_bom, &at);
    if (!data && error) {
        // Caractère hors du plan de base (emoji) : les deux moitiés ensemble.
        const QString character = content.mid(at, content.at(at).isHighSurrogate() ? 2 : 1);
        *error = tr("Le caractère « %1 » (ligne %2) n'existe pas en %3. Cliquer sur l'encodage dans la "
                    "barre d'état pour enregistrer en UTF-8.")
                     .arg(character).arg(content.left(at).count(QLatin1Char('\n')) + 1)
                     .arg(TextEncoding::name(m_encoding));
    }
    return data;
}

void EditorTab::replaceAllText(const QString &text)
{
    const QByteArray utf8 = text.toUtf8();
    const qsizetype oldSize = SendScintilla(SCI_GETLENGTH);
    const auto *old = static_cast<const char *>(SendScintillaPtrResult(SCI_GETCHARACTERPOINTER));
    // Lignes identiques au début et à la fin laissées en place : l'historique d'annulation garde
    // tout ce qui est remplacé, et un fichier réécrit sans cesse le ferait grossir sans fin.
    // Coupé seulement après un « \n » : ni caractère UTF-8 ni « \r\n » partagé en deux.
    const qsizetype shortest = std::min(oldSize, utf8.size());
    qsizetype head = 0;
    for (qsizetype i = 0; i < shortest && old[i] == utf8.at(i); ++i) {
        if (utf8.at(i) == '\n')
            head = i + 1;
    }
    qsizetype tail = 0;
    for (qsizetype i = 1; i <= shortest - head && old[oldSize - i] == utf8.at(utf8.size() - i); ++i) {
        // Le « \n » trouvé reste avant la coupure.
        if (utf8.at(utf8.size() - i) == '\n')
            tail = i - 1;
    }
    // Début commun suivi directement de la fin commune (lignes ajoutées ou retirées seulement).
    const qsizetype rest = shortest - head;
    if (std::equal(old + oldSize - rest, old + oldSize, utf8.cend() - rest))
        tail = rest;
    const qsizetype size = utf8.size() - head - tail;
    if (size == 0 && oldSize == head + tail)
        return;
    beginUndoAction();
    SendScintilla(SCI_SETTARGETRANGE, static_cast<unsigned long>(head), static_cast<long>(oldSize - tail));
    SendScintilla(SCI_REPLACETARGET, static_cast<unsigned long>(size), utf8.constData() + head);
    endUndoAction();
}

void EditorTab::setTextHidden(bool hidden)
{
    m_textHidden = hidden;
    // Qt remonte les barres de défilement au-dessus de la vue qui couvre le texte.
    SendScintilla(SCI_SETVSCROLLBAR, !hidden);
    SendScintilla(SCI_SETHSCROLLBAR, !hidden);
}

void EditorTab::restoreText(const QString &text, TextEncoding::Id encoding)
{
    beginUndoAction();
    replaceAllText(text);
    endUndoAction();
    setEncoding(encoding);
    updateLanguage();
}

bool EditorTab::load(const QString &path, QString *error)
{
    if (!QFile::exists(path)) {
        clear();
        setEncodingState(TextEncoding::Id::Utf8, false, false);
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
    replaceAllText(decode(data));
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
    return !wouldLoseBytes(m_filePath, error) && writeTo(m_filePath, error);
}

bool EditorTab::wouldLoseBytes(const QString &path, QString *error) const
{
    // Fichier disparu du disque : plus rien à protéger, autant garder le texte.
    if (!m_invalidUtf8 || !QFile::exists(path) || normalizedPath(path) != m_filePath)
        return false;
    if (error)
        *error = tr("Ce fichier est binaire ou d'un encodage inconnu : l'enregistrer abîmerait "
                    "les caractères affichés « \uFFFD ». Il n'a pas été modifié.\n"
                    "« Enregistrer sous » un autre nom en fait une copie en UTF-8, sans ces caractères.");
    return true;
}

bool EditorTab::saveAs(const QString &path, QString *error)
{
    if (wouldLoseBytes(path, error) || !writeTo(path, error))
        return false;
    setFilePath(normalizedPath(path));
    updateLanguage();   // l'extension a pu changer
    return true;
}

bool EditorTab::writeTo(const QString &path, QString *error)
{
    const std::optional<QByteArray> data = encodedText(error);
    if (!data)
        return false;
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
    if (file.write(*data) != data->size() || !file.commit()) {
        if (error)
            *error = file.errorString();
        file.cancelWriting();
        return false;
    }
    setModified(false);
    setDiskState(DiskState::Synced);
    setEncodingState(m_encoding, false, m_bom);
    Q_EMIT saved(normalizedPath(path));
    return true;
}

void EditorTab::relocate(const QString &path)
{
    setFilePath(normalizedPath(path));
    updateLanguage();   // l'extension a pu changer
}

void EditorTab::setFilePath(const QString &path)
{
    if (path == m_filePath)
        return;
    m_filePath = path;
    Q_EMIT filePathChanged(path);
}
