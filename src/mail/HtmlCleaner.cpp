#include "mail/HtmlCleaner.h"

#include <QHash>
#include <QList>
#include <QSet>

namespace {

using namespace Qt::StringLiterals;

const QSet<QString> &blocks()
{
    static const QSet<QString> names{u"p"_s, u"div"_s, u"table"_s, u"tr"_s, u"td"_s, u"th"_s, u"ul"_s, u"ol"_s,
                                     u"li"_s, u"h1"_s, u"h2"_s, u"h3"_s, u"h4"_s, u"h5"_s, u"h6"_s, u"blockquote"_s,
                                     u"pre"_s, u"dl"_s, u"dt"_s, u"dd"_s, u"center"_s, u"address"_s, u"caption"_s};
    return names;
}

// Balises souvent laissées ouvertes : la suivante du même groupe ferme la précédente.
QString implicitGroup(const QString &name)
{
    if (name == "td"_L1 || name == "th"_L1)
        return u"td"_s;
    if (name == "dt"_L1 || name == "dd"_L1)
        return u"dt"_s;
    return name == "p"_L1 || name == "li"_L1 || name == "tr"_L1 ? name : QString();
}

bool isContainer(const QString &name)
{
    return name == "table"_L1 || name == "ul"_L1 || name == "ol"_L1 || name == "dl"_L1 || name == "div"_L1
           || name == "blockquote"_L1;
}

class Cleaner
{
public:
    explicit Cleaner(const QString &html) : m_html(html) {}

    QString run()
    {
        m_out.reserve(m_html.size());
        while (m_pos < m_html.size()) {
            const qsizetype open = m_html.indexOf(u'<', m_pos);
            m_out += QStringView(m_html).sliced(m_pos, (open < 0 ? m_html.size() : open) - m_pos);
            if (open < 0)
                break;
            m_pos = open + 1;
            markup();
        }
        while (!m_open.isEmpty())
            pop();
        return m_out;
    }

private:
    struct Element
    {
        QString name;
        bool written;
    };

    QChar at(qsizetype pos) const { return pos < m_html.size() ? m_html[pos] : QChar(); }

    // Reprend après text ; introuvable : fin du document, comme un navigateur.
    void skipPast(const QString &text)
    {
        const qsizetype found = m_html.indexOf(text, m_pos, Qt::CaseInsensitive);
        m_pos = found < 0 ? m_html.size() : found + text.size();
    }

    // m_pos est juste après « < ».
    void markup()
    {
        const QChar c = at(m_pos);
        if (QStringView(m_html).sliced(m_pos).startsWith("!--"_L1)) {
            m_pos += 3;
            skipPast(u"-->"_s);
        } else if (c == u'!' || c == u'?') {
            skipPast(u">"_s);
        } else if (c == u'/') {
            ++m_pos;
            const QString name = tagName();
            skipPast(u">"_s);
            closeTag(name);
        } else if (c.isLetter()) {
            openTag();
        } else {
            m_out += "&lt;"_L1;   // « a < b »
        }
    }

    QString tagName()
    {
        const qsizetype start = m_pos;
        while (m_pos < m_html.size() && !m_html[m_pos].isSpace() && m_html[m_pos] != u'>' && m_html[m_pos] != u'/')
            ++m_pos;
        return m_html.mid(start, qMin<qsizetype>(m_pos - start, 32)).toLower();
    }

    void openTag()
    {
        const QString name = tagName();
        const QString attributes = readAttributes();
        if (name == "script"_L1 || name == "style"_L1 || name == "title"_L1) {
            skipPast("</"_L1 + name);
            skipPast(u">"_s);
        } else if (name == "br"_L1 || name == "hr"_L1) {
            m_out += u'<' + name + u'>';
        } else if (blocks().contains(name) || name == "a"_L1 || name == "span"_L1) {
            closeImplicit(implicitGroup(name));
            const bool written = m_open.size() < HtmlCleaner::MaxDepth;
            if (written)
                m_out += u'<' + name + attributes + u'>';
            else if (blocks().contains(name))
                m_out += "<br>"_L1;
            m_open << Element{name, written};
            ++m_counts[name];
        }
    }

    // Seuls href et style comptent pour le texte (lien, « white-space:pre »).
    QString readAttributes()
    {
        QString kept;
        while (m_pos < m_html.size() && m_html[m_pos] != u'>') {
            if (m_html[m_pos].isSpace() || m_html[m_pos] == u'/' || m_html[m_pos] == u'=') {
                ++m_pos;
                continue;
            }
            const qsizetype start = m_pos;
            while (m_pos < m_html.size() && !m_html[m_pos].isSpace() && m_html[m_pos] != u'=' && m_html[m_pos] != u'>')
                ++m_pos;
            const QString name = m_html.mid(start, qMin<qsizetype>(m_pos - start, 32)).toLower();
            while (at(m_pos).isSpace())
                ++m_pos;
            if (at(m_pos) != u'=')
                continue;
            ++m_pos;
            QString value = readValue();
            if (name == "href"_L1 || name == "style"_L1) {
                value.replace(u'"', "&quot;"_L1).replace(u'<', "&lt;"_L1).replace(u'>', "&gt;"_L1);
                kept += u' ' + name + "=\""_L1 + value + u'"';
            }
        }
        ++m_pos;
        return kept;
    }

    QString readValue()
    {
        while (at(m_pos).isSpace())
            ++m_pos;
        const QChar quote = at(m_pos);
        const qsizetype start = m_pos;
        if (quote == u'"' || quote == u'\'') {
            const qsizetype end = m_html.indexOf(quote, start + 1);
            m_pos = end < 0 ? m_html.size() : end + 1;
            return m_html.mid(start + 1, m_pos - start - 2);
        }
        while (m_pos < m_html.size() && !m_html[m_pos].isSpace() && m_html[m_pos] != u'>')
            ++m_pos;
        return m_html.mid(start, m_pos - start);
    }

    void closeImplicit(const QString &group)
    {
        if (group.isEmpty())
            return;
        const qsizetype last = qMax<qsizetype>(0, m_open.size() - HtmlCleaner::MaxDepth);
        for (qsizetype i = m_open.size() - 1; i >= last; --i) {
            const QString &name = m_open.at(i).name;
            if (implicitGroup(name) == group) {
                while (m_open.size() > i)
                    pop();
                return;
            }
            if (isContainer(name))
                return;
        }
    }

    void closeTag(const QString &name)
    {
        if (m_counts.value(name) == 0)   // rien à fermer, sans parcourir la pile
            return;
        while (m_open.last().name != name)
            pop();
        pop();
    }

    void pop()
    {
        const Element element = m_open.takeLast();
        --m_counts[element.name];
        if (element.written)
            m_out += "</"_L1 + element.name + u'>';
    }

    const QString &m_html;
    qsizetype m_pos = 0;
    QString m_out;
    QList<Element> m_open;
    QHash<QString, int> m_counts;   // éléments ouverts, par nom
};

} // namespace

QString HtmlCleaner::clean(const QString &html)
{
    return Cleaner(html).run();
}
