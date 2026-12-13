#include "editor/Snippet.h"

#include <QHash>
#include <QSet>

#include <algorithm>
#include <vector>

namespace {

struct Node
{
    enum class Kind { Text, Field, Variable };
    Kind kind = Kind::Text;
    QString text;               // Text : contenu ; Variable : nom
    int index = 0;              // Field
    bool placeholder = false;   // ${n:…} : les enfants sont le défaut
    std::vector<Node> children;
};

bool isNameStart(QChar c)
{
    return (c >= QLatin1Char('a') && c <= QLatin1Char('z')) || (c >= QLatin1Char('A') && c <= QLatin1Char('Z'))
           || c == QLatin1Char('_');
}

bool isNameChar(QChar c)
{
    return isNameStart(c) || (c >= QLatin1Char('0') && c <= QLatin1Char('9'));
}

bool isDigit(QChar c)
{
    return c >= QLatin1Char('0') && c <= QLatin1Char('9');
}

// Analyse descendante ; une construction mal formée est rendue telle quelle.
class Parser
{
public:
    explicit Parser(const QString &source)
        : m_s(source)
    {
    }

    std::vector<Node> parse() { return parseUntil(false); }

private:
    static void addText(std::vector<Node> &out, QChar c)
    {
        if (out.empty() || out.back().kind != Node::Kind::Text)
            out.push_back(Node{});
        out.back().text += c;
    }

    // Jusqu'à la fin, ou jusqu'à une « } » non échappée (non consommée) dans un défaut.
    std::vector<Node> parseUntil(bool inPlaceholder)
    {
        std::vector<Node> out;
        const qsizetype n = m_s.size();
        while (m_pos < n) {
            const QChar c = m_s.at(m_pos);
            if (c == QLatin1Char('\\') && m_pos + 1 < n
                && QStringLiteral("$}\\").contains(m_s.at(m_pos + 1))) {
                addText(out, m_s.at(m_pos + 1));
                m_pos += 2;
            } else if (c == QLatin1Char('}') && inPlaceholder) {
                return out;
            } else if (c == QLatin1Char('$')) {
                const qsizetype start = m_pos;
                if (!parseDollar(out)) {
                    m_pos = start + 1;
                    addText(out, c);
                }
            } else {
                addText(out, c);
                ++m_pos;
            }
        }
        return out;
    }

    int readNumber()
    {
        int value = 0;
        while (m_pos < m_s.size() && isDigit(m_s.at(m_pos))) {
            value = std::min(value * 10 + m_s.at(m_pos).digitValue(), 9999);
            ++m_pos;
        }
        return value;
    }

    QString readName()
    {
        const qsizetype start = m_pos;
        while (m_pos < m_s.size() && isNameChar(m_s.at(m_pos)))
            ++m_pos;
        return m_s.mid(start, m_pos - start);
    }

    bool at(QChar c) const { return m_pos < m_s.size() && m_s.at(m_pos) == c; }

    // « ${1:…} » ou « ${NOM:…} » : défaut puis « } ».
    bool readDefault(Node &node)
    {
        ++m_pos;   // « : »
        node.children = parseUntil(true);
        if (!at(QLatin1Char('}')))
            return false;
        ++m_pos;
        return true;
    }

    // Transformation « ${1/re/fmt/opts} » : sautée jusqu'à l'accolade fermante.
    bool skipTransform()
    {
        int depth = 1;
        while (m_pos < m_s.size()) {
            const QChar c = m_s.at(m_pos++);
            if (c == QLatin1Char('\\'))
                ++m_pos;
            else if (c == QLatin1Char('{'))
                ++depth;
            else if (c == QLatin1Char('}') && --depth == 0)
                return true;
        }
        return false;
    }

