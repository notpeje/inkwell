#include "opencode/AgentFile.h"

#include <utility>

namespace {

// Texte d'une valeur : guillemets et commentaire de fin ôtés.
QString scalar(QStringView raw)
{
    const QStringView text = raw.trimmed();
    if (text.size() >= 2 && (text.front() == u'"' || text.front() == u'\'')) {
        const qsizetype end = text.indexOf(text.front(), 1);
        if (end > 0)
            return text.sliced(1, end - 1).toString();
    }
    if (text.startsWith(u'#'))
        return {};
    const qsizetype comment = text.indexOf(QLatin1String(" #"));
    return (comment < 0 ? text : text.first(comment)).trimmed().toString();
}

// « clé: valeur » ; clé vide : autre chose. Une clé entre guillemets peut contenir « : ».
std::pair<QString, QString> entry(QStringView line)
{
    const QStringView text = line.trimmed();
    qsizetype from = 0;
    if (!text.isEmpty() && (text.front() == u'"' || text.front() == u'\'')) {
        from = text.indexOf(text.front(), 1);
        if (from < 0)
            return {};
    }
    const qsizetype colon = text.indexOf(u':', from);
    if (colon <= 0 || (colon + 1 < text.size() && !text[colon + 1].isSpace()))
        return {};
    return {scalar(text.first(colon)), text.sliced(colon + 1).trimmed().toString()};
}

qsizetype indentOf(QStringView line)
{
    qsizetype n = 0;
    while (n < line.size() && line[n] == u' ')
        ++n;
    return n;
}

// « > » ou « | » : le texte est dans les lignes en retrait qui suivent.
bool isBlockScalar(const QString &value)
{
    return value.startsWith(u'>') || value.startsWith(u'|');
}

QString joined(const QList<QStringView> &lines)
{
    QStringList words;
    for (const QStringView line : lines)
        words << line.trimmed().toString();
    return words.join(u' ');
}

bool isEffect(const QString &text)
{
    return text == QLatin1String("allow") || text == QLatin1String("ask") || text == QLatin1String("deny");
}

// Noms de la V1 vers ceux de la V2.
QString actionName(const QString &name)
{
    if (name == QLatin1String("bash"))
        return QStringLiteral("shell");
    if (name == QLatin1String("task"))
        return QStringLiteral("subagent");
    if (name == QLatin1String("write") || name == QLatin1String("patch"))
        return QStringLiteral("edit");
    return name;
}

// Une propriété d'une règle V2 ; faux : inconnue.
bool setField(AgentRule &rule, const std::pair<QString, QString> &field)
{
    const QString value = scalar(field.second);
    if (field.first == QLatin1String("action"))
        rule.action = value;
    else if (field.first == QLatin1String("resource"))
        rule.resource = value;
    else if (field.first == QLatin1String("effect"))
        rule.effect = value;
    else
        return false;
    return true;
}

// « { action: edit, resource: "*", effect: deny } »
bool readFlowRule(QStringView text, AgentRule &rule)
{
    text = text.trimmed();
    if (!text.startsWith(u'{') || !text.endsWith(u'}'))
        return false;
    text = text.sliced(1, text.size() - 2);
    qsizetype start = 0;
    QChar quote;
    for (qsizetype i = 0; i <= text.size(); ++i) {
        if (i < text.size()) {
            const QChar c = text[i];
            if (!quote.isNull()) {
                if (c == quote)
                    quote = QChar();
                continue;
            }
            if (c == u'"' || c == u'\'')
                quote = c;
            if (c != u',')
                continue;
        }
        const QStringView part = text.sliced(start, i - start).trimmed();
        if (!part.isEmpty() && !setField(rule, entry(part)))
            return false;
        start = i + 1;
    }
    return quote.isNull();
}

// Liste « permissions » de la V2.
bool readRules(const QList<QStringView> &lines, QList<AgentRule> &rules)
{
    QList<AgentRule> found;
    for (const QStringView line : lines) {
        QStringView text = line.trimmed();
        const bool starts = text.startsWith(u'-');
        if (starts) {
            found << AgentRule{};
            text = text.sliced(1).trimmed();
            if (text.isEmpty())
                continue;
        }
        if (found.isEmpty())
            return false;
        if (starts && text.startsWith(u'{')) {
            if (!readFlowRule(text, found.last()))
                return false;
        } else if (!setField(found.last(), entry(text))) {
            return false;
        }
    }
    for (AgentRule &rule : found) {
        if (rule.action.isEmpty() || !isEffect(rule.effect))
            return false;
        if (rule.resource.isEmpty())
            rule.resource = QStringLiteral("*");
    }
    rules << found;
    return true;
}

// Objet « permission » (effets) ou « tools » (vrai, faux) de la V1.
bool readLegacy(const QList<QStringView> &lines, bool tools, QList<AgentRule> &rules)
{
    QList<AgentRule> found;
    QString action;   // action dont les ressources suivent, en retrait
    qsizetype base = -1;
    for (const QStringView line : lines) {
        const auto [key, raw] = entry(line);
        if (key.isEmpty())
            return false;
        if (base < 0)
            base = indentOf(line);
        QString value = scalar(raw);
        if (tools)
            value = value == QLatin1String("true") ? QStringLiteral("allow")
                    : value == QLatin1String("false") ? QStringLiteral("deny") : QString();
        const bool nested = indentOf(line) > base;
        if (nested ? action.isEmpty() || !isEffect(value) : !value.isEmpty() && !isEffect(value))
            return false;
        if (nested) {
            found << AgentRule{action, key, value};
        } else if (value.isEmpty()) {
            if (tools)
                return false;
            action = actionName(key);
        } else {
            action.clear();
            found << AgentRule{actionName(key), QStringLiteral("*"), value};
        }
    }
    rules << found;
    return true;
}

bool covers(const QString &pattern, const QString &name)
{
    return pattern == QLatin1String("*") || pattern == name;
}

} // namespace

