#include "editor/SymbolList.h"

#include <QRegularExpression>
#include <QStringList>

namespace {

using Symbol = SymbolList::Symbol;

// Parcourt une ligne Python et tient à jour la chaîne triple ouverte (« """ », « ''' » ou
// vide) d'une ligne à l'autre.
void scanPython(const QString &line, QString *open)
{
    qsizetype i = 0;
    while (i < line.size()) {
        if (!open->isEmpty()) {
            if (line.at(i) == QLatin1Char('\\')) {
                i += 2;
            } else if (QStringView(line).mid(i).startsWith(*open)) {
                i += 3;
                open->clear();
            } else {
                ++i;
            }
            continue;
        }
        const QChar c = line.at(i);
        if (c == QLatin1Char('#'))
            return;
        if (c != QLatin1Char('"') && c != QLatin1Char('\'')) {
            ++i;
            continue;
        }
        const QString triple(3, c);
        if (QStringView(line).mid(i).startsWith(triple)) {
            *open = triple;
            i += 3;
            continue;
        }
        // Chaîne simple : finie sur la ligne.
        for (++i; i < line.size() && line.at(i) != c; ++i) {
            if (line.at(i) == QLatin1Char('\\'))
                ++i;
        }
        ++i;
    }
}

QList<Symbol> parsePython(const QStringList &lines)
{
    static const QRegularExpression re(QStringLiteral("^([ \\t]*)(?:async[ \\t]+)?(?:def|class)[ \\t]+(\\w+)"),
                                       QRegularExpression::UseUnicodePropertiesOption);
    struct Scope { int indent; QString name; };
    QList<Scope> scopes;
    QList<Symbol> symbols;
    QString open;
    for (int i = 0; i < lines.size(); ++i) {
        const QString &line = lines.at(i);
        if (open.isEmpty()) {
            const QRegularExpressionMatch m = re.match(line);
            if (m.hasMatch()) {
                const int indent = static_cast<int>(m.capturedLength(1));
                while (!scopes.isEmpty() && scopes.constLast().indent >= indent)
                    scopes.removeLast();
                QStringList names;
                for (const Scope &s : std::as_const(scopes))
                    names << s.name;
                symbols << Symbol{m.captured(2), names.join(QLatin1Char('.')), i, static_cast<int>(m.capturedStart(2))};
                scopes << Scope{indent, m.captured(2)};
            }
        }
        scanPython(line, &open);
    }
    return symbols;
}

QList<Symbol> parseBash(const QStringList &lines)
{
    static const QRegularExpression function(
        QStringLiteral("^[ \\t]*(?:function[ \\t]+([^\\s(){}$\"'`;&|<>#]+)|([^\\s(){}$\"'`;&|<>#=]+)[ \\t]*\\([ \\t]*\\))"));
    static const QRegularExpression heredoc(QStringLiteral("(?<!<)<<(-?)[ \\t]*\\\\?(['\"]?)([A-Za-z_]\\w*)\\2"));
    QList<Symbol> symbols;
    QString end;        // fin du heredoc en cours
    bool tabs = false;  // <<- : tabulations permises avant la fin
    for (int i = 0; i < lines.size(); ++i) {
        const QString &line = lines.at(i);
        if (!end.isEmpty()) {
            QString candidate = line;
            while (tabs && candidate.startsWith(QLatin1Char('\t')))
                candidate.remove(0, 1);
            if (candidate == end)
                end.clear();
            continue;
        }
        if (line.trimmed().startsWith(QLatin1Char('#')))
            continue;
        const QRegularExpressionMatch m = function.match(line);
        if (m.hasMatch()) {
            const int group = m.capturedLength(1) > 0 ? 1 : 2;
            symbols << Symbol{m.captured(group), {}, i, static_cast<int>(m.capturedStart(group))};
        }
        const QRegularExpressionMatch h = heredoc.match(line);
        if (h.hasMatch()) {
            end = h.captured(3);
            tabs = h.capturedLength(1) > 0;
        }
    }
    return symbols;
}

} // namespace

bool SymbolList::supports(const QString &language)
{
    return language == QLatin1String("python") || language == QLatin1String("bash");
}

QList<SymbolList::Symbol> SymbolList::parse(const QString &language, const QString &text)
{
    if (!supports(language))
        return {};
    QStringList lines = text.split(QLatin1Char('\n'));
    for (QString &line : lines) {
        if (line.endsWith(QLatin1Char('\r')))
            line.chop(1);
    }
    return language == QLatin1String("python") ? parsePython(lines) : parseBash(lines);
}
