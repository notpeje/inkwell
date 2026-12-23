#pragma once

// Appli « Transferts » : fichiers d'ici à gauche, ceux du serveur à droite, file des
// transferts dessous. Serveurs dans config.json (« servers »).
//
// Un fichier distant ouvert dans l'éditeur est reçu dans un dossier temporaire ; chaque
// enregistrement le renvoie au serveur.

#include "app/AppSpace.h"
#include "transfer/RemoteSite.h"

#include <QHash>

#include <functional>
#include <memory>

class CurlCommand;
class FileIconProvider;
class FilePane;
class QComboBox;
class QFileSystemModel;
class QLabel;
class QPushButton;
class QTemporaryDir;
class QTreeView;
class RemoteModel;
class TransferQueue;

class TransferSpace : public AppSpace
{
    Q_OBJECT

public:
    explicit TransferSpace(QMenu *menu, QWidget *parent = nullptr);
    ~TransferSpace() override;

    QString title() const override;
    void applySettings(const Config &config, const Theme &theme) override;
    bool prepareClose() override;
    void focusMain() override;
    void onFileSaved(const QString &path) override;

    // Serveur choisi dans la liste ; déconnecte s'il l'est déjà.
    void toggleConnection();
    bool isConnected() const { return m_connected; }
    void openRemoteDir(const QString &dir);
    void setLocalDir(const QString &dir);
    void uploadSelection();
    void downloadSelection();
    void editRemote(int row);

    // Questions posées à l'utilisateur ; remplacées dans les tests.
    using Confirm = std::function<bool(const QString &question)>;
    using IsOpen = std::function<bool(const QString &path)>;
    using AskName = std::function<QString(const QString &title, const QString &initial)>;
    void setConfirm(Confirm confirm) { m_confirm = std::move(confirm); }
    // Dit si un fichier est ouvert dans un onglet du code.
    void setOpenCheck(IsOpen isOpen) { m_isOpen = std::move(isOpen); }
    void setAskName(AskName ask) { m_askName = std::move(ask); }

    FilePane *localPane() const { return m_local; }
    FilePane *remotePane() const { return m_remote; }
    RemoteModel *remoteModel() const { return m_remoteModel; }
    TransferQueue *queue() const { return m_queue; }
    QComboBox *serverBox() const { return m_servers; }

    void renameSelected(bool remote);
    void removeSelected(bool remote);
    void makeFolder(bool remote);

private:
    // Une opération à la fois sur le serveur, hors transferts ; done : sortie de curl.
    void run(const QByteArray &config, std::function<void(const QByteArray &)> done);
    void disconnectServer();
    void refreshRemote();
    void updateButtons();
    void showMenu(bool remote, const QPoint &pos);
    QStringList unsentFiles() const;
    QString localFile(const QModelIndex &index) const;
    bool confirmReplace(const QStringList &names);

    QComboBox *m_servers;   // enfants Qt
    QPushButton *m_connect;
    QLabel *m_status;
    FilePane *m_local;
    FilePane *m_remote;
    // Le fil de collecte du modèle se sert des icônes : déclarées avant, détruites après.
    std::unique_ptr<FileIconProvider> m_icons;
    std::unique_ptr<QFileSystemModel> m_localModel;
    RemoteModel *m_remoteModel;
    TransferQueue *m_queue;
    QTreeView *m_queueView;
    QPushButton *m_upload;
    QPushButton *m_download;
    QPushButton *m_cancel;
    QPushButton *m_retry;
    QPushButton *m_clear;
    CurlCommand *m_curl;
    std::function<void(const QByteArray &)> m_done;
    QList<ServerSettings> m_settings;
    RemoteSite m_site;
    bool m_connected = false;

    // Fichiers distants ouverts dans l'éditeur, par chemin local.
    struct Edited
    {
        RemoteSite site;
        QString remote;
        bool opened = false;
        bool unsent = false;   // enregistré, pas encore arrivé au serveur
    };
    QHash<QString, Edited> m_edited;
    std::unique_ptr<QTemporaryDir> m_editDir;
    int m_editCount = 0;
    Confirm m_confirm;
    IsOpen m_isOpen;
    AskName m_askName;
};
