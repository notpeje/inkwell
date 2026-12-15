// Réindentation de HTML et XML, d'après leurs balises.

#include "editor/ReindentRules.h"

#include <QRegularExpression>

#include <algorithm>

namespace {

class MarkupRule
{
public:
    explicit MarkupRule(ReindentText &text) : t(text), m_html(text.language == QLatin1String("html")) {}

    bool run()
    {
        for (qsizetype i = 0; i < t.size(); ++i) {
            if (t.isBlank(i))
                continue;
            const QByteArray &line = t.lines.at(i).text;
            place(i, line.trimmed());
            if (!scan(i, line))
                return false;
        }
        return m_html || (m_frames.isEmpty() && m_state == Text);
    }

private:
    enum State { Text, Tag, EndTag, Until, Raw, Pre };

    struct Frame
    {
        QByteArray name;
        int indent;
        qsizetype line;
        int inner;   // -1 : à déduire de la première ligne (<html>)
    };

    // Balise au début de s : nom, en minuscules pour HTML.
    QByteArray nameAt(const QByteArray &s, qsizetype at) const
    {
        qsizetype end = at;
        while (end < s.size() && !QByteArrayLiteral(" \t/>").contains(s.at(end)))
            ++end;
        const QByteArray name = s.mid(at, end - at);
        return m_html ? name.toLower() : name;
    }

    qsizetype find(const QByteArray &name, qsizetype below) const
    {
        for (qsizetype k = below - 1; k >= 0; --k) {
            if (m_frames.at(k).name == name)
                return k;
        }
        return -1;
    }

    static bool isLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }

    // <li>, <p>, <td>… sans balise fermante : fermés par la balise name.
    bool impliesEnd(const QByteArray &name) const
    {
        static const QList<QByteArrayList> groups = {{"li"}, {"dt", "dd"}, {"td", "th"}, {"tr"}, {"option"}};
        static const QByteArrayList blocks = {"p", "div", "ul", "ol", "dl", "table", "pre", "form", "section",
                                              "article", "header", "footer", "nav", "main", "aside", "blockquote",
                                              "h1", "h2", "h3", "h4", "h5", "h6", "hr", "figure", "fieldset"};
        if (!m_html || m_frames.isEmpty())
            return false;
        const QByteArray &top = m_frames.last().name;
        if (top == "p")
            return blocks.contains(name);
        return std::any_of(groups.begin(), groups.end(),
                           [&](const QByteArrayList &g) { return g.contains(top) && g.contains(name); });
    }

    int inner(qsizetype i)
    {
        if (m_frames.isEmpty())
            return 0;
        Frame &f = m_frames.last();
        if (f.inner < 0)   // <html> : <head> et <body> non indentés s'ils ne l'étaient pas
            f.inner = f.indent + (t.old.at(i) > t.old.at(f.line) ? t.unit : 0);
        return f.inner;
    }

    void place(qsizetype i, const QByteArray &s)
    {
        switch (m_state) {
        case Text: {
            qsizetype level = m_frames.size();
            for (qsizetype at = 0; s.mid(at, 2) == "</";) {
                const qsizetype found = find(nameAt(s, at + 2), level);
                if (found < 0)
                    break;
                level = found;
                const qsizetype end = s.indexOf('>', at);
                if (end < 0)
                    break;
                at = end + 1;
                while (at < s.size() && (s.at(at) == ' ' || s.at(at) == '\t'))
                    ++at;
            }
            if (level < m_frames.size())
                t.set(i, m_frames.at(level).indent);
            else if (s.size() > 1 && s.front() == '<' && impliesEnd(nameAt(s, 1)))
                t.set(i, m_frames.last().indent);
            else
                t.set(i, inner(i));
            break;
        }
        case Tag:
        case EndTag:
            if (m_quote)
                t.keep(i);
            else if (s.startsWith('>') || s.startsWith("/>"))
                t.set(i, t.now.at(m_start));
            else
                t.set(i, t.continued(i, m_start));
            break;
        case Until:
            if (m_until == "]]>")
                t.keep(i);
            else
                t.set(i, t.shifted(i, m_start));
            break;
        case Raw:
            if (s.toLower().startsWith(QByteArray("</" + m_rawName))) {
                t.set(i, m_frames.last().indent);
            } else if (m_rawFirst < 0) {
                m_rawFirst = i;
                t.set(i, m_frames.last().indent + t.unit);
            } else {
                t.set(i, t.shifted(i, m_rawFirst));
            }
            break;
        case Pre:
            t.keep(i);
            break;
        }
    }

