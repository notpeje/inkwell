// Réindentation des langages à accolades (C, C++, Java, JavaScript, JSON, CSS).

#include "editor/ReindentRules.h"

#include <QRegularExpression>

#include <algorithm>

namespace {

bool matches(const QRegularExpression &re, const QByteArray &s)
{
    return re.match(QString::fromUtf8(s)).hasMatch();
}

bool endsWithAny(const QByteArray &s, std::initializer_list<const char *> ends)
{
    return std::any_of(ends.begin(), ends.end(), [&s](const char *e) { return s.endsWith(e); });
}

bool isCloser(char c)
{
    return c == ')' || c == ']' || c == '}';
}

// Instruction « if (…) », « for (…) », « else », « do » sans accolade : la suivante en dépend.
bool isHeader(const QByteArray &stmt)
{
    static const QRegularExpression re(QStringLiteral(
        R"(^(else|do|(else\s+)?(if|for|while|foreach|Q_FOREACH)\b[^()]*\(\))$)"));
    return matches(re, stmt);
}

class BraceRule
{
public:
    explicit BraceRule(ReindentText &text)
        : t(text)
        , m_comments(text)
        , m_css(text.language == QLatin1String("css"))
        , m_json(text.language == QLatin1String("json"))
        , m_cpp(text.language == QLatin1String("c") || text.language == QLatin1String("cpp"))
    {
        Frame root;
        root.kind = m_json ? List : Block;
        root.inner = 0;
        m_frames << root;
    }

    bool run()
    {
        for (qsizetype i = 0; i < t.size(); ++i) {
            if (t.isBlank(i))
                continue;
            if (m_cpp && t.lines.at(i).startsIn == Reindenter::Code && t.trimmedCode(i).startsWith('#')) {
                i = directive(i);
                continue;
            }
            const char in = t.lines.at(i).startsIn;
            if (in == Reindenter::String) {
                t.keep(i);
            } else if (in == Reindenter::Code) {
                if (t.isComment(i)) {
                    m_comments.add(i, commentColumn(i));
                    continue;
                }
                const QByteArray c = t.trimmedCode(i);
                t.set(i, column(i, c));
                m_comments.resolve(i, isCloser(c.front()));
            }
            scan(i);
        }
        m_comments.finish();
        return true;
    }

private:
    enum FrameKind { Block, Class, Namespace, Switch, List, Paren };

    // Un « { », « [ » ou « ( » ouvert, et l'instruction en cours à ce niveau.
    struct Frame
    {
        char open = 0;
        FrameKind kind = Block;
        int indent = 0;            // colonne de la ligne qui l'ouvre, donc de sa fermeture
        qsizetype line = 0;
        bool last = true;          // rien après l'ouverture sur sa ligne
        int inner = -1;            // colonne du contenu ; -1 : à déduire de la première ligne
        int label = -1;            // colonne de « case » et « public: »
        QByteArray stmt;           // code de l'instruction, sans le contenu des parenthèses
        qsizetype stmtLine = 0;
        int stmtIndent = 0;
        int header = -1;           // colonne du « if (…) » sans accolade dont dépend la suite
        QList<int> ifs;            // colonnes des « if » qui peuvent encore avoir un « else »
    };

    static bool isBlock(const Frame &f) { return f.kind != List && f.kind != Paren; }

    static void endStatement(Frame &f)
    {
        f.stmt.clear();
        f.header = -1;
    }

    // Colonne du contenu d'un bloc, fixée par sa première ligne pour namespace et switch.
    int inner(Frame &f, qsizetype i)
    {
        if (f.inner < 0) {
            const bool indented = t.old.at(i) > t.old.at(f.line);
            if (f.kind == Switch) {
                f.label = f.indent + (indented ? t.unit : 0);
                f.inner = f.label + t.unit;
            } else {   // namespace : contenu non indenté s'il ne l'était pas
                f.inner = f.indent + (indented ? t.unit : 0);
            }
        }
        return f.inner;
    }

    int commentColumn(qsizetype i)
    {
        Frame f = m_frames.last();   // copie : un commentaire ne décide de rien
        if (!isBlock(f) && !f.last)
            return t.continued(i, f.line);
        if (f.header >= 0)
            return f.header + t.unit;
        return inner(f, i);
    }

    bool isLabel(const Frame &f, const QByteArray &c) const
    {
        static const QRegularExpression cases(QStringLiteral(R"(^(case\b|default\s*(:|->)))"));
        static const QRegularExpression access(QStringLiteral(
            R"(^(public|private|protected|signals|Q_SIGNALS)(\s+\w+)?\s*:(?!:))"));
        return (f.kind == Switch && matches(cases, c)) || (f.kind == Class && m_cpp && matches(access, c));
    }

