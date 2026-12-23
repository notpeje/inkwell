#pragma once

// Une commande curl sans bloquer (QProcess) : transferts de fichiers et envoi de mails.
//
// Tout passe par l'entrée standard (« curl -K - ») : ni mot de passe ni adresse dans la
// liste des processus. ~/.curlrc est ignoré, les jokers d'URL aussi.

#include <QByteArray>
#include <QObject>
#include <QString>

class QProcess;

class CurlCommand : public QObject
{
    Q_OBJECT

public:
    explicit CurlCommand(QObject *parent = nullptr);
    ~CurlCommand() override;

    // Ligne de configuration « nom = "valeur" », échappée. Un caractère de contrôle ne peut
    // pas finir la ligne ni la commande : les noms qui en ont sont refusés avant (RemoteListing).
    static QByteArray option(const char *name, const QString &value);
    static QByteArray flag(const char *name);
    // Message en français pour un code de sortie ; détail : ce qu'a écrit curl.
    static QString describe(int code, const QString &detail);

    // Lance la commande ; sans effet si une autre court.
    void start(const QByteArray &config);
    // Arrête sans émettre finished.
    void abort();
    bool isRunning() const;

    static void setProgram(const QString &program);   // tests

Q_SIGNALS:
    void progress(int percent);
    // code : celui de curl, 0 si tout va bien, -1 si curl n'a pas pu être lancé.
    void finished(int code, const QByteArray &output, const QString &error);

private:
    void readProgress();
    void finish(int code);

    QProcess *m_process;   // enfant Qt
    QByteArray m_errors;
    QByteArray m_output;
    int m_percent = -1;
};
