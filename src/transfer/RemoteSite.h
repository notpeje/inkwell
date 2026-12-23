#pragma once

// Traduit une opération sur un serveur (lister, envoyer, renommer…) en configuration curl.
// Pur : ne lance rien. Tous les chemins distants sont absolus.

#include "config/ServerSettings.h"

#include <QByteArray>
#include <QString>

class RemoteSite
{
public:
    RemoteSite() = default;
    explicit RemoteSite(const ServerSettings &settings);

    const ServerSettings &settings() const { return m_settings; }
    // Raison de ne pas se connecter (réglages, known_hosts) ; vide : tout va bien.
    QString problem() const;
    // Commande ssh à taper une fois pour enregistrer l'identité du serveur.
    QString sshCommand() const;

    // Dossier d'accueil, rendu sur la sortie.
    QByteArray home() const;
    QByteArray list(const QString &dir) const;
    // size : taille annoncée, au-delà de laquelle la réception finit par s'arrêter.
    static constexpr qint64 UnknownSize = -1;   // sans limite
    QByteArray download(const QString &remote, const QString &local, qint64 size) const;
    // Crée les dossiers distants manquants.
    QByteArray upload(const QString &local, const QString &remote) const;
    QByteArray rename(const QString &from, const QString &to) const;
    QByteArray remove(const QString &path, bool isFolder) const;   // dossier : vide seulement
    QByteArray makeFolder(const QString &path) const;

private:
    bool isSftp() const { return m_settings.protocol == ServerSettings::Protocol::Sftp; }
    QString keyFile() const;
    QByteArray connection() const;
    QString url(const QString &path, bool isFolder) const;
    // Commandes envoyées au serveur, sans transfert.
    QByteArray quote(const QStringList &commands) const;
    static QString quoted(const QString &path);   // argument d'une commande SFTP de curl

    ServerSettings m_settings;
};
