// Réindentation des scripts (Bash, CMake), d'après leurs mots-clés.

#include "editor/ReindentRules.h"

#include <QRegularExpression>
#include <QStringList>

#include <algorithm>

namespace {

class BashRule
{
public:
    explicit BashRule(ReindentText &text) : t(text), m_comments(text)
    {
        // « done<<EOF », « fi>x » : la redirection ne fait pas partie du mot.
        for (qsizetype i = 0; i < t.size(); ++i) {
            const QByteArray &raw = t.lines.at(i).text;
            for (qsizetype k = 0; k < raw.size(); ++k) {
                if (raw.at(k) == '<' || raw.at(k) == '>')
                    t.code[i][k] = ' ';
            }
        }
    }

    bool run()
    {
        bool continues = false;   // la ligne d'avant finit par « \ », « | », « && »…
        qsizetype start = 0;      // première ligne de la commande en cours
        for (qsizetype i = 0; i < t.size(); ++i) {
            if (t.isBlank(i)) {
                continues = false;
                continue;
            }
            if (t.lines.at(i).startsIn == Reindenter::String) {
                t.keep(i);
            } else {
                if (t.isComment(i)) {
                    m_comments.add(i, continues ? t.continued(i, start) : inner(i));
                    continue;
                }
                const QByteArray c = t.trimmedCode(i);
                const QByteArray first = firstWord(c);
                const bool closes = first == "fi" || first == "done" || first == "esac" || first == "}" || first == ")";
                const bool middle = first == "then" || first == "do" || first == "else" || first == "elif";
                if (!m_frames.isEmpty() && (closes || middle) && !inPattern())
                    t.set(i, m_frames.last().indent);
                else if (first == "esac" && !m_frames.isEmpty())
                    t.set(i, m_frames.last().indent);
                else if (continues)
                    t.set(i, t.continued(i, start));
                else
                    t.set(i, inner(i));
                m_comments.resolve(i, closes || middle);
            }
            if (!continues)
                start = i;
            if (!scan(i))
                return false;
            const QByteArray c = t.trimmedCode(i);
            continues = c.endsWith('\\') || c.endsWith('|') || c.endsWith("&&");
        }
        m_comments.finish();
        return m_frames.isEmpty();   // bloc jamais fermé : structure incertaine
    }

private:
    struct Frame
    {
        QByteArray open;           // if, loop, case, {, ( ou array
        int indent = 0;
        qsizetype line = 0;
        bool last = true;          // rien après l'ouverture sur sa ligne
        int pattern = -1;          // case : colonne des motifs
        bool body = false;         // case : après « motif) »
        bool started = false;      // case : « in » lu
    };

    static QByteArray firstWord(const QByteArray &c)
    {
        qsizetype n = 0;
        while (n < c.size() && !QByteArrayLiteral(" \t;|&()").contains(c.at(n)))
            ++n;
        return n == 0 ? c.left(1) : c.left(n);
    }

    bool inPattern() const
    {
        return !m_frames.isEmpty() && m_frames.last().open == "case" && !m_frames.last().body;
    }

    int inner(qsizetype i)
    {
        if (m_frames.isEmpty())
            return 0;
        Frame &f = m_frames.last();
        if (f.open == "case") {
            if (f.pattern < 0 && !t.isComment(i))
                f.pattern = f.indent + (flatPatterns(i, f.line) ? 0 : t.unit);
            const int pattern = f.pattern < 0 ? f.indent + t.unit : f.pattern;
            return f.body ? pattern + t.unit : pattern;
        }
        if ((f.open == "(" || f.open == "array") && !f.last)
            return t.continued(i, f.line);
        return f.indent + t.unit;
    }

    // Motifs au niveau du « case », corps indenté : style gardé.
    bool flatPatterns(qsizetype i, qsizetype caseLine) const
    {
        if (t.old.at(i) > t.old.at(caseLine))
            return false;
        for (qsizetype k = i + 1; k < t.size(); ++k) {
            if (!t.isBlank(k))
                return t.old.at(k) > t.old.at(i);
        }
        return false;
    }

