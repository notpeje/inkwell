#pragma once

// Liste d'un dossier distant, telle que la donnent curl (SFTP) et les serveurs FTP : lignes
// « ls -l », ou celles de Windows (IIS). Pur, sans réseau.
//
// Les noms viennent du serveur : ils servent ensuite à créer des fichiers ici et à écrire des
// commandes FTP. isSafeName écarte ceux qui sortiraient du dossier ou couperaient la commande.

#include <QByteArray>
#include <QList>
#include <QString>

struct RemoteEntry
{
    enum class Type { File, Folder, Link };

    QString name;
    Type type = Type::File;
    qint64 size = 0;
    QString date;        // telle que donnée par le serveur
    bool usable = true;  // faux : nom illisible ou dangereux, montré mais jamais utilisé
};

namespace RemoteListing {

QList<RemoteEntry> parse(const QByteArray &output);
bool isSafeName(const QString &name);
// Chemin absolu du parent ; « / » reste « / ».
QString parentPath(const QString &path);
QString join(const QString &dir, const QString &name);
// « 1,4 Mo »
QString sizeText(qint64 size);

} // namespace RemoteListing
