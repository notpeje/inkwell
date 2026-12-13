#include "ui/FindBar.h"

#include "editor/MultiCursor.h"
#include "editor/SearchPattern.h"

#include <Qsci/qsciscintilla.h>

#include <QEvent>
#include <QGridLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QSignalBlocker>
#include <QTimer>
#include <QToolButton>

namespace {

using Sci = QsciScintillaBase;

// Sélection principale (Scintilla : SCI_GETSELECTIONSTART / END la désignent).
TextSearch::Match mainSelection(QsciScintilla *editor)
{
    return {editor->SendScintilla(Sci::SCI_GETSELECTIONSTART), editor->SendScintilla(Sci::SCI_GETSELECTIONEND)};
}

} // namespace

FindBar::FindBar(QWidget *parent)
    : QWidget(parent)
    , m_find(new QLineEdit(this))
    , m_replace(new QLineEdit(this))
    , m_folderField(new QLineEdit(this))
    , m_status(new QLabel(this))
    , m_caseButton(makeButton(QStringLiteral("Aa"), tr("Respecter la casse (ctrl-alt-c)"), true))
    , m_wordButton(makeButton(QStringLiteral("\u2039ab\u203a"), tr("Mot entier (ctrl-alt-w)"), true))
    , m_regexButton(makeButton(QStringLiteral(".*"), tr("Expression régulière (ctrl-alt-/)"), true))
    , m_refreshTimer(new QTimer(this))
    , m_searchButton(makeButton(tr("Chercher"), tr("Chercher dans les fichiers du dossier (entrée)"), false))
{
    m_folderField->setPlaceholderText(tr("Dossier où chercher"));
    m_folderField->installEventFilter(this);
    m_find->setPlaceholderText(tr("Rechercher"));
    m_replace->setPlaceholderText(tr("Remplacer"));
    m_find->setClearButtonEnabled(true);
    m_replace->setClearButtonEnabled(true);
    m_find->installEventFilter(this);
    m_replace->installEventFilter(this);
    m_status->setMinimumWidth(m_status->fontMetrics().horizontalAdvance(QStringLiteral("10000+ résultats")));
    m_status->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    QToolButton *previous = makeButton(QStringLiteral("\u2191"), tr("Précédent (maj-entrée, maj-F3)"), false);
    QToolButton *next = makeButton(QStringLiteral("\u2193"), tr("Suivant (entrée, F3)"), false);
    QToolButton *all = makeButton(tr("Tout sélectionner"), tr("Une sélection par occurrence (alt-entrée)"), false);
    QToolButton *close = makeButton(QStringLiteral("\u00d7"), tr("Fermer (échap)"), false);
    QToolButton *replace = makeButton(tr("Remplacer"), tr("Remplacer puis passer au suivant (entrée)"), false);
    QToolButton *replaceAll = makeButton(tr("Tout remplacer"), tr("Tout remplacer (ctrl-entrée)"), false);
    close->setAutoRaise(true);

    auto *grid = new QGridLayout(this);
    grid->setContentsMargins(6, 4, 6, 4);
    grid->setHorizontalSpacing(4);
    grid->setVerticalSpacing(4);
    grid->addWidget(m_find, 0, 0);
    grid->addWidget(m_status, 0, 1);
    grid->addWidget(m_caseButton, 0, 2);
    grid->addWidget(m_wordButton, 0, 3);
    grid->addWidget(m_regexButton, 0, 4);
    grid->addWidget(previous, 0, 5);
    grid->addWidget(next, 0, 6);
    grid->addWidget(all, 0, 7);
    grid->addWidget(close, 0, 8);
    grid->addWidget(m_replace, 1, 0);
    grid->addWidget(replace, 1, 2, 1, 4);
    grid->addWidget(replaceAll, 1, 6, 1, 2);
    grid->addWidget(m_folderField, 2, 0);
    grid->addWidget(m_searchButton, 2, 2, 1, 4);
    m_fileOnlyButtons = {previous, next, all, replace};
    grid->setColumnStretch(0, 1);

    connect(m_find, &QLineEdit::textEdited, this, &FindBar::onPatternEdited);
    for (QToolButton *b : {m_caseButton, m_wordButton, m_regexButton})
        connect(b, &QToolButton::toggled, this, &FindBar::refresh);
    connect(previous, &QToolButton::clicked, this, &FindBar::findPrevious);
    connect(next, &QToolButton::clicked, this, &FindBar::findNext);
    connect(all, &QToolButton::clicked, this, &FindBar::selectAllMatches);
    connect(close, &QToolButton::clicked, this, &FindBar::closeBar);
    connect(replace, &QToolButton::clicked, this, &FindBar::replaceNext);
    connect(replaceAll, &QToolButton::clicked, this, [this] {
        if (m_scope == Scope::File)
            this->replaceAll();
        else
            Q_EMIT folderReplaceAllRequested();
    });
    connect(m_searchButton, &QToolButton::clicked, this, &FindBar::folderSearchRequested);
    connect(m_replace, &QLineEdit::textEdited, this, &FindBar::replacementEdited);
    setScope(Scope::File);

    m_refreshTimer->setSingleShot(true);
    m_refreshTimer->setInterval(150);
    connect(m_refreshTimer, &QTimer::timeout, this, &FindBar::refresh);

    hide();   // ouverte par ctrl-f
}

