#include "editor/Reindenter.h"

#include "editor/ReindentRules.h"

#include <QStringList>

#include <algorithm>

namespace {

bool isBraceLanguage(const QString &id)
{
    static const QStringList ids = {QStringLiteral("c"), QStringLiteral("cpp"), QStringLiteral("java"),
                                    QStringLiteral("javascript"), QStringLiteral("json"), QStringLiteral("css")};
    return ids.contains(id);
}

bool isMarkup(const QString &id)
{
    return id == QLatin1String("html") || id == QLatin1String("xml");
}

bool isYaml(const QString &id)
{
    return id == QLatin1String("yaml") || id == QLatin1String("ansible");
}

// L'indentation porte le sens.
bool isSignificant(const QString &id)
{
    return isYaml(id) || id == QLatin1String("python");
}

bool applyRule(ReindentText &t, QList<int> *levels)
{
    if (isBraceLanguage(t.language))
        return ReindentRules::braces(t);
    if (isMarkup(t.language))
        return ReindentRules::markup(t);
    if (isYaml(t.language))
        return ReindentRules::yaml(t, levels);
    if (t.language == QLatin1String("python"))
        return ReindentRules::python(t, levels);
    if (t.language == QLatin1String("bash"))
        return ReindentRules::bash(t);
    return ReindentRules::cmake(t);
}

QByteArray whitespace(int columns, const Reindenter::Options &options)
{
    if (!options.useTabs)
        return QByteArray(columns, ' ');
    return QByteArray(columns / options.width, '\t') + QByteArray(columns % options.width, ' ');
}

} // namespace

ReindentText::ReindentText(const QList<Reindenter::Line> &source, const QString &languageId, int unitWidth, int tab)
    : lines(source)
    , language(languageId)
    , unit(unitWidth)
    , tabWidth(tab)
{
    const bool plain = isMarkup(language) || isYaml(language) || language == QLatin1String("cmake");   // règles qui lisent le texte brut
    for (qsizetype i = 0; i < lines.size(); ++i) {
        const Reindenter::Line &line = lines.at(i);
        QByteArray masked = line.text;
        for (qsizetype k = 0; !plain && k < masked.size() && k < line.kinds.size(); ++k) {
            if (line.kinds.at(k) == Reindenter::String)
                masked[k] = '"';
            else if (line.kinds.at(k) != Reindenter::Code)
                masked[k] = ' ';
        }
        code << masked;
        old << columns(line.text.left(indentLength(i)), tabWidth);
    }
    now = old;
    touched = QList<bool>(lines.size(), true);
    trailing = QList<bool>(lines.size(), false);
}

bool ReindentText::isBlank(qsizetype i) const
{
    return lines.at(i).text.trimmed().isEmpty();
}

qsizetype ReindentText::indentLength(qsizetype i) const
{
    const QByteArray &s = lines.at(i).text;
    qsizetype n = 0;
    const bool tabs = !isYaml(language);   // en YAML, une tabulation fait partie du texte
    while (n < s.size() && (s.at(n) == ' ' || (tabs && s.at(n) == '\t')))
        ++n;
    return n;
}

int ReindentText::columns(const QByteArray &text, int tabWidth)
{
    int column = 0;
    for (char c : text)
        column = c == '\t' ? (column / tabWidth + 1) * tabWidth : column + 1;
    return column;
}

int ReindentText::trailingComment(qsizetype i) const
{
    if (i == 0 || lines.at(i).startsIn != Reindenter::Code)
        return -1;
    const Reindenter::Line &before = lines.at(i - 1);
    const qsizetype at = before.kinds.indexOf(char(Reindenter::LineComment));
    if (at <= 0 || isBlank(i - 1) || columns(before.text.left(at), tabWidth) != old.at(i))
        return -1;
    // La ligne d'avant est elle-même un commentaire seul : il faut qu'elle prolonge aussi.
    if (isComment(i - 1) && !trailing.at(i - 1))
        return -1;
    return shifted(i, i - 1);
}

void ReindentComments::add(qsizetype line, int fallback)
{
    const int column = m_text.trailingComment(line);
    if (column >= 0) {
        m_text.set(line, column);
        m_text.trailing[line] = true;
    } else {
        m_pending << Pending{line, fallback};
    }
}

