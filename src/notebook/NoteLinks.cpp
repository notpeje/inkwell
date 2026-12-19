#include "notebook/NoteLinks.h"

#include "editor/EditorTab.h"
#include "editor/Theme.h"
#include "notebook/NoteIndex.h"
#include "ui/FuzzyMatcher.h"

#include <QMouseEvent>
#include <QRegularExpression>
#include <QTimer>

#include <algorithm>

using Sci = QsciScintillaBase;

NoteLinks::NoteLinks(EditorTab *editor, NoteIndex *index)
    : QObject(editor)
    , m_editor(editor)
    , m_index(index)
    , m_timer(new QTimer(this))
{
    m_timer->setSingleShot(true);
    m_timer->setInterval(Delay);
    connect(m_timer, &QTimer::timeout, this, &NoteLinks::refresh);
    connect(m_editor, &QsciScintilla::textChanged, m_timer, qOverload<>(&QTimer::start));
    connect(m_editor, &EditorTab::languageChanged, m_timer, qOverload<>(&QTimer::start));
    connect(m_index, &NoteIndex::updated, m_timer, qOverload<>(&QTimer::start));
    m_editor->viewport()->installEventFilter(this);
    m_editor->autocomplete()->setSource(
        [this](const QString &before, const QString &after) { return complete(before, after); });
    m_timer->start();
}

bool NoteLinks::isActive() const
{
    return !m_editor->isTextHidden() && m_editor->language() == QLatin1String("markdown")
           && m_editor->length() <= MaxTextSize;
}

QString NoteLinks::note() const
{
    return m_index->relative(m_editor->filePath());
}

void NoteLinks::setTheme(const Theme &theme)
{
    const auto color = [](const QColor &c) { return long(c.red() | (c.green() << 8) | (c.blue() << 16)); };
    for (const auto &[indicator, ink] : {std::pair{LinkIndicator, theme.keyword}, std::pair{MissingIndicator, theme.gitModified}}) {
        m_editor->SendScintilla(Sci::SCI_INDICSETSTYLE, static_cast<unsigned long>(indicator), Sci::INDIC_TEXTFORE);
        m_editor->SendScintilla(Sci::SCI_INDICSETFORE, static_cast<unsigned long>(indicator), color(ink));
    }
}

void NoteLinks::refresh()
{
    m_timer->stop();
    const long length = m_editor->length();
    for (const int indicator : {LinkIndicator, MissingIndicator}) {
        m_editor->SendScintilla(Sci::SCI_SETINDICATORCURRENT, static_cast<unsigned long>(indicator));
        m_editor->SendScintilla(Sci::SCI_INDICATORCLEARRANGE, 0UL, length);
    }
    if (!isActive())
        return;
    const QString text = m_editor->text();
    const QString from = note();
    qsizetype chars = 0;
    long bytes = 0;   // même endroit que chars, en octets
    for (const WikiLinks::Link &link : WikiLinks::parse(text)) {
        bytes += long(QStringView(text).mid(chars, link.start - chars).toUtf8().size());
        chars = link.start;
        const long size = long(QStringView(text).mid(link.start, link.length).toUtf8().size());
        const bool missing = m_index->isReady() && !link.target.isEmpty() && m_index->resolve(link.target, from).isEmpty();
        m_editor->SendScintilla(Sci::SCI_SETINDICATORCURRENT,
                                static_cast<unsigned long>(missing ? MissingIndicator : LinkIndicator));
        m_editor->SendScintilla(Sci::SCI_INDICATORFILLRANGE, static_cast<unsigned long>(bytes), size);
    }
}

std::optional<WikiLinks::Link> NoteLinks::linkAt(long position) const
{
    if (!isActive() || position < 0)
        return {};
    const QString text = m_editor->text();
    const qsizetype at = QString::fromUtf8(text.toUtf8().left(position)).size();
    for (const WikiLinks::Link &link : WikiLinks::parse(text))
        if (at >= link.start && at <= link.start + link.length)
            return link;
    return {};
}

std::optional<WikiLinks::Link> NoteLinks::linkAtCaret() const
{
    return linkAt(m_editor->SendScintilla(Sci::SCI_GETCURRENTPOS));
}

bool NoteLinks::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonPress) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->button() == Qt::LeftButton && mouse->modifiers() == Qt::ControlModifier) {
            const QPoint p = mouse->position().toPoint();
            const long position = m_editor->SendScintilla(Sci::SCI_POSITIONFROMPOINTCLOSE,
                                                          static_cast<unsigned long>(p.x()), static_cast<long>(p.y()));
            // Ailleurs que sur un lien : ctrl-clic ajoute un curseur, comme dans le code.
            if (const auto link = linkAt(position)) {
                // Après l'événement : suivre un lien peut changer d'onglet.
                QMetaObject::invokeMethod(this, [this, link = *link] { Q_EMIT followRequested(link); }, Qt::QueuedConnection);
                return true;
            }
        }
    }
    return QObject::eventFilter(watched, event);
}

std::optional<Autocomplete::External> NoteLinks::complete(const QString &before, const QString &after) const
{
    if (!isActive() || !m_index->isReady())
        return {};
    QStringList texts;
    QString query;
    QString closing;
    const qsizetype open = before.lastIndexOf(QLatin1String("[["));
    if (open >= 0 && before.indexOf(QLatin1String("]]"), open) < 0) {
        query = before.mid(open + 2);
        if (query.contains(QLatin1Char('|')) || query.contains(QLatin1Char('#')))
            return Autocomplete::External{};   // libellé ou titre : rien à proposer
        const bool embed = open > 0 && before.at(open - 1) == QLatin1Char('!');
        for (const QString &file : m_index->files()) {
            const bool isNote = file.endsWith(QLatin1String(".md"), Qt::CaseInsensitive);
            const bool drawing = file.endsWith(QLatin1String(".excalidraw"), Qt::CaseInsensitive);
            // La liste de tâches s'ouvre comme une page : ni lien de note ni insertion.
            const bool todo = file.endsWith(QLatin1String(".todo"), Qt::CaseInsensitive);
            static const QRegularExpression unusable(QStringLiteral("[\\[\\]|#]"));
            if (!todo && (embed ? !isNote : isNote || drawing) && file != note() && !file.contains(unusable))
                texts << m_index->linkText(file);
        }
        if (!after.startsWith(QLatin1String("]]")))
            closing = QStringLiteral("]]");
    } else {
        static const QRegularExpression tag(QStringLiteral("(?:^|[\\s(])#([\\w/-]+)\\z"),
                                            QRegularExpression::UseUnicodePropertiesOption);
        const auto match = tag.match(before);
        if (!match.hasMatch())
            return {};
        query = match.captured(1);
        texts = m_index->tags();
        texts.removeAll(query);
    }

    const FuzzyMatcher matcher(query);
    QList<std::pair<double, QString>> found;
    for (const QString &text : std::as_const(texts))
        if (const auto score = matcher.score(text))
            found << std::pair{*score, text};
    std::stable_sort(found.begin(), found.end(), [](const auto &a, const auto &b) {
        if (a.first != b.first)
            return a.first > b.first;
        return QString::localeAwareCompare(a.second, b.second) < 0;
    });
    Autocomplete::External result;
    result.replaced = query;
    for (const auto &[score, text] : std::as_const(found)) {
        if (result.candidates.size() == Autocomplete::MaxItems)
            break;
        result.candidates << Autocomplete::Candidate{text + closing, text, false, {}};
    }
    return result;
}