QToolButton *FindBar::makeButton(const QString &text, const QString &tip, bool checkable)
{
    auto *b = new QToolButton(this);
    b->setText(text);
    b->setToolTip(tip);
    b->setCheckable(checkable);
    b->setFocusPolicy(Qt::NoFocus);   // le curseur reste dans le champ
    return b;
}

void FindBar::setEditor(QsciScintilla *editor)
{
    if (editor == m_editor)
        return;
    clearHighlights();
    for (const QMetaObject::Connection &c : std::as_const(m_editorConnections))
        disconnect(c);
    m_editorConnections.clear();
    m_matches.clear();
    m_editor = editor;
    if (editor) {
        m_editorConnections << connect(editor, &QsciScintilla::textChanged, this, [this] {
            if (!isHidden())
                m_refreshTimer->start();
        });
        m_editorConnections << connect(editor, &QsciScintilla::selectionChanged, this, &FindBar::updateStatus);
        m_editorConnections << connect(editor, &QsciScintilla::cursorPositionChanged, this, &FindBar::updateStatus);
    }
    refresh();
}

void FindBar::setTheme(const Theme &theme)
{
    m_theme = theme;
    updateStatus();
}

TextSearch::Options FindBar::options() const
{
    return {m_find->text(), m_caseButton->isChecked(), m_wordButton->isChecked(), m_regexButton->isChecked()};
}

void FindBar::setPattern(const QString &pattern)
{
    const QSignalBlocker blocker(m_find);   // pas de recherche à la frappe
    m_find->setText(pattern);
    refresh();
}

void FindBar::setReplacement(const QString &text)
{
    m_replace->setText(text);
}

void FindBar::showFind()
{
    setScope(Scope::File);
    open(m_find);
}

void FindBar::showReplace()
{
    setScope(Scope::File);
    open(m_replace);
}

void FindBar::showFindInFolder(const QString &dir)
{
    setScope(Scope::Folder);
    m_folderField->setText(dir);
    open(m_find);
}

QString FindBar::folder() const
{
    return m_folderField->text().trimmed();
}

void FindBar::setFolderStatus(const QString &text)
{
    m_folderStatus = text;
    updateStatus();
}

void FindBar::setScope(Scope scope)
{
    m_scope = scope;
    m_folderStatus.clear();
    m_folderField->setVisible(scope == Scope::Folder);
    m_searchButton->setVisible(scope == Scope::Folder);
    for (QWidget *w : std::as_const(m_fileOnlyButtons))
        w->setVisible(scope == Scope::File);
    if (scope == Scope::Folder)
        clearHighlights();
}

void FindBar::open(QLineEdit *focusField)
{
    // Comme Pulsar : une sélection sur une ligne devient le motif.
    const QString selected = selectionOrWord(false);
    if (!selected.isEmpty() && !selected.contains(QLatin1Char('\n')) && !selected.contains(QLatin1Char('\r')))
        setPattern(escaped(selected));
    show();
    refresh();
    focusField->setFocus();
    focusField->selectAll();
}

