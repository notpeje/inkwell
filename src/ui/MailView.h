#pragma once

// Page des mails, à droite des éditeurs (même place que les résultats de recherche, le
// graphe Git et la réponse de l'IA, une seule à la fois) : en-tête (compte, dossier, relire,
// fermer), puis, coupés en deux, les messages récents du dossier et le message choisi (clic
// ou flèches), en texte brut et en lecture seule. Échap : ferme la page.
//
// Connectée seulement tant qu'elle est visible : cachée, elle ferme la connexion et oublie
// les messages. Rien n'est modifié sur le serveur ni écrit sur le disque (voir ImapClient).

#include "config/MailSettings.h"
#include "editor/Theme.h"
#include "mail/MailTypes.h"

#include <QWidget>

class DetailHeader;
class ImapClient;
class MailListModel;
class PanelHeader;
class QComboBox;
class QPlainTextEdit;
class QTimer;
class QToolButton;
class QTreeView;

class MailView : public QWidget
{
    Q_OBJECT

public:
    explicit MailView(QWidget *parent = nullptr);

    void setTheme(const Theme &theme);
    // Compte de config.json ; changé pendant que la page est visible : reconnexion.
    void setSettings(const MailSettings &settings);
    // Se connecte et relit les dossiers ; le dossier d'avant est repris, sinon INBOX.
    void open();

    ImapClient *client() const { return m_client; }
    MailListModel *model() const { return m_model; }
    QTreeView *tree() const { return m_tree; }
    QComboBox *folders() const { return m_folders; }
    QPlainTextEdit *text() const { return m_text; }
    QString summary() const;
    // Expéditeur, destinataire, date et pièces jointes du message montré.
    QString details() const;
    void focusList();

Q_SIGNALS:
    void closeRequested();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    void refresh();
    void onFolders(const QList<MailFolder> &folders);
    void onMessages(const QByteArray &rawFolder, const QList<MailHeader> &messages, int total);
    void onMessage(quint32 uid, const QByteArray &raw, bool truncated);
    void onFailed(const QString &error);
    void selectFolder(int index);
    // Message de la ligne courante (regroupé : les flèches tenues ne demandent pas chacun).
    void showCurrent();
    void clear();

    ImapClient *m_client;   // enfants Qt de la page
    MailListModel *m_model;
    PanelHeader *m_header;
    QComboBox *m_folders;
    QTreeView *m_tree;
    DetailHeader *m_detail;
    QPlainTextEdit *m_text;
    QTimer *m_showTimer;
    MailSettings m_settings;
    QByteArray m_folder;        // dossier repris à la prochaine ouverture
    quint32 m_shownUid = 0;     // message montré ou demandé ; 0 : aucun
};