    void push(const QByteArray &open, qsizetype i, bool last = true)
    {
        Frame f;
        f.open = open;
        f.indent = t.now.at(i);
        f.line = i;
        f.last = last;
        m_frames << f;
    }

    bool pop(const QByteArray &open)
    {
        if (m_frames.isEmpty() || m_frames.last().open != open)
            return false;
        m_frames.removeLast();
        return true;
    }

    bool scan(qsizetype i)
    {
        static const QRegularExpression tokens(QStringLiteral(R"(;;&|;;|;&|&&|\|\||[;|&()]|[^\s;|&()]+)"));
        const QString c = QString::fromLatin1(t.code.at(i));
        bool command = true;   // un mot-clé n'en est un qu'en début de commande
        bool function = false;
        QString previous;
        QRegularExpressionMatchIterator it = tokens.globalMatch(c);
        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            const QString w = m.captured();
            const bool last = QStringView(c).mid(m.capturedEnd()).trimmed().isEmpty();
            const bool array = !m_frames.isEmpty() && m_frames.last().open == "array";
            if (w == QLatin1String("(")) {
                if (!inPattern()) {
                    const bool isArray = previous.endsWith(QLatin1Char('='));
                    push(isArray ? "array" : "(", i, last);
                }
                command = true;
            } else if (w == QLatin1String(")")) {
                if (inPattern()) {
                    m_frames.last().body = true;
                } else if (!pop("(") && !pop("array")) {
                    return false;
                }
                command = true;
            } else if (array) {
                // Éléments d'un tableau : pas de mot-clé.
            } else if (w.startsWith(QLatin1String(";;")) || w == QLatin1String(";&")) {
                if (!m_frames.isEmpty() && m_frames.last().open == "case")
                    m_frames.last().body = false;
                command = true;
            } else if (w == QLatin1String(";") || w == QLatin1String("&") || w == QLatin1String("|")
                       || w == QLatin1String("&&") || w == QLatin1String("||")) {
                command = true;
            } else if (inPattern() && !m_frames.last().started) {
                m_frames.last().started = w == QLatin1String("in");
            } else if (inPattern() && !(command && w == QLatin1String("esac"))) {
                command = false;
            } else if (command || (function && w == QLatin1String("{"))) {
                command = false;
                if (w == QLatin1String("if")) {
                    push("if", i);
                    command = true;
                } else if (w == QLatin1String("while") || w == QLatin1String("until")) {
                    push("loop", i);
                    command = true;
                } else if (w == QLatin1String("for") || w == QLatin1String("select")) {
                    push("loop", i);
                } else if (w == QLatin1String("case")) {
                    push("case", i);
                } else if (w == QLatin1String("{")) {
                    push("{", i);
                    command = true;
                } else if (w == QLatin1String("function")) {
                    function = true;
                } else if (w == QLatin1String("then") || w == QLatin1String("do") || w == QLatin1String("else")
                           || w == QLatin1String("elif") || w == QLatin1String("!") || w == QLatin1String("time")) {
                    command = true;
                } else if ((w == QLatin1String("fi") && !pop("if")) || (w == QLatin1String("done") && !pop("loop"))
                           || (w == QLatin1String("esac") && !pop("case")) || (w == QLatin1String("}") && !pop("{"))) {
                    return false;
                }
            }
            previous = w;
        }
        return true;
    }

    ReindentText &t;
    ReindentComments m_comments;
    QList<Frame> m_frames;
};

