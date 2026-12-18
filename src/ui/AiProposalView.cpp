#include "ui/AiProposalView.h"

#include "editor/EditorTab.h"
#include "ui/AppStyle.h"
#include "ui/PanelHeader.h"

#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollBar>
#include <QVBoxLayout>

#include <algorithm>

namespace {

using Sci = QsciScintillaBase;

long bgr(const QColor &color)
{
    return color.red() | (color.green() << 8) | (color.blue() << 16);
}

// Mots, blancs et signes d'une ligne, avec leur début.
struct Tokens
{
    QStringList text;
    QList<int> start;
};

Tokens tokensOf(const QString &line)
{
    static const QRegularExpression token(QStringLiteral("\\w+|\\s+|[^\\w\\s]"),
                                          QRegularExpression::UseUnicodePropertiesOption);
    Tokens tokens;
    for (auto it = token.globalMatch(line); it.hasNext();) {
        const auto m = it.next();
        tokens.text << m.captured();
        tokens.start << static_cast<int>(m.capturedStart());
    }
    return tokens;
}

AiProposalView::Span spanOf(const Tokens &tokens, int line, int first, int count)
{
    const int start = tokens.start.at(first);
    const int last = first + count - 1;
    return {line, start, static_cast<int>(tokens.start.at(last) + tokens.text.at(last).size() - start)};
}

bool isBlank(const Tokens &tokens, int first, int count)
{
    for (int i = first; i < first + count; ++i) {
        if (!tokens.text.at(i).trimmed().isEmpty())
            return false;
    }
    return true;
}

// Position Scintilla (octets) d'un caractère d'une ligne.
long positionOf(EditorTab *editor, const QStringList &lines, int line, int column)
{
    return editor->SendScintilla(Sci::SCI_POSITIONFROMLINE, static_cast<unsigned long>(line))
           + lines.value(line).left(column).toUtf8().size();
}

} // namespace

AiProposalView::Marks AiProposalView::marks(const QString &original, const QString &proposal)
{
    Marks marks;
    const QStringList before = LineDiff::split(original);
    const QStringList after = LineDiff::split(proposal);
    marks.hunks = LineDiff::compute(before, after);
    for (const LineDiff::Hunk &h : std::as_const(marks.hunks)) {
        for (int i = 0; i < h.oldCount; ++i)
            marks.removedLines << h.oldStart + i;
        for (int i = 0; i < h.newCount; ++i)
            marks.addedLines << h.newStart + i;
        // Lignes changées deux à deux : les mots qui diffèrent.
        for (int i = 0; i < std::min(h.oldCount, h.newCount); ++i) {
            const int oldLine = h.oldStart + i;
            const int newLine = h.newStart + i;
            const Tokens a = tokensOf(before.at(oldLine));
            const Tokens b = tokensOf(after.at(newLine));
            for (const LineDiff::Hunk &w : LineDiff::compute(a.text, b.text)) {
                if (w.oldCount > 0 && !isBlank(a, w.oldStart, w.oldCount))
                    marks.removedWords << spanOf(a, oldLine, w.oldStart, w.oldCount);
                if (w.newCount > 0 && !isBlank(b, w.newStart, w.newCount))
                    marks.addedWords << spanOf(b, newLine, w.newStart, w.newCount);
            }
        }
    }
    return marks;
}

int AiProposalView::mapLine(const QList<LineDiff::Hunk> &hunks, int line, bool fromOriginal)
{
    int delta = 0;
    for (const LineDiff::Hunk &h : hunks) {
        const int from = fromOriginal ? h.oldStart : h.newStart;
        const int fromCount = fromOriginal ? h.oldCount : h.newCount;
        const int to = fromOriginal ? h.newStart : h.oldStart;
        const int toCount = fromOriginal ? h.newCount : h.oldCount;
        if (line < from)
            break;
        if (line < from + fromCount)
            return to + std::min(line - from, std::max(toCount - 1, 0));
        delta = (to + toCount) - (from + fromCount);
    }
    return std::max(line + delta, 0);
}

AiProposalView::AiProposalView(QWidget *parent)
    : QWidget(parent)
    , m_header(new PanelHeader(tr("Refuser"), this))
    , m_status(new QLabel(this))
    , m_view(new EditorTab(this))
    , m_accept(new QPushButton(tr("Accepter"), this))
    , m_reject(new QPushButton(tr("Refuser"), this))
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_header);
    layout->addWidget(m_status);
    layout->addWidget(m_view, 1);
    layout->addStretch();   // pris seulement quand la proposition est cachée

    m_header->setTitle(tr("Réécriture"));
    m_header->setClosable(false);
    m_header->addWidget(m_accept);
    m_header->addWidget(m_reject);
    m_accept->setToolTip(tr("Remplacer la note par la proposition (ctrl-entrée)"));
    m_reject->setToolTip(tr("Garder la note telle quelle (échap)"));
    m_status->setWordWrap(true);
    m_status->setTextFormat(Qt::PlainText);   // message d'un serveur : texte brut
    m_status->setContentsMargins(12, 12, 12, 12);
    m_status->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_status->hide();

    m_view->forceLanguage(QStringLiteral("markdown"));
    m_view->setReadOnly(true);
    m_view->hide();
    for (QWidget *widget : {static_cast<QWidget *>(m_view), static_cast<QWidget *>(m_accept),
                            static_cast<QWidget *>(m_reject), static_cast<QWidget *>(this)})
        widget->installEventFilter(this);
    setFocusPolicy(Qt::StrongFocus);

    connect(m_accept, &QPushButton::clicked, this, &AiProposalView::acceptRequested);
    connect(m_reject, &QPushButton::clicked, this, &AiProposalView::rejectRequested);
    connect(m_view->verticalScrollBar(), &QScrollBar::valueChanged, this, [this] { follow(false); });
}

