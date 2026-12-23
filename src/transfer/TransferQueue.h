#pragma once

// File des transferts, un fichier à la fois : envois, réceptions, et dossiers à parcourir.
// Modèle de la liste affichée en bas de l'appli.
//
// Une réception s'écrit dans « nom.ik-part », renommé à la fin : un transfert coupé
// n'abîme pas le fichier déjà là. Les liens symboliques ne sont jamais suivis.

#include "transfer/RemoteSite.h"

#include <QAbstractTableModel>

#include <array>

class CurlCommand;

class TransferQueue : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum class Kind { Upload, Download, DownloadFolder };
    enum class State { Waiting, Running, Done, Failed, Cancelled };
    enum Column { Name, Direction, Status, ColumnCount };

    struct Job
    {
        Kind kind = Kind::Upload;
        RemoteSite site = {};
        QString local = {};
        QString remote = {};
        State state = State::Waiting;
        int percent = 0;
        QString error = {};
        int depth = 0;   // dossiers traversés depuis celui demandé
        qint64 size = 0; // annoncée par le serveur, à la réception d'un fichier
    };

    static constexpr qsizetype MaxJobs = 100000;

    explicit TransferQueue(QObject *parent = nullptr);

    // Fichier ou dossier local vers le chemin distant donné.
    void upload(const RemoteSite &site, const QString &local, const QString &remote);
    // size : celle annoncée par le serveur ; bien au-delà, la réception s'arrête.
    void download(const RemoteSite &site, const QString &remote, const QString &local, bool isFolder, qint64 size = 0);
    // Arrête le transfert en cours et abandonne les suivants.
    void cancelAll();
    // Remet en attente ce qui a échoué ou a été annulé.
    void retryFailed();
    void clearFinished();

    bool isActive() const;
    int count(State state) const;
    bool isUploadWaiting(const QString &local) const;
    const QList<Job> &jobs() const { return m_jobs; }

    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

Q_SIGNALS:
    void uploaded(const QString &local, const QString &remote);
    void uploadFailed(const QString &local, const QString &error);
    void downloaded(const QString &local);
    void changed();   // état ou nombre de transferts
    // La file est pleine : ce nombre de transferts n'y est pas entré.
    void full(qsizetype skipped);
    void idle();      // plus rien en attente

private:
    // Tous d'un coup : un dossier peut avoir des milliers de fichiers.
    void add(QList<Job> jobs);
    void startNext();
    void onFinished(int code, const QByteArray &output, const QString &error);
    // Dossier listé : le crée ici et met son contenu en file. Message d'erreur, ou vide.
    QString expandFolder(const Job &job, const QByteArray &listing);
    QString completeDownload(const Job &job);
    void setState(int row, State state, const QString &error = {});
    // Comme setState, sans prévenir.
    void changeState(int row, State state, const QString &error = {});
    void changeStates(const QList<State> &from, State to);

    QList<Job> m_jobs;
    CurlCommand *m_curl;   // enfant Qt
    int m_current = -1;
    qsizetype m_firstWaiting = 0;   // aucun transfert en attente avant cette ligne
    std::array<int, 5> m_counts{};  // transferts par état (State)
};