    bool closeTag(const QByteArray &name)
    {
        const qsizetype found = find(name, m_frames.size());
        if (!m_html && (found < 0 || found != m_frames.size() - 1))
            return false;
        if (found >= 0)
            m_frames.resize(found);
        return true;
    }

    void openTag(const QByteArray &name)
    {
        static const QByteArrayList empty = {"area", "base", "br", "col", "embed", "hr", "img", "input", "link",
                                             "meta", "param", "source", "track", "wbr"};
        m_state = Text;
        if (m_html && empty.contains(name))
            return;
        const int indent = t.now.at(m_start);
        m_frames << Frame{name, indent, m_start, m_html && name == "html" ? -1 : indent + t.unit};
        if (!m_html)
            return;
        if (name == "script" || name == "style") {
            m_state = Raw;
            m_rawName = name;
            m_rawFirst = -1;
        } else if (name == "pre" || name == "textarea") {
            m_state = Pre;
            m_rawName = name;
        }
    }

    bool scan(qsizetype i, const QByteArray &s)
    {
        qsizetype k = t.indentLength(i);
        while (k < s.size()) {
            switch (m_state) {
            case Text: {
                k = s.indexOf('<', k);
                if (k < 0)
                    return true;
                const QByteArray rest = s.mid(k, 9);
                m_start = i;
                if (rest.startsWith("<!--") || rest.startsWith("<![CDATA[") || rest.startsWith("<?")) {
                    m_until = rest.startsWith("<!--") ? "-->" : (rest.startsWith("<?") ? "?>" : "]]>");
                    m_state = Until;
                    k += rest.startsWith("<?") ? 2 : 4;
                } else if (rest.startsWith("<!")) {
                    m_until = s.indexOf('[', k) >= 0 ? "]>" : ">";
                    m_state = Until;
                    k += 2;
                } else if (rest.startsWith("</")) {
                    if (!closeTag(nameAt(s, k + 2)))
                        return false;
                    m_state = EndTag;
                    k += 2;
                } else if (rest.size() > 1 && isLetter(rest.at(1))) {
                    m_name = nameAt(s, k + 1);
                    if (impliesEnd(m_name))
                        m_frames.removeLast();
                    m_state = Tag;
                    k += 1 + m_name.size();
                } else {
                    ++k;
                }
                break;
            }
            case Tag:
            case EndTag: {
                const char c = s.at(k);
                if (m_quote) {
                    if (c == m_quote)
                        m_quote = 0;
                } else if (c == '"' || c == '\'') {
                    m_quote = c;
                } else if (c == '>') {
                    if (m_state == EndTag || (k > 0 && s.at(k - 1) == '/'))
                        m_state = Text;
                    else
                        openTag(m_name);
                }
                ++k;
                break;
            }
            case Until: {
                const qsizetype end = s.indexOf(m_until, k);
                if (end < 0)
                    return true;
                k = end + m_until.size();
                m_state = Text;
                break;
            }
            case Raw:
            case Pre: {
                const qsizetype end = s.toLower().indexOf(QByteArray("</" + m_rawName), k);
                if (end < 0)
                    return true;
                k = end;
                m_state = Text;
                break;
            }
            }
        }
        return true;
    }

    ReindentText &t;
    const bool m_html;
    QList<Frame> m_frames;
    State m_state = Text;
    qsizetype m_start = 0;      // ligne où la balise ou le commentaire en cours commence
    char m_quote = 0;
    QByteArray m_name;
    QByteArray m_until;         // fin attendue : « --> », « ]]> »…
    QByteArray m_rawName;
    qsizetype m_rawFirst = -1;  // première ligne de contenu de <script> ou <style>
};

} // namespace

bool ReindentRules::markup(ReindentText &t)
{
    return MarkupRule(t).run();
}