AiProposalView::~AiProposalView()
{
    clearNote();
}

void AiProposalView::setTheme(const Theme &theme)
{
    m_theme = theme;
    m_view->applySettings(m_view->settings(), theme);
    if (m_note) {
        markNote();
        defineMarks(m_view, AddedMarker, AppStyle::blend(theme.background, theme.gitAdded, theme.isDark ? 0.22 : 0.16),
                    theme.gitAdded);
    }
}

void AiProposalView::showPending(const QString &title, const QString &origin)
{
    clear();
    m_header->setTitle(title);
    m_header->setSummary(origin);
    setStatus(tr("En attente de l'IA…"));
    m_accept->setEnabled(false);
    m_reject->setText(tr("Refuser"));
}

void AiProposalView::showProposal(EditorTab *note, const QString &original, const QString &proposal)
{
    clearNote();
    m_note = note;
    m_marks = marks(original, proposal);

    EditorSettings settings = note->settings();
    m_view->applySettings(settings, m_theme);
    m_view->setReadOnly(false);
    m_view->setText(proposal);
    m_view->setReadOnly(true);
    m_view->SendScintilla(Sci::SCI_EMPTYUNDOBUFFER);

    const QStringList after = LineDiff::split(proposal);
    defineMarks(m_view, AddedMarker, AppStyle::blend(m_theme.background, m_theme.gitAdded, m_theme.isDark ? 0.22 : 0.16),
                m_theme.gitAdded);
    for (int line : std::as_const(m_marks.addedLines))
        m_view->markerAdd(line, AddedMarker);
    m_view->SendScintilla(Sci::SCI_SETINDICATORCURRENT, static_cast<unsigned long>(WordIndicator));
    for (const Span &span : std::as_const(m_marks.addedWords)) {
        const long from = positionOf(m_view, after, span.line, span.start);
        const long to = positionOf(m_view, after, span.line, span.start + span.length);
        m_view->SendScintilla(Sci::SCI_INDICATORFILLRANGE, static_cast<unsigned long>(from), to - from);
    }
    markNote();

    // La note qui change rend la proposition périmée ; les deux vues défilent ensemble.
    m_noteConnections << connect(note, &QsciScintilla::textChanged, this, [this] {
        clearNote();
        m_accept->setEnabled(false);
        m_reject->setText(tr("Fermer"));
        setStatus(tr("La note a changé : proposition périmée."));
    });
    m_noteConnections << connect(note->verticalScrollBar(), &QScrollBar::valueChanged, this, [this] { follow(true); });

    const int count = static_cast<int>(m_marks.hunks.size());
    m_header->setSummary(m_header->summary() + QStringLiteral(" · ")
                         + (count == 1 ? tr("1 changement") : tr("%1 changements").arg(count)));
    m_status->hide();
    m_view->show();
    m_accept->setEnabled(true);
    m_reject->setText(tr("Refuser"));
    m_view->setCursorPosition(0, 0);
    goToChange(1);
}

void AiProposalView::showError(const QString &error)
{
    clear();
    setStatus(error);
    m_accept->setEnabled(false);
    m_reject->setText(tr("Fermer"));
}

void AiProposalView::clear()
{
    clearNote();
    m_marks = {};
    m_view->setReadOnly(false);
    m_view->clear();
    m_view->setReadOnly(true);
    m_view->hide();
}

bool AiProposalView::goToChange(int step)
{
    if (m_marks.hunks.isEmpty() || m_view->isHidden())
        return false;
    int line = 0;
    int index = 0;
    m_view->getCursorPosition(&line, &index);
    const LineDiff::Hunk *target = nullptr;
    if (step > 0) {
        for (const LineDiff::Hunk &h : std::as_const(m_marks.hunks)) {
            if (h.newStart > line) {
                target = &h;
                break;
            }
        }
        if (!target)
            target = &m_marks.hunks.first();
    } else {
        for (auto it = m_marks.hunks.crbegin(); it != m_marks.hunks.crend(); ++it) {
            if (it->newStart < line) {
                target = &*it;
                break;
            }
        }
        if (!target)
            target = &m_marks.hunks.last();
    }
    m_view->goTo(std::min(target->newStart, m_view->lines() - 1));
    follow(false);
    return true;
}