void FindBar::closeBar()
{
    m_refreshTimer->stop();
    clearHighlights();
    hide();
    if (m_editor)
        m_editor->setFocus();
    Q_EMIT closed();
}

void FindBar::clearHighlights()
{
    if (!m_editor)
        return;
    m_editor->SendScintilla(Sci::SCI_SETINDICATORCURRENT, static_cast<unsigned long>(TextSearch::Indicator));
    m_editor->SendScintilla(Sci::SCI_INDICATORCLEARRANGE, 0UL, m_editor->SendScintilla(Sci::SCI_GETLENGTH));
}

void FindBar::refresh()
{
    m_refreshTimer->stop();
    m_matches.clear();
    m_invalid = false;
    clearHighlights();
    if (m_scope == Scope::Folder) {
        // Rien n'est cherché ici : seule la validité du motif est montrée.
        const TextSearch::Options o = options();
        m_invalid = !o.pattern.isEmpty() && !SearchPattern(o).isValid();
    } else if (m_editor && !isHidden()) {
        const TextSearch::Options o = options();
        m_invalid = !o.pattern.isEmpty() && !TextSearch::isValid(m_editor, o);
        if (!m_invalid)
            m_matches = TextSearch::findAll(m_editor, o, CountLimit);
        // Valeurs alternées : deux occurrences collées restent deux plages distinctes.
        int value = 1;
        for (qsizetype i = 0; i < m_matches.size() && i < HighlightLimit; ++i) {
            const TextSearch::Match &m = m_matches.at(i);
            if (m.end == m.start)
                continue;
            m_editor->SendScintilla(Sci::SCI_SETINDICATORVALUE, static_cast<unsigned long>(value));
            m_editor->SendScintilla(Sci::SCI_INDICATORFILLRANGE, static_cast<unsigned long>(m.start), m.end - m.start);
            value = 3 - value;
        }
    }
    updateStatus();
    if (!isHidden())
        Q_EMIT searchChanged();
}

QList<TextSearch::Match> FindBar::highlightedMatches() const
{
    QList<TextSearch::Match> list;
    if (!m_editor)
        return list;
    const auto ind = static_cast<unsigned long>(TextSearch::Indicator);
    const long length = m_editor->SendScintilla(Sci::SCI_GETLENGTH);
    long pos = 0;
    while (pos < length) {
        const long end = m_editor->SendScintilla(Sci::SCI_INDICATOREND, ind, pos);
        if (m_editor->SendScintilla(Sci::SCI_INDICATORVALUEAT, ind, pos) != 0)
            list << TextSearch::Match{pos, end};
        if (end <= pos)
            break;
        pos = end;
    }
    return list;
}

QString FindBar::statusText() const
{
    return m_status->text();
}

void FindBar::updateStatus()
{
    QString text;
    bool error = false;
    if (m_scope == Scope::Folder) {
        error = m_invalid;
        text = m_invalid ? tr("Regex invalide") : m_folderStatus;
    } else if (m_editor && !isHidden() && !m_find->text().isEmpty()) {
        if (m_invalid) {
            text = tr("Regex invalide");
            error = true;
        } else if (m_matches.isEmpty()) {
            text = tr("Aucun résultat");
            error = true;
        } else {
            const QString total = m_matches.size() >= CountLimit ? QStringLiteral("%1+").arg(CountLimit)
                                                                  : QString::number(m_matches.size());
            const TextSearch::Match sel = mainSelection(m_editor);
            const auto it = std::lower_bound(m_matches.cbegin(), m_matches.cend(), sel,
                                             [](const TextSearch::Match &a, const TextSearch::Match &b) {
                                                 return a.start < b.start;
                                             });
            if (it != m_matches.cend() && *it == sel)
                text = tr("%1 sur %2").arg(it - m_matches.cbegin() + 1).arg(total);
            else
                text = m_matches.size() == 1 ? tr("1 résultat") : tr("%1 résultats").arg(total);
        }
    }
    m_status->setText(text);

    // Erreur : texte du champ et du compteur dans la couleur d'erreur du thème ;
    // sinon compteur estompé, à mi-chemin entre le texte et le fond.
    m_find->setPalette(QPalette());
    m_status->setPalette(QPalette());
    QPalette fieldPalette = m_find->palette();
    QPalette statusPalette = m_status->palette();
    if (error) {
        fieldPalette.setColor(QPalette::Text, m_theme.error);
        statusPalette.setColor(QPalette::WindowText, m_theme.error);
        m_find->setPalette(fieldPalette);
    } else {
        const QColor fg = statusPalette.color(QPalette::WindowText);
        const QColor bg = statusPalette.color(QPalette::Window);
        statusPalette.setColor(QPalette::WindowText,
                               QColor((fg.red() + bg.red()) / 2, (fg.green() + bg.green()) / 2,
                                      (fg.blue() + bg.blue()) / 2));
    }
    m_status->setPalette(statusPalette);
}

