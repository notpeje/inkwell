#include "notebook/NoteTemplates.h"

#include "notebook/FrontMatter.h"
#include "notebook/NotebookNames.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

namespace {

bool writeNew(const QString &path, const QByteArray &data)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::NewOnly) && file.write(data) == data.size();
}

// Retire la ligne « dossier: » de l'en-tête et renvoie sa valeur.
QString takeFolder(QStringList *lines)
{
    static const QRegularExpression folder(QStringLiteral("\\A(?:%1)[ \\t]*:(.*)\\z")
                                               .arg(NotebookNames::folderKeys().join(QLatin1Char('|'))));
    if (lines->value(0).trimmed() != QLatin1String("---"))
        return {};
    for (qsizetype i = 1; i < lines->size() && lines->at(i).trimmed() != QLatin1String("---"); ++i) {
        const auto match = folder.match(lines->at(i));
        if (!match.hasMatch())
            continue;
        lines->removeAt(i);
        QString value = match.captured(1).trimmed();
        if (value.size() >= 2 && value.front() == value.back()
            && (value.front() == QLatin1Char('"') || value.front() == QLatin1Char('\'')))
            value = value.mid(1, value.size() - 2);
        return value;
    }
    return {};
}

} // namespace

QString NoteTemplates::dir() const
{
    return NotebookNames::templatesDir(m_notebook);
}

void NoteTemplates::installDefaults(const QString &marker) const
{
    if (QFileInfo::exists(marker))
        return;
    const QDir folder(dir());
    if (!QDir().mkpath(folder.path()))
        return;
    // Jamais par-dessus une note du même nom.
    // Mots-clés à garder parmi ceux de NotebookNames, dans la langue voulue.
    writeNew(folder.filePath(tr("Contact.md")), tr("---\n"
                                       "type: contact\n"
                                       "dossier: Contacts\n"
                                       "téléphone:\n"
                                       "mail:\n"
                                       "adresse:\n"
                                       "ville:\n"
                                       "anniversaire:\n"
                                       "rencontré:\n"
                                       "tags:\n"
                                       "---\n"
                                       "\n"
                                       "# {{titre}}\n"
                                       "\n"
                                       "{{curseur}}\n").toUtf8());
    writeNew(folder.filePath(tr("Projet.md")), tr("---\n"
                                       "type: projet\n"
                                       "dossier: Projets\n"
                                       "statut: en cours\n"
                                       "début: {{date}}\n"
                                       "échéance:\n"
                                       "lien:\n"
                                       "tags:\n"
                                       "---\n"
                                       "\n"
                                       "# {{titre}}\n"
                                       "\n"
                                       "## Objectif\n"
                                       "\n"
                                       "{{curseur}}\n"
                                       "\n"
                                       "## À faire\n"
                                       "\n"
                                       "- [ ]\n"
                                       "\n"
                                       "## Notes\n"
                                       "\n").toUtf8());
    QDir().mkpath(QFileInfo(marker).path());
    writeNew(marker, {});
}

QStringList NoteTemplates::names() const
{
    QStringList names;
    for (const QFileInfo &info : QDir(dir()).entryInfoList({QStringLiteral("*.md")}, QDir::Files | QDir::Readable))
        names << info.completeBaseName();
    names.sort(Qt::CaseInsensitive);
    return names;
}

bool NoteTemplates::instantiate(const QString &name, const QString &title, const QDateTime &now, Note *note) const
{
    QFile file(QDir(dir()).filePath(name + QStringLiteral(".md")));
    if (file.size() > MaxSize || !file.open(QIODevice::ReadOnly))
        return false;
    *note = fill(QString::fromUtf8(file.readAll()), title, now);
    return true;
}