AgentFile AgentFile::parse(const QString &text)
{
    AgentFile file;
    const QList<QStringView> lines = QStringView(text).split(u'\n');
    if (lines.first().trimmed() != QLatin1String("---"))
        return file;
    for (qsizetype i = 1; i < lines.size() && lines[i].trimmed() != QLatin1String("---"); ++i) {
        const auto [key, raw] = entry(lines[i]);
        if (key.isEmpty() || indentOf(lines[i]) > 0)
            continue;
        const QString value = scalar(raw);
        // Lignes en retrait (ou liste au même niveau) qui suivent la clé.
        QList<QStringView> block;
        while (i + 1 < lines.size()) {
            const QStringView next = lines[i + 1];
            const QStringView content = next.trimmed();
            if (!content.isEmpty() && !content.startsWith(u'#')) {
                if (indentOf(next) == 0 && (!content.startsWith(u'-') || content == QLatin1String("---")))
                    break;
                block << next;
            }
            ++i;
        }
        if (key == QLatin1String("name"))
            file.name = value;
        else if (key == QLatin1String("description"))
            file.description = isBlockScalar(value) ? joined(block) : value;
        else if (key == QLatin1String("mode"))
            file.mode = value;
        else if (key == QLatin1String("model"))
            file.model = value;
        else if (key == QLatin1String("disabled") || key == QLatin1String("disable"))
            file.disabled = value == QLatin1String("true");
        else if (key == QLatin1String("permissions"))
            file.rulesUnread |= !value.isEmpty() ? value != QLatin1String("[]") : !readRules(block, file.rules);
        else if (key == QLatin1String("permission") && isEffect(value))
            file.rules << AgentRule{QStringLiteral("*"), QStringLiteral("*"), value};
        else if (key == QLatin1String("permission") || key == QLatin1String("tools"))
            file.rulesUnread |= !value.isEmpty() || !readLegacy(block, key == QLatin1String("tools"), file.rules);
    }
    return file;
}

QStringList AgentFile::calls() const
{
    QStringList names;
    for (const AgentRule &rule : rules) {
        if (rule.action != QLatin1String("subagent") || rule.resource == QLatin1String("*") || names.contains(rule.resource))
            continue;
        QString effect;
        for (const AgentRule &other : rules) {
            if (covers(other.action, rule.action) && covers(other.resource, rule.resource))
                effect = other.effect;
        }
        if (effect == QLatin1String("allow"))
            names << rule.resource;
    }
    return names;
}

bool AgentFile::mayLeaveFolder() const
{
    QString effect = QStringLiteral("allow");
    for (const AgentRule &rule : rules) {
        // Une règle limitée à certains chemins ne suffit pas à fermer, mais peut rouvrir.
        if (covers(rule.action, QStringLiteral("external_directory"))
            && (rule.resource == QLatin1String("*") || rule.effect == QLatin1String("allow")))
            effect = rule.effect;
    }
    return effect == QLatin1String("allow");
}