void FindBar::onPatternEdited()
{
    refresh();
    // Recherche à la frappe : depuis le début de la sélection, qui suit donc le motif.
    // En portée dossier, il faut entrée (parcours du disque).
    if (m_scope == Scope::File && m_editor && !m_invalid && !m_find->text().isEmpty())
        find(true, mainSelection(m_editor).start);
}

bool FindBar::find(bool forward, long from)
{
    if (!m_editor)
        return false;
    if (m_refreshTimer->isActive())
        refresh();
    const TextSearch::Options o = options();
    if (o.pattern.isEmpty() || !TextSearch::isValid(m_editor, o))
        return false;
    bool wrapped = false;
    auto m = TextSearch::find(m_editor, o, from, forward, true, &wrapped);
    // Occurrence vide déjà sélectionnée (« ^ ») : un caractère plus loin.
    if (m && m->start == m->end && *m == mainSelection(m_editor)) {
        const long step = m_editor->SendScintilla(forward ? Sci::SCI_POSITIONAFTER : Sci::SCI_POSITIONBEFORE,
                                                  static_cast<unsigned long>(from));
        m = TextSearch::find(m_editor, o, step, forward, true, &wrapped);
    }
    if (!m) {
        updateStatus();
        return false;
    }
    selectMatch(*m);
    if (wrapped)
        Q_EMIT message(forward ? tr("Recherche reprise au début") : tr("Recherche reprise à la fin"));
    updateStatus();
    return true;
}

void FindBar::selectMatch(const TextSearch::Match &m)
{
    // Lignes pliées dépliées, puis sélection (qui fait défiler jusqu'au curseur).
    for (const long pos : {m.start, m.end}) {
        const long line = m_editor->SendScintilla(Sci::SCI_LINEFROMPOSITION, static_cast<unsigned long>(pos));
        m_editor->SendScintilla(Sci::SCI_ENSUREVISIBLEENFORCEPOLICY, static_cast<unsigned long>(line));
    }
    m_editor->SendScintilla(Sci::SCI_SETSEL, static_cast<unsigned long>(m.start), m.end);
    m_editor->SendScintilla(Sci::SCI_SCROLLRANGE, static_cast<unsigned long>(m.end), m.start);
}

bool FindBar::findNext()
{
    return m_editor && find(true, mainSelection(m_editor).end);
}

bool FindBar::findPrevious()
{
    return m_editor && find(false, mainSelection(m_editor).start);
}

bool FindBar::findSelected(bool forward)
{
    const QString text = selectionOrWord(true);
    if (text.isEmpty())
        return false;
    // Simple curseur : le mot est d'abord sélectionné, la recherche part de ses bords.
    if (mainSelection(m_editor).start == mainSelection(m_editor).end)
        selectMatch(wordAtCaret());
    setPattern(escaped(text));
    return forward ? findNext() : findPrevious();
}

bool FindBar::findNextSelected()
{
    return findSelected(true);
}

bool FindBar::findPreviousSelected()
{
    return findSelected(false);
}

void FindBar::useSelectionAsFindPattern()
{
    const QString text = selectionOrWord(true);
    if (!text.isEmpty())
        setPattern(escaped(text));
}

