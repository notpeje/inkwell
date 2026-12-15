// Python et YAML : l'indentation porte le sens. Les niveaux existants sont gardés, seule
// leur largeur devient régulière.

#include "editor/ReindentRules.h"

#include <QRegularExpression>

#include <algorithm>

namespace {

// Profondeur de chaque ligne logique d'après les colonnes données ; false si une ligne
// revient à une colonne qu'aucun bloc ouvert n'avait.
bool pythonDepths(const QList<qsizetype> &starts, const QList<int> &columns, QList<int> *depths)
{
    QList<int> stack = {0};
    for (qsizetype i : starts) {
        const int column = columns.at(i);
        while (stack.last() > column)
            stack.removeLast();
        if (stack.last() < column) {
            if (!depths->isEmpty() && depths->last() >= stack.size())
                return false;   // ni un niveau ouvert, ni un nouveau
            stack << column;
        }
        *depths << static_cast<int>(stack.size()) - 1;
    }
    return true;
}

class YamlRule
{
public:
    YamlRule(ReindentText &text, QList<int> *levels) : t(text), m_levels(levels) {}

    bool run()
    {
        for (qsizetype i = 0; i < t.size(); ++i) {
            if (t.isBlank(i))
                continue;
            if (m_quote || m_flow > 0) {   // suite d'une chaîne ou de « [ … ] »
                t.set(i, t.shifted(i, m_start));
                *m_levels << -1;
                scanValue(i, t.indentLength(i), false);
                continue;
            }
            const QByteArray &line = t.lines.at(i).text;
            const qsizetype at = t.indentLength(i);
            if (line.at(at) == '\t')
                return false;
            if (line.at(at) == '#') {
                m_comments << Comment{i, levelAt(t.old.at(i))};
                continue;
            }
            if (at == 0 && (line.startsWith("---") || line.startsWith("...") || line.startsWith('%'))) {
                const QByteArray rest = line.mid(3).trimmed();
                if (!line.startsWith('%') && !rest.isEmpty() && !rest.startsWith('#'))
                    return false;
                m_stack.clear();
                placeComments(i);
                *m_levels << -2;
                continue;
            }
            if (!node(i, at))
                return false;
            placeComments(i);
            if (m_scalar)
                i = scalar(i);
        }
        for (const Comment &c : std::as_const(m_comments))
            t.set(c.line, c.level >= 0 ? c.level : t.old.at(c.line));
        return !m_quote && m_flow <= 0;
    }

private:
    struct Level
    {
        int before;
        int after;
    };
    struct Comment
    {
        qsizetype line;
        int level;   // colonne du niveau ouvert où il était aligné, ou -1
    };

    int levelAt(int column) const
    {
        for (const Level &l : m_stack) {
            if (l.before == column)
                return l.after;
        }
        return -1;
    }

    void placeComments(qsizetype next)
    {
        for (const Comment &c : std::as_const(m_comments)) {
            if (t.old.at(c.line) == t.old.at(next))
                t.set(c.line, t.now.at(next));
            else
                t.set(c.line, c.level >= 0 ? c.level : t.shifted(c.line, next));
        }
        m_comments.clear();
    }

    bool node(qsizetype i, qsizetype at)
    {
        const QByteArray &line = t.lines.at(i).text;
        const int column = t.old.at(i);
        bool closed = false;
        while (!m_stack.isEmpty() && m_stack.last().before > column) {
            m_stack.removeLast();
            closed = true;
        }
        if (m_stack.isEmpty() || m_stack.last().before < column) {
            if (closed)
                return false;   // ni un niveau ouvert, ni un nouveau
            m_stack << Level{column, m_stack.isEmpty() ? 0 : m_stack.last().after + t.unit};
        }
        t.set(i, m_stack.last().after);
        *m_levels << static_cast<int>(m_stack.size());

        // « - » : ce qui suit ouvre un niveau à sa propre colonne.
        m_parent = m_stack.last();
        while (line.at(at) == '-' && at + 1 < line.size() && (line.at(at + 1) == ' ' || line.at(at + 1) == '\t')) {
            qsizetype next = at + 1;
            while (next < line.size() && line.at(next) == ' ')
                ++next;
            if (next >= line.size() || line.at(next) == '#')
                return true;
            if (line.at(next) == '\t')
                return false;
            const int step = static_cast<int>(next - at);
            m_parent = m_stack.last();
            m_stack << Level{m_parent.before + step, m_parent.after + step};
            at = next;
        }
        m_start = i;
        scanValue(i, at, true);
        if (m_scalar && m_scalarAt != at)
            m_parent = m_stack.last();   // « clé: | » et non « - | »
        return true;
    }

    // Lit la ligne : chaînes et collections entre crochets restées ouvertes, bloc « | » ou « > ».
    void scanValue(qsizetype i, qsizetype at, bool start)
    {
        static const QRegularExpression block(QStringLiteral(R"(^[|>][-+0-9]*\s*(#.*)?$)"));
        const QByteArray &s = t.lines.at(i).text;
        for (qsizetype k = at; k < s.size(); ++k) {
            const char c = s.at(k);
            if (m_quote) {
                if (c == '\\' && m_quote == '"')
                    ++k;
                else if (c == m_quote)
                    m_quote = 0;
                continue;
            }
            if (c == ' ' || c == '\t')
                continue;
            if (c == '#' && (k == 0 || s.at(k - 1) == ' ' || s.at(k - 1) == '\t'))
                return;
            const bool flow = m_flow > 0;
            if ((start || flow) && (c == '[' || c == '{')) {
                ++m_flow;
                start = true;
            } else if (flow && (c == ']' || c == '}')) {
                --m_flow;
                start = false;
            } else if (start && (c == '"' || c == '\'')) {
                m_quote = c;
                start = false;
            } else if (start && !flow && (c == '|' || c == '>')) {
                if (block.match(QString::fromUtf8(s.mid(k))).hasMatch()) {
                    m_scalar = true;
                    m_scalarAt = k;
                    return;
                }
                start = false;
            } else if (start && (c == '!' || c == '&')) {   // étiquette, ancre
                while (k + 1 < s.size() && s.at(k + 1) != ' ')
                    ++k;
            } else {
                start = (flow && c == ',') || (c == ':' && (k + 1 == s.size() || s.at(k + 1) == ' ' || flow));
            }
        }
    }

