#pragma once

// Un serveur de fichiers (élément de la liste « servers » de config.json).

#include <QString>

struct ServerSettings
{
    enum class Protocol { Sftp, Ftp, Ftps };

    QString name;
    Protocol protocol = Protocol::Sftp;
    QString host;
    int port = 0;        // 0 : celui du protocole
    QString user;
    QString password;    // en SFTP avec une clé : sa phrase de passe
    QString keyFile;     // clé SSH, « ~ » accepté ; vide : agent ou clé habituelle
    QString path;        // dossier ouvert à la connexion ; vide : dossier d'accueil

    bool operator==(const ServerSettings &) const = default;
};