    // m_pos sur « $ ». false (et sortie inchangée) si ce n'est pas une construction valide.
    bool parseDollar(std::vector<Node> &out)
    {
        ++m_pos;
        if (m_pos >= m_s.size())
            return false;
        Node node;
        const QChar c = m_s.at(m_pos);
        if (isDigit(c)) {
            node.kind = Node::Kind::Field;
            node.index = readNumber();
        } else if (isNameStart(c)) {
            node.kind = Node::Kind::Variable;
            node.text = readName();
        } else if (c == QLatin1Char('{')) {
            ++m_pos;
            if (m_pos < m_s.size() && isDigit(m_s.at(m_pos))) {
                node.kind = Node::Kind::Field;
                node.index = readNumber();
                if (at(QLatin1Char(':'))) {
                    node.placeholder = true;
                    if (!readDefault(node))
                        return false;
                } else if (at(QLatin1Char('/'))) {
                    if (!skipTransform())
                        return false;
                } else if (at(QLatin1Char('}'))) {
                    ++m_pos;
                } else {
                    return false;
                }
            } else if (m_pos < m_s.size() && isNameStart(m_s.at(m_pos))) {
                node.kind = Node::Kind::Variable;
                node.text = readName();
                if (at(QLatin1Char(':'))) {
                    if (!readDefault(node))
                        return false;
                } else if (at(QLatin1Char('}'))) {
                    ++m_pos;
                } else {
                    return false;
                }
            } else {
                return false;
            }
        } else {
            return false;
        }
        out.push_back(std::move(node));
        return true;
    }

    const QString &m_s;
    qsizetype m_pos = 0;
};

// Premier champ avec défaut de chaque numéro, dans l'ordre du texte : source des miroirs.
void collectDefaults(const std::vector<Node> &nodes, QHash<int, const Node *> &defaults)
{
    for (const Node &node : nodes) {
        if (node.kind == Node::Kind::Field && node.placeholder && !defaults.contains(node.index))
            defaults.insert(node.index, &node);
        collectDefaults(node.children, defaults);
    }
}

class Emitter
{
public:
    Emitter(const Snippet::Format &format, Snippet::Expansion &result)
        : m_format(format)
        , m_result(result)
    {
    }

    void run(const std::vector<Node> &nodes)
    {
        collectDefaults(nodes, m_defaults);
        write(nodes, true);
    }

private:
    void append(const QString &text)
    {
        for (const QChar c : text) {
            if (c == QLatin1Char('\t'))
                m_result.text += m_format.indentUnit;
            else if (c == QLatin1Char('\n'))
                m_result.text += m_format.newline;
            else if (c != QLatin1Char('\r'))
                m_result.text += c;
        }
    }

    // recordFields : false dans le texte recopié d'un miroir (ses champs n'en sont pas).
    void write(const std::vector<Node> &nodes, bool recordFields)
    {
        for (const Node &node : nodes) {
            switch (node.kind) {
            case Node::Kind::Text:
                append(node.text);
                break;
            case Node::Kind::Variable:
                write(node.children, recordFields);
                break;
            case Node::Kind::Field: {
                const int start = static_cast<int>(m_result.text.size());
                qsizetype slot = -1;
                const int parent = m_parent;
                if (recordFields) {
                    slot = m_result.fields.size();
                    m_result.fields.append({node.index, start, 0, parent});
                }
                if (node.placeholder) {
                    if (slot >= 0)
                        m_parent = static_cast<int>(slot);
                    write(node.children, recordFields);
                    m_parent = parent;
                } else if (const Node *def = m_defaults.value(node.index); def && !m_mirroring.contains(node.index)) {
                    m_mirroring.insert(node.index);   // « ${1:a$1} » ne boucle pas
                    write(def->children, false);
                    m_mirroring.remove(node.index);
                }
                if (slot >= 0)
                    m_result.fields[slot].length = static_cast<int>(m_result.text.size()) - start;
                break;
            }
            }
        }
    }

    const Snippet::Format &m_format;
    Snippet::Expansion &m_result;
    QHash<int, const Node *> m_defaults;
    QSet<int> m_mirroring;
    int m_parent = -1;   // champ en cours d'écriture (parent des champs qu'il contient)
};

} // namespace

Snippet::Expansion Snippet::expand(const QString &body, const Format &format)
{
    const std::vector<Node> nodes = Parser(body).parse();
    Expansion result;
    Emitter(format, result).run(nodes);
    return result;
}