    // La ligne c prolonge-t-elle l'instruction stmt ?
    bool isContinuation(const QByteArray &stmt, const QByteArray &c) const
    {
        static const QRegularExpression words(QStringLiteral(
            R"(^(extends|implements|throws|noexcept|override|instanceof|and|or)\b)"));
        static const QRegularExpression property(QStringLiteral(R"(^[\w-]+\s*:(\s|$))"));
        if (m_css)   // « a:hover, » en fin de ligne : sélecteur suivant, pas une suite
            return matches(property, stmt);
        if (QByteArrayLiteral(":.,?&|+-*/=<>%^").contains(c.front()) && !c.startsWith("++") && !c.startsWith("--"))
            return true;
        if (c.startsWith('"') && stmt.endsWith('"'))
            return true;
        if (endsWithAny(stmt, {"=>", "->"}))
            return true;
        if (endsWithAny(stmt, {"++", "--"}))
            return false;
        return QByteArrayLiteral("=+-*/&|?,<%^:").contains(stmt.back()) || matches(words, c);
    }

    int column(qsizetype i, const QByteArray &c)
    {
        // Fermeture en tête (« } », « }); ») : au niveau de la ligne qui a ouvert. Sans
        // ouverture, colonne 0 (celle du premier niveau).
        if (isCloser(c.front()))
            return m_frames.last().indent;

        Frame &f = m_frames.last();
        const QByteArray stmt = f.stmt.trimmed();
        if (!isBlock(f)) {
            if (!f.last)
                return t.continued(i, f.line);   // aligné à la main sur le premier argument
            if (stmt.isEmpty())
                return inner(f, i);
            if (t.old.at(i) > t.old.at(f.stmtLine))
                return t.shifted(i, f.stmtLine);
            if (c.startsWith('"') && stmt.endsWith('"'))
                return t.now.at(f.stmtLine);   // chaînes à la suite, une par ligne
            return isContinuation(stmt, c) ? t.now.at(f.stmtLine) + t.unit : inner(f, i);
        }

        if (isLabel(f, c)) {
            endStatement(f);
            inner(f, i);
            return f.label;
        }
        if (!stmt.isEmpty()) {
            if (c.startsWith('{'))
                return f.stmtIndent;
            if (isContinuation(stmt, c))
                return t.continued(i, f.stmtLine);
            endStatement(f);   // « Q_OBJECT », « template<…> », JavaScript sans « ; »
        }
        static const QRegularExpression otherwise(QStringLiteral(R"(^else\b)"));
        if (f.header >= 0)
            return c.startsWith('{') ? f.header : f.header + t.unit;
        if (!f.ifs.isEmpty() && matches(otherwise, c))
            return f.ifs.last();
        return inner(f, i);
    }