void FindBar::useSelectionAsReplacePattern()
{
    const QString text = selectionOrWord(true);
    if (!text.isEmpty())
        setReplacement(text);
}

bool FindBar::replaceNext()
{
    if (!m_editor || m_editor->isReadOnly())
        return false;
    const TextSearch::Options o = options();
    if (o.pattern.isEmpty() || !TextSearch::isValid(m_editor, o))
        return false;
    // La sélection est-elle une occurrence ? Remplacée, puis suivante après le texte inséré.
    const long end = TextSearch::replace(m_editor, o, mainSelection(m_editor), m_replace->text());
    if (end < 0)
        return findNext();
    if (!isHidden())
        refresh();
    if (!find(true, end))
        m_editor->SendScintilla(Sci::SCI_SETSEL, static_cast<unsigned long>(end), end);
    return true;
}

int FindBar::replaceAll()
{
    if (!m_editor || m_editor->isReadOnly())
        return 0;
    const int count = TextSearch::replaceAll(m_editor, options(), m_replace->text());
    refresh();
    Q_EMIT message(count == 0   ? tr("Aucun remplacement")
                   : count == 1 ? tr("1 remplacement")
                                : tr("%1 remplacements").arg(count));
    return count;
}

int FindBar::selectAllMatches()
{
    if (!m_editor)
        return 0;
    const TextSearch::Options o = options();
    if (!TextSearch::isValid(m_editor, o))
        return 0;
    const QList<TextSearch::Match> matches = TextSearch::findAll(m_editor, o, CountLimit);
    QList<MultiCursor::Range> ranges;
    for (const TextSearch::Match &m : matches)
        ranges << MultiCursor::Range{m.start, m.end};
    if (ranges.isEmpty())
        return 0;
    MultiCursor::setRanges(m_editor, ranges, 0);
    m_editor->setFocus();   // la saisie va aux sélections
    updateStatus();
    return static_cast<int>(ranges.size());
}

void FindBar::toggleCaseSensitive()
{
    m_caseButton->toggle();
}

void FindBar::toggleWholeWord()
{
    m_wordButton->toggle();
}

void FindBar::toggleRegex()
{
    m_regexButton->toggle();
}

QString FindBar::selectionOrWord(bool takeWord) const
{
    if (!m_editor)
        return {};
    TextSearch::Match sel = mainSelection(m_editor);
    if (sel.start == sel.end) {
        if (!takeWord)
            return {};
        sel = wordAtCaret();
    }
    return m_editor->text(static_cast<int>(sel.start), static_cast<int>(sel.end));
}

TextSearch::Match FindBar::wordAtCaret() const
{
    const auto caret = static_cast<unsigned long>(mainSelection(m_editor).end);
    return {m_editor->SendScintilla(Sci::SCI_WORDSTARTPOSITION, caret, 1L),
            m_editor->SendScintilla(Sci::SCI_WORDENDPOSITION, caret, 1L)};
}

QString FindBar::escaped(const QString &text) const
{
    if (!m_regexButton->isChecked())
        return text;
    static const QString special = QStringLiteral("\\^$.|?*+()[]{}/");
    QString out;
    for (const QChar c : text) {
        if (special.contains(c))
            out += QLatin1Char('\\');
        out += c;
    }
    return out;
}

bool FindBar::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::KeyPress && (watched == m_find || watched == m_replace || watched == m_folderField)) {
        const auto *key = static_cast<QKeyEvent *>(event);
        if (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) {
            const Qt::KeyboardModifiers mods = key->modifiers() & ~Qt::KeypadModifier;
            if (m_scope == Scope::Folder) {
                if (mods == Qt::ControlModifier)
                    Q_EMIT folderReplaceAllRequested();
                else
                    Q_EMIT folderSearchRequested();
            } else if (mods == Qt::ControlModifier)
                replaceAll();
            else if (mods == Qt::AltModifier)
                selectAllMatches();
            else if (mods == Qt::ShiftModifier)
                findPrevious();
            else if (watched == m_replace)
                replaceNext();
            else
                findNext();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}
