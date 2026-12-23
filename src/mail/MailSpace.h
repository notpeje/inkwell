#pragma once

// Appli « Mail » : dossiers, messages, message ouvert ou rédaction. Une boîte, réglée dans
// config.json (« mail »). La connexion s'ouvre au premier affichage de l'appli ; la boîte
// de réception est ensuite relue toutes les cinq minutes.

#include "app/AppSpace.h"
#include "config/MailSettings.h"
#include "mail/ImapClient.h"

#include <functional>

class MailComposer;
class MailListModel;
class MailReader;
class MailSender;
struct MailDraft;
class QLabel;
class QLineEdit;
class QListView;
class QListWidget;
class QPushButton;
class QStackedWidget;
class QTimer;

class MailSpace : public AppSpace
{
    Q_OBJECT

public:
    explicit MailSpace(QMenu *menu, QWidget *parent = nullptr);

    QString title() const override;
    void applySettings(const Config &config, const Theme &theme) override;
    bool prepareClose() override;
    void focusMain() override;

    void write();
    void reply(bool all);
    void sendDraft();
    void deleteCurrent();
    void markCurrentUnread();
    void refresh();
    bool isWriting() const;

    using Confirm = std::function<bool(const QString &question)>;
    void setConfirm(Confirm confirm) { m_confirm = std::move(confirm); }

    ImapClient *client() const { return m_client; }
    MailListModel *messages() const { return m_model; }
    QListView *messageView() const { return m_list; }
    QListWidget *folderView() const { return m_folders; }
    MailReader *reader() const { return m_reader; }
    MailComposer *composer() const { return m_composer; }

protected:
    void showEvent(QShowEvent *event) override;

private:
    void connectClient();
    void openFolder(int row);
    void openMessage(const QModelIndex &index);
    void showFolders(const QList<MailFolder> &folders);
    void showMessages(const QByteArray &folder, const QList<MailSummary> &messages, int total);
    void startWriting(const MailDraft &draft);
    bool discardDraft();   // faux : l'utilisateur garde son brouillon
    void onSent();
    void updateStatus(const QString &text = {});
    void updateBadge();
    const MailFolder *folderWithRole(MailFolder::Role role) const;
    MailFolder::Role currentRole() const;

    QPushButton *m_write;   // enfants Qt
    QPushButton *m_refresh;
    QLabel *m_status;
    QListWidget *m_folders;
    QLineEdit *m_filter;
    QListView *m_list;
    QPushButton *m_older;
    MailListModel *m_model;
    QStackedWidget *m_right;
    MailReader *m_reader;
    MailComposer *m_composer;
    ImapClient *m_client;
    MailSender *m_sender;
    QTimer *m_poll;

    MailSettings m_settings;
    QList<MailFolder> m_folderList;
    QByteArray m_folder;        // dossier affiché
    int m_limit = 0;
    quint32 m_wanted = 0;       // message choisi, en attente de son contenu
    quint32 m_opened = 0;       // message affiché
    quint32 m_replyUid = 0;     // auquel le brouillon répond, dans m_replyFolder
    QByteArray m_replyFolder;
    QByteArray m_outgoing;      // message en cours d'envoi
    Confirm m_confirm;
};