    FrameKind braceKind(const Frame &parent) const
    {
        static const QRegularExpression spaces(QStringLiteral(R"(^((inline|export)\s+)*namespace\b|^extern\s*"+$)"));
        static const QRegularExpression switches(QStringLiteral(R"(^switch\b)"));
        static const QRegularExpression classes(QStringLiteral(R"(^[^=(]*\b(class|struct|union|interface)\b[^=(]*$)"));
        static const QRegularExpression enums(QStringLiteral(R"(^[^=(]*\benum\b[^=(]*$)"));
        static const QRegularExpression words(QStringLiteral(
            R"(\b(else|do|try|finally|static|const|final|override|noexcept|mutable)$)"));
        if (m_json)
            return List;
        if (m_css)
            return Block;
        const QByteArray s = parent.stmt.trimmed();
        if (s.isEmpty())
            return isBlock(parent) ? Block : List;
        if (matches(spaces, s))
            return Namespace;
        if (matches(switches, s))
            return Switch;
        if (matches(enums, s))
            return List;
        if (matches(classes, s))
            return Class;
        if (endsWithAny(s, {")", "]", "=>"}) || matches(words, s))
            return Block;
        // « -> Type { », « throws X { », « : m_a{1} { »
        return s.contains(')') && (!s.contains('=') || s.contains("->")) ? Block : List;
    }

    void open(qsizetype i, char c, bool last)
    {
        Frame &parent = m_frames.last();
        Frame f;
        f.open = c;
        f.line = i;
        f.last = last;
        f.kind = c == '{' ? braceKind(parent) : (c == '[' ? List : Paren);
        f.indent = t.now.at(i);
        if (isBlock(f) && isBlock(parent) && !parent.stmt.trimmed().endsWith(']') && !parent.stmt.trimmed().isEmpty()) {
            f.indent = parent.stmtIndent;   // « if (a &&⏎ b) { » : au niveau du « if »
            f.line = parent.stmtLine;
        }
        if (f.kind == Class)
            f.label = f.indent;
        if (f.kind != Namespace && f.kind != Switch)
            f.inner = f.indent + t.unit;
        parent.stmt += c;
        m_frames << f;
    }

    void close(char c)
    {
        const char opener = c == ')' ? '(' : (c == ']' ? '[' : '{');
        qsizetype at = m_frames.size() - 1;
        while (at > 0 && m_frames.at(at).open != opener)
            --at;
        if (at == 0)
            return;   // fermeture sans ouverture : ignorée
        const bool block = isBlock(m_frames.at(at));
        m_frames.resize(at);
        Frame &parent = m_frames.last();
        parent.stmt += c;
        if (block && isBlock(parent))
            endStatement(parent);
    }

    void scan(qsizetype i)
    {
        const QByteArray &c = t.code.at(i);
        for (qsizetype k = t.indentLength(i); k < c.size(); ++k) {
            const char ch = c.at(k);
            if (isCloser(ch)) {
                close(ch);
                continue;
            }
            Frame &f = m_frames.last();
            if (ch == ' ' || ch == '\t') {
                if (!f.stmt.isEmpty())
                    f.stmt += ' ';
                continue;
            }
            if (f.stmt.isEmpty())
                beginStatement(f, i, c.mid(k, 40));
            if (ch == '(' || ch == '[' || ch == '{') {
                open(i, ch, c.mid(k + 1).trimmed().isEmpty());
                continue;
            }
            if (ch == ';') {
                endStatement(f);
                continue;
            }
            if (ch == ',' && (!isBlock(f) || (m_css && !isContinuation(f.stmt.trimmed(), {})))) {
                f.stmt.clear();
                continue;
            }
            f.stmt += ch;
            if (ch == ':' && (k + 1 >= c.size() || c.at(k + 1) != ':') && (k == 0 || c.at(k - 1) != ':')
                && isLabel(f, f.stmt))
                endStatement(f);
        }
        Frame &f = m_frames.last();
        if (f.stmt.isEmpty())
            return;
        if (isBlock(f) && !m_css && isHeader(f.stmt.trimmed())) {
            f.header = f.stmtIndent;
            f.stmt.clear();
        } else {
            f.stmt += ' ';
        }
    }

    void beginStatement(Frame &f, qsizetype i, const QByteArray &code)
    {
        static const QRegularExpression otherwise(QStringLiteral(R"(^else\b)"));
        static const QRegularExpression condition(QStringLiteral(R"(^(else\s+)?if\b)"));
        f.stmtLine = i;
        f.stmtIndent = t.now.at(i);
        if (!isBlock(f) || m_css)
            return;
        if (matches(otherwise, code)) {
            if (!f.ifs.isEmpty())
                f.ifs.removeLast();
        } else if (f.header < 0) {
            f.ifs.clear();
        }
        if (matches(condition, code))
            f.ifs << f.stmtIndent;
    }

    // Directive du préprocesseur, laissée telle quelle avec ses lignes de suite. Chaque
    // branche d'un #if repart du même état : leurs accolades ne s'ajoutent pas.
    qsizetype directive(qsizetype i)
    {
        static const QRegularExpression re(QStringLiteral(R"(^#\s*(\w+))"));
        const QString word = re.match(QString::fromUtf8(t.trimmedCode(i))).captured(1);
        if (word.startsWith(QLatin1String("if")))
            m_conditions << m_frames;
        else if (word.startsWith(QLatin1String("el")) && !m_conditions.isEmpty())
            m_frames = m_conditions.last();
        else if (word == QLatin1String("endif") && !m_conditions.isEmpty())
            m_conditions.removeLast();
        t.keep(i);
        while (t.lines.at(i).text.endsWith('\\') && i + 1 < t.size())
            t.keep(++i);
        return i;
    }

    ReindentText &t;
    ReindentComments m_comments;
    const bool m_css;
    const bool m_json;
    const bool m_cpp;
    QList<Frame> m_frames;
    QList<QList<Frame>> m_conditions;
};

} // namespace

bool ReindentRules::braces(ReindentText &t)
{
    return BraceRule(t).run();
}
