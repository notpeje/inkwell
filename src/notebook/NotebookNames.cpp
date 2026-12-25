#include "notebook/NotebookNames.h"

#include <QDir>
#include <QFileInfo>

namespace {

// Premier nom déjà présent dans le cahier, celui de la langue en tête ; sinon celui-ci.
QString existing(const QString &notebook, const QString &wanted, const QStringList &others)
{
    const QDir dir(notebook);
    for (const QString &name : QStringList{wanted} + others) {
        if (QFileInfo::exists(dir.filePath(name)))
            return dir.filePath(name);
    }
    return dir.filePath(wanted);
}

} // namespace

QString NotebookNames::templatesDir(const QString &notebook)
{
    return existing(notebook, tr("Modèles", "dossier"),
                    {QStringLiteral("Modèles"), QStringLiteral("Templates"), QStringLiteral("Plantillas"),
                     QStringLiteral("Vorlagen"), QStringLiteral("Modelli")});
}

QString NotebookNames::todoFile(const QString &notebook)
{
    return existing(notebook, tr("Tâches.todo", "fichier"),
                    {QStringLiteral("Tâches.todo"), QStringLiteral("Tasks.todo"), QStringLiteral("Tareas.todo"),
                     QStringLiteral("Aufgaben.todo"), QStringLiteral("Attività.todo")});
}

QStringList NotebookNames::folderKeys()
{
    return {QStringLiteral("dossier"), QStringLiteral("folder"), QStringLiteral("carpeta"),
            QStringLiteral("ordner"), QStringLiteral("cartella")};
}

NotebookNames::Field NotebookNames::field(const QString &word)
{
    static const QHash<QString, Field> fields = {
        {QStringLiteral("titre"), Field::Title},     {QStringLiteral("title"), Field::Title},
        {QStringLiteral("título"), Field::Title},    {QStringLiteral("titel"), Field::Title},
        {QStringLiteral("titolo"), Field::Title},    {QStringLiteral("date"), Field::Date},
        {QStringLiteral("fecha"), Field::Date},      {QStringLiteral("datum"), Field::Date},
        {QStringLiteral("data"), Field::Date},       {QStringLiteral("heure"), Field::Time},
        {QStringLiteral("time"), Field::Time},       {QStringLiteral("hora"), Field::Time},
        {QStringLiteral("uhrzeit"), Field::Time},    {QStringLiteral("ora"), Field::Time},
        {QStringLiteral("curseur"), Field::Cursor},  {QStringLiteral("cursor"), Field::Cursor},
        {QStringLiteral("cursore"), Field::Cursor},
    };
    return fields.value(word, Field::Unknown);
}
