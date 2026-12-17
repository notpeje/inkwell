#pragma once

// Liens [[note]] d'un texte Markdown : [[cible#titre|libellé]], ![[dessin.excalidraw]]. Ceux
// des blocs et passages de code n'en sont pas. Et ce que l'index retient d'une note : liens,
// tags (#tag, ou « tags: » de l'en-tête) et propriétés de l'en-tête.

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

#include <functional>
#include <utility>

namespace WikiLinks {

struct Link
{
    qsizetype start = 0;         // « [[ » ou « ![[ »
    qsizetype length = 0;
    bool embed = false;          // ![[…]]
    QString target;              // vide : un titre de la même note
    qsizetype targetStart = 0;
    qsizetype targetLength = 0;  // avec ses espaces
    QString heading;
    QString label;               // après « | »
};

struct Content
{
    QStringList targets;         // sans doublon
    QStringList tags;            // sans « # » ni doublon
    QList<std::pair<QString, QString>> properties;   // dans l'ordre ; liste : « a, b »
};

QList<Link> parse(const QString &text);
Content read(const QString &text);
// Cibles remplacées (ancienne → nouvelle), tout le reste inchangé.
QString retarget(const QString &text, const QHash<QString, QString> &targets);

// Markdown ordinaire pour l'aperçu. resolve : cible → chemin depuis la racine du cahier, vide
// si elle n'existe pas.
QString toMarkdown(const QString &text, const std::function<QString(const QString &target)> &resolve);

} // namespace WikiLinks