NoteTemplates::Note NoteTemplates::fill(const QString &text, const QString &title, const QDateTime &now)
{
    Note note;
    QString source = text;
    source.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    QStringList lines = source.split(QLatin1Char('\n'));
    note.folder = takeFolder(&lines);

    // Un seul passage : un titre qui contient « {{date}} » reste tel quel.
    static const QRegularExpression field(QStringLiteral("\\{\\{[ \\t]*(\\p{L}+)[ \\t]*\\}\\}"),
                                         QRegularExpression::UseUnicodePropertiesOption);
    for (qsizetype l = 0; l < lines.size(); ++l) {
        const QString &line = lines.at(l);
        QString out;
        qsizetype from = 0;
        auto it = field.globalMatch(line);
        while (it.hasNext()) {
            const auto match = it.next();
            out += line.mid(from, match.capturedStart() - from);
            from = match.capturedEnd();
            switch (NotebookNames::field(match.captured(1))) {
            case NotebookNames::Field::Title: out += title; break;
            case NotebookNames::Field::Date: out += now.toString(QStringLiteral("yyyy-MM-dd")); break;
            case NotebookNames::Field::Time: out += now.toString(QStringLiteral("HH:mm")); break;
            case NotebookNames::Field::Cursor:
                if (note.line < 0) {   // le premier compte
                    note.line = static_cast<int>(l);
                    note.column = static_cast<int>(out.toUcs4().size());
                }
                break;
            case NotebookNames::Field::Unknown: out += match.captured(); break;
            }
        }
        lines[l] = out + line.mid(from);
    }
    note.text = lines.join(QLatin1Char('\n'));
    return note;
}

QString NoteTemplates::folderPath(const QString &folder) const
{
    const QString root = QFileInfo(m_notebook).canonicalFilePath();
    const QString path = QDir::cleanPath(root + QLatin1Char('/') + folder);
    if (path != root && !path.startsWith(root + QLatin1Char('/')))
        return {};
    // Première partie qui existe : un lien ne doit pas mener dehors.
    QString existing = path;
    while (!QFileInfo::exists(existing) && !QFileInfo(existing).isSymLink())
        existing = QFileInfo(existing).path();
    const QString real = QFileInfo(existing).canonicalFilePath();
    return real == root || real.startsWith(root + QLatin1Char('/')) ? path : QString();
}

NoteTemplates::Type NoteTemplates::forType(const QString &type) const
{
    for (const QString &name : names()) {
        QFile file(QDir(dir()).filePath(name + QStringLiteral(".md")));
        if (file.size() > MaxSize || !file.open(QIODevice::ReadOnly))
            continue;
        const FrontMatter::Properties properties = FrontMatter::read(QString::fromUtf8(file.readAll()));
        if (FrontMatter::value(properties, QStringLiteral("type")).compare(type, Qt::CaseInsensitive) != 0)
            continue;
        Type result{name, {}};
        for (const auto &property : properties)
            result.keys << property.first;
        return result;
    }
    return {};
}

QString NoteTemplates::templateText(const QString &name) const
{
    if (name.isEmpty())
        return {};
    QFile file(QDir(dir()).filePath(name + QStringLiteral(".md")));
    if (file.size() > MaxSize || !file.open(QIODevice::ReadOnly))
        return {};
    QString text = QString::fromUtf8(file.readAll());
    text.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    QStringList lines = text.split(QLatin1Char('\n'));
    takeFolder(&lines);
    return lines.join(QLatin1Char('\n'));
}

QString NoteTemplates::forFolder(const QString &folder) const
{
    const auto clean = [](QString path) {
        path = QDir::cleanPath(path.trimmed());
        while (path.startsWith(QLatin1Char('/')))
            path.remove(0, 1);
        return path == QLatin1String(".") ? QString() : path;
    };
    const QString wanted = clean(folder);
    if (wanted.isEmpty())
        return {};
    for (const QString &name : names()) {
        QFile file(QDir(dir()).filePath(name + QStringLiteral(".md")));
        if (file.size() > MaxSize || !file.open(QIODevice::ReadOnly))
            continue;
        QString text = QString::fromUtf8(file.readAll());
        text.replace(QLatin1String("\r\n"), QLatin1String("\n"));
        QStringList lines = text.split(QLatin1Char('\n'));
        if (clean(takeFolder(&lines)).compare(wanted, Qt::CaseInsensitive) == 0)
            return name;
    }
    return {};
}
