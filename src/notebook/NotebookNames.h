#pragma once

// Noms et mots-clés du cahier qui dépendent de la langue. Un cahier commencé dans une langue
// s'ouvre dans une autre : ce qui existe déjà est reconnu, la langue ne sert qu'à créer.

#include <QCoreApplication>
#include <QString>
#include <QStringList>

class NotebookNames
{
    Q_DECLARE_TR_FUNCTIONS(NotebookNames)

public:
    // Dossier des modèles et liste de tâches, chemins absolus dans le cahier.
    static QString templatesDir(const QString &notebook);
    static QString todoFile(const QString &notebook);

    // Propriété « dossier: » d'un modèle, dans toutes les langues, en minuscules.
    static QStringList folderKeys();

    enum class Field { Title, Date, Time, Cursor, Unknown };
    // Mot d'un champ « {{titre}} », dans n'importe quelle langue.
    static Field field(const QString &word);
};