void ReindentComments::resolve(qsizetype codeLine, bool closing)
{
    for (const Pending &p : std::as_const(m_pending)) {
        const bool aligned = !closing && m_text.old.at(p.line) == m_text.old.at(codeLine);
        m_text.set(p.line, aligned ? m_text.now.at(codeLine) : p.fallback);
    }
    m_pending.clear();
}

void ReindentComments::finish()
{
    for (const Pending &p : std::as_const(m_pending))
        m_text.set(p.line, p.fallback);
    m_pending.clear();
    // Suite des commentaires de bloc : décalée comme leur première ligne.
    qsizetype start = 0;
    for (qsizetype i = 0; i < m_text.size(); ++i) {
        if (m_text.lines.at(i).startsIn != Reindenter::BlockComment) {
            start = i;
            continue;
        }
        if (m_text.isBlank(i))
            continue;
        if (!m_text.touched.at(start)) {
            m_text.keep(i);
            continue;
        }
        const bool star = m_text.lines.at(i).text.trimmed().startsWith('*');
        if (star && m_text.old.at(i) <= m_text.old.at(start))
            m_text.set(i, m_text.now.at(start) + 1);   // « * » sous celui de « /* »
        else
            m_text.set(i, m_text.shifted(i, start));
    }
}

bool Reindenter::supports(const QString &language)
{
    return isBraceLanguage(language) || isMarkup(language) || isSignificant(language)
        || language == QLatin1String("bash") || language == QLatin1String("cmake");
}

Reindenter::Result Reindenter::reindent(const QList<Line> &lines, const Options &options, const QList<Span> &spans)
{
    if (!supports(options.language))
        return {Status::Unsupported, {}};
    Options opt = options;
    opt.width = std::max(1, opt.width);
    const bool significant = isSignificant(opt.language);
    int unit = opt.width;
    if (isYaml(opt.language)) {
        unit = 2;
        opt.useTabs = false;   // interdites en YAML
    }

    ReindentText text(lines, opt.language, unit, opt.width);
    QList<int> levels;
    if (!applyRule(text, &levels))
        return {Status::Ambiguous, {}};

    Result result;
    for (qsizetype i = 0; i < text.size(); ++i)
        result.indents << lines.at(i).text.left(text.indentLength(i));
    const QList<Span> all = {{0, text.size() - 1}};
    for (const Span &span : spans.isEmpty() ? all : spans) {
        // Sélection : calée sur l'indentation réelle de la ligne qui la précède.
        int shift = 0;
        for (qsizetype i = span.first - 1; !significant && i >= 0; --i) {
            if (!text.isBlank(i) && text.touched.at(i)) {
                shift = text.old.at(i) - text.now.at(i);
                break;
            }
        }
        for (qsizetype i = span.first; i <= span.last; ++i) {
            // Les lignes vides restent telles quelles, sauf dans un bloc de texte YAML.
            if (text.touched.at(i) && (!text.isBlank(i) || text.now.at(i) != text.old.at(i)))
                result.indents[i] = whitespace(std::max(0, text.now.at(i) + shift), opt);
        }
    }

    if (significant) {
        // La structure relue après coup doit être la même.
        QList<Line> after = lines;
        for (qsizetype i = 0; i < after.size(); ++i) {
            const qsizetype removed = text.indentLength(i);
            after[i].text = result.indents.at(i) + lines.at(i).text.mid(removed);
            after[i].kinds = QByteArray(result.indents.at(i).size(), char(Code)) + lines.at(i).kinds.mid(removed);
        }
        ReindentText check(after, opt.language, unit, opt.width);
        QList<int> newLevels;
        if (!applyRule(check, &newLevels) || newLevels != levels)
            return {Status::Ambiguous, {}};
    }
    if (isYaml(opt.language)) {   // tabulations du texte d'un bloc « | », gardées
        for (qsizetype i = 0; i < text.size(); ++i) {
            const QByteArray &line = lines.at(i).text;
            for (qsizetype k = text.indentLength(i); k < line.size() && (line.at(k) == ' ' || line.at(k) == '\t'); ++k)
                result.indents[i] += line.at(k);
        }
    }
    return result;
}
