#pragma once

// Envoie un message par SMTP, avec curl (CurlCommand). Le message passe par un fichier
// temporaire lisible par l'utilisateur seul, effacé aussitôt.

#include "config/MailSettings.h"

#include <QObject>
#include <QStringList>

#include <memory>

class CurlCommand;
class QTemporaryFile;

class MailSender : public QObject
{
    Q_OBJECT

public:
    explicit MailSender(QObject *parent = nullptr);
    ~MailSender() override;

    void send(const MailSettings &settings, const QStringList &recipients, const QByteArray &message);
    bool isSending() const;
    static QByteArray curlConfig(const MailSettings &settings, const QStringList &recipients, const QString &file);

Q_SIGNALS:
    void sent();
    void failed(const QString &error);

private:
    CurlCommand *m_curl;   // enfant Qt
    std::unique_ptr<QTemporaryFile> m_file;
};