void AiProposalView::focusProposal()
{
    if (!m_view->isHidden())
        m_view->setFocus(Qt::OtherFocusReason);
    else if (m_reject->isEnabled())
        m_reject->setFocus(Qt::OtherFocusReason);
}

QString AiProposalView::statusText() const
{
    return m_status->isHidden() ? QString() : m_status->text();
}

bool AiProposalView::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() != QEvent::KeyPress && event->type() != QEvent::ShortcutOverride)
        return QWidget::eventFilter(watched, event);
    const auto *key = static_cast<QKeyEvent *>(event);
    const Qt::KeyboardModifiers mods = key->modifiers() & ~Qt::KeypadModifier;
    const bool enter = key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter;
    const bool ours = (key->key() == Qt::Key_Escape && mods == Qt::NoModifier) || (enter && mods == Qt::ControlModifier)
                      || ((key->key() == Qt::Key_N || key->key() == Qt::Key_P) && mods == Qt::NoModifier);
    if (!ours)
        return QWidget::eventFilter(watched, event);
    if (event->type() == QEvent::ShortcutOverride) {   // avant les raccourcis de la fenêtre
        event->accept();
        return true;
    }
    if (key->key() == Qt::Key_Escape)
        Q_EMIT rejectRequested();
    else if (enter) {
        if (m_accept->isEnabled())
            Q_EMIT acceptRequested();
    } else
        goToChange(key->key() == Qt::Key_N ? 1 : -1);
    return true;
}

void AiProposalView::markNote()
{
    if (!m_note)
        return;
    defineMarks(m_note, RemovedMarker,
                AppStyle::blend(m_theme.background, m_theme.gitConflict, m_theme.isDark ? 0.22 : 0.14),
                m_theme.gitConflict);
    m_note->markerDeleteAll(RemovedMarker);
    for (int line : std::as_const(m_marks.removedLines))
        m_note->markerAdd(line, RemovedMarker);
    const QStringList before = LineDiff::split(m_note->text());
    m_note->SendScintilla(Sci::SCI_SETINDICATORCURRENT, static_cast<unsigned long>(WordIndicator));
    m_note->SendScintilla(Sci::SCI_INDICATORCLEARRANGE, 0UL, m_note->SendScintilla(Sci::SCI_GETLENGTH));
    for (const Span &span : std::as_const(m_marks.removedWords)) {
        const long from = positionOf(m_note, before, span.line, span.start);
        const long to = positionOf(m_note, before, span.line, span.start + span.length);
        m_note->SendScintilla(Sci::SCI_INDICATORFILLRANGE, static_cast<unsigned long>(from), to - from);
    }
}

void AiProposalView::clearNote()
{
    for (const QMetaObject::Connection &c : std::as_const(m_noteConnections))
        disconnect(c);
    m_noteConnections.clear();
    if (!m_note)
        return;
    EditorTab *note = std::exchange(m_note, nullptr);
    note->markerDeleteAll(RemovedMarker);
    note->SendScintilla(Sci::SCI_SETINDICATORCURRENT, static_cast<unsigned long>(WordIndicator));
    note->SendScintilla(Sci::SCI_INDICATORCLEARRANGE, 0UL, note->SendScintilla(Sci::SCI_GETLENGTH));
}

void AiProposalView::defineMarks(EditorTab *editor, int marker, const QColor &line, const QColor &word)
{
    editor->markerDefine(QsciScintilla::Background, marker);
    editor->setMarkerBackgroundColor(line, marker);
    const auto ind = static_cast<unsigned long>(WordIndicator);
    editor->SendScintilla(Sci::SCI_INDICSETSTYLE, ind, Sci::INDIC_STRAIGHTBOX);
    editor->SendScintilla(Sci::SCI_INDICSETFORE, ind, bgr(word));
    editor->SendScintilla(Sci::SCI_INDICSETALPHA, ind, m_theme.isDark ? 90L : 70L);
    editor->SendScintilla(Sci::SCI_INDICSETOUTLINEALPHA, ind, 160L);
    editor->SendScintilla(Sci::SCI_INDICSETUNDER, ind, 1L);
}

void AiProposalView::follow(bool fromNote)
{
    if (m_following || !m_note || m_view->isHidden())
        return;
    m_following = true;
    EditorTab *from = fromNote ? m_note.data() : m_view;
    EditorTab *to = fromNote ? m_view : m_note.data();
    const long first = from->SendScintilla(Sci::SCI_DOCLINEFROMVISIBLE, from->SendScintilla(Sci::SCI_GETFIRSTVISIBLELINE));
    const int line = mapLine(m_marks.hunks, static_cast<int>(first), fromNote);
    to->SendScintilla(Sci::SCI_SETFIRSTVISIBLELINE, to->SendScintilla(Sci::SCI_VISIBLEFROMDOCLINE, static_cast<unsigned long>(line)));
    m_following = false;
}

void AiProposalView::setStatus(const QString &text)
{
    m_status->setText(text);
    m_status->show();
}

QString AiProposalView::title() const
{
    return m_header->title();
}