// Chaînes, arguments et commentaires entre crochets de CMake, lus ici : la coloration de
// QScintilla ne connaît pas « [[ … ]] » et s'y perd à la première apostrophe ou guillemet.
// Remplit code et startsIn ; false si l'un d'eux n'est jamais fermé.
bool readCMake(ReindentText &t)
{
    static const QRegularExpression bracket(QStringLiteral(R"(\G#?\[(=*)\[)"));
    bool quote = false;
    QByteArray closing;        // « ]==] » attendu
    for (qsizetype i = 0; i < t.size(); ++i) {
        const QByteArray &s = t.lines.at(i).text;
        const QString latin = QString::fromLatin1(s);   // un caractère par octet
        QByteArray &code = t.code[i];
        t.lines[i].startsIn = quote || !closing.isEmpty() ? Reindenter::String : Reindenter::Code;
        for (qsizetype k = 0; k < s.size();) {
            if (!closing.isEmpty()) {
                const qsizetype end = s.indexOf(closing, k);
                const qsizetype stop = end < 0 ? s.size() : end + closing.size();
                for (; k < stop; ++k)
                    code[k] = ' ';
                if (end >= 0)
                    closing.clear();
                continue;
            }
            const char c = s.at(k);
            if (c == '\\') {
                code[k] = '"';
                if (k + 1 < s.size())
                    code[k + 1] = '"';
                k += 2;
                continue;
            }
            if (quote || c == '"') {
                if (c == '"')
                    quote = !quote;
                code[k++] = '"';
                continue;
            }
            const QRegularExpressionMatch open = bracket.match(latin, k);
            if (open.hasMatch()) {
                closing = ']' + open.captured(1).toLatin1() + ']';
                for (; k < open.capturedEnd(); ++k)
                    code[k] = ' ';
                continue;
            }
            if (c == '#') {
                for (; k < s.size(); ++k)
                    code[k] = ' ';
                break;
            }
            ++k;
        }
    }
    return !quote && closing.isEmpty();
}

} // namespace

bool ReindentRules::bash(ReindentText &t)
{
    return BashRule(t).run();
}

bool ReindentRules::cmake(ReindentText &t)
{
    static const QRegularExpression command(QStringLiteral(R"(^(\w+)\s*\()"));
    static const QStringList openers = {QStringLiteral("if"), QStringLiteral("foreach"), QStringLiteral("while"),
                                        QStringLiteral("function"), QStringLiteral("macro"), QStringLiteral("block")};
    if (!readCMake(t))
        return false;

    ReindentComments comments(t);
    QStringList blocks;
    int depth = 0;            // parenthèses de la commande en cours
    qsizetype start = 0;      // sa première ligne
    for (qsizetype i = 0; i < t.size(); ++i) {
        const QByteArray c = t.trimmedCode(i);
        if (t.lines.at(i).startsIn == Reindenter::String) {
            t.keep(i);
        } else if (t.isBlank(i)) {
            continue;
        } else if (t.isComment(i)) {
            comments.add(i, depth > 0 ? t.continued(i, start) : static_cast<int>(blocks.size()) * t.unit);
        } else if (depth > 0) {
            t.set(i, c.startsWith(')') ? t.now.at(start) : t.continued(i, start));
            comments.resolve(i, c.startsWith(')'));
        } else {
            const QString word = command.match(QString::fromLatin1(c)).captured(1).toLower();
            const bool ends = word.startsWith(QLatin1String("end")) && openers.contains(word.mid(3));
            const bool middle = word == QLatin1String("else") || word == QLatin1String("elseif");
            if (ends && (blocks.isEmpty() || blocks.takeLast() != word.mid(3)))
                return false;
            if (middle && (blocks.isEmpty() || blocks.last() != QLatin1String("if")))
                return false;
            t.set(i, static_cast<int>(blocks.size() - (middle ? 1 : 0)) * t.unit);
            comments.resolve(i, ends || middle);
            if (openers.contains(word))
                blocks << word;
            start = i;
        }
        depth = std::max(0, depth + static_cast<int>(c.count('(') - c.count(')')));
    }
    comments.finish();
    return blocks.isEmpty() && depth == 0;
}