    // Contenu d'un bloc « | » ou « > » : décalé d'une pièce. Renvoie sa dernière ligne.
    qsizetype scalar(qsizetype i)
    {
        static const QRegularExpression digit(QStringLiteral("[0-9]"));
        const QByteArray header = t.lines.at(i).text.mid(m_scalarAt, 3);
        const bool fixed = QString::fromLatin1(header).contains(digit);
        m_scalar = false;
        int first = -1;
        for (qsizetype k = i + 1; k < t.size(); ++k) {
            if (!t.isBlank(k)) {
                if (t.old.at(k) <= m_parent.before)
                    break;
                first = t.old.at(k);
                break;
            }
        }
        if (first < 0)
            return i;
        const int shift = fixed ? m_parent.after - m_parent.before : m_parent.after + t.unit - first;
        qsizetype last = i;
        for (qsizetype k = i + 1; k < t.size(); ++k) {
            const bool blank = t.isBlank(k);
            if (!blank && t.old.at(k) <= m_parent.before)
                break;
            if (!blank || t.old.at(k) > first) {
                t.set(k, t.old.at(k) + shift);
                // Le texte lui-même : ses blancs en plus comptent.
                *m_levels << 1000 + t.old.at(k) - (fixed ? m_parent.before : first);
            }
            last = k;
        }
        return last;
    }

    ReindentText &t;
    QList<int> *m_levels;
    QList<Level> m_stack;
    QList<Comment> m_comments;
    Level m_parent{0, 0};
    qsizetype m_start = 0;
    qsizetype m_scalarAt = 0;
    bool m_scalar = false;
    char m_quote = 0;
    int m_flow = 0;
};

} // namespace

bool ReindentRules::python(ReindentText &t, QList<int> *levels)
{
    // Lignes logiques : hors chaîne, parenthèses et suite d'un « \ ».
    QList<qsizetype> starts;
    QList<qsizetype> owner(t.size(), -1);   // ligne logique dont dépend chaque ligne
    int depth = 0;
    bool continues = false;
    for (qsizetype i = 0; i < t.size(); ++i) {
        const bool inString = t.lines.at(i).startsIn == Reindenter::String;
        if (!inString && (t.isBlank(i) || (t.isComment(i) && depth == 0)))
            continue;
        if (!inString && depth == 0 && !continues)
            starts << i;
        owner[i] = starts.isEmpty() ? i : starts.last();
        for (char c : t.code.at(i)) {
            if (c == '(' || c == '[' || c == '{')
                ++depth;
            else if ((c == ')' || c == ']' || c == '}') && depth > 0)
                --depth;
        }
        continues = t.code.at(i).endsWith('\\');
    }
    if (depth > 0)
        return false;

    // Comme Python, refuser un mélange de tabulations et d'espaces qui se lit de deux façons.
    if (!pythonDepths(starts, t.old, levels))
        return false;
    for (int tab : {8, 1}) {
        QList<int> columns;
        for (qsizetype i = 0; i < t.size(); ++i)
            columns << ReindentText::columns(t.lines.at(i).text.left(t.indentLength(i)), tab);
        QList<int> other;
        if (!pythonDepths(starts, columns, &other) || other != *levels)
            return false;
    }

    for (qsizetype k = 0; k < starts.size(); ++k)
        t.set(starts.at(k), levels->at(k) * t.unit);
    qsizetype next = -1;
    for (qsizetype i = t.size() - 1; i >= 0; --i) {
        if (owner.at(i) == i) {
            next = i;
        } else if (t.lines.at(i).startsIn == Reindenter::String) {
            t.keep(i);
        } else if (owner.at(i) >= 0) {
            t.set(i, t.shifted(i, owner.at(i)));
        }
        if (owner.at(i) >= 0 || t.isBlank(i))
            continue;
        // Commentaire seul : avec la suite s'il y est aligné, sinon avec le code d'avant.
        if (next >= 0 && t.old.at(i) == t.old.at(next)) {
            t.set(i, t.now.at(next));
            continue;
        }
        const auto after = std::lower_bound(starts.cbegin(), starts.cend(), i);
        int column = -1;
        int limit = t.old.at(i) + 1;
        for (auto it = after; it != starts.cbegin() && column < 0 && limit > 0;) {
            --it;
            if (t.old.at(*it) == t.old.at(i))
                column = t.now.at(*it);
            else if (t.old.at(*it) < limit)
                limit = t.old.at(*it);   // bloc englobant : plus rien à ce niveau avant lui
            if (limit < t.old.at(i))
                break;
        }
        if (column >= 0)
            t.set(i, column);
        else if (after != starts.cbegin())
            t.set(i, t.shifted(i, *(after - 1)));
    }
    // Commentaires alignés sur celui de fin de la ligne d'avant.
    for (qsizetype i = 1; i < t.size(); ++i) {
        const int column = owner.at(i) < 0 && !t.isBlank(i) ? t.trailingComment(i) : -1;
        if (column >= 0) {
            t.set(i, column);
            t.trailing[i] = true;
        }
    }
    return true;
}

bool ReindentRules::yaml(ReindentText &t, QList<int> *levels)
{
    return YamlRule(t, levels).run();
}
