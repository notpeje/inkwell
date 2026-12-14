#pragma once

// « IA : commenter » : la sélection de l'éditeur est envoyée à l'IA, qui la renvoie avec
// des commentaires ajoutés ; le code commenté remplace alors la sélection, en une seule
// action annulable (ctrl-z), et reste sélectionné.
//
// Pendant l'attente, l'utilisateur peut continuer à écrire : si le texte de la plage
// envoyée a changé entre-temps, ou si l'onglet a été fermé, la réponse est écartée.

#include "config/AiSettings.h"
#include "editor/LineOps.h"

#include <QJsonArray>
#include <QObject>
#include <QPointer>

class AiClient;
class EditorTab;

class AiCommenter : public QObject
{
    Q_OBJECT

public:
    // client : non propriétaire, partagé avec l'indicateur de la barre d'état.
    explicit AiCommenter(AiClient *client, QObject *parent = nullptr);

    // Conversation envoyée : consigne (système) puis langage, syntaxe de commentaire et
    // code (utilisateur). language : identifiant de LexerFactory, vide pour du texte brut ;
    // syntax : celle d'editor:toggle-line-comments (vide : à déduire par l'IA).
    static QJsonArray buildMessages(const QString &language, const LineOps::CommentSyntax &syntax,
                                    const QString &code);
    // Code de la réponse : contenu du premier bloc ``` … ``` s'il y en a un, sinon la
    // réponse entière ; fins de ligne ramenées à \n.
    static QString extractCode(const QString &reply);
    // Réponse ajustée à la sélection d'origine : fins de ligne du document (eol), et
    // retour à la ligne final présent seulement si l'original en avait un.
    static QString fitToSelection(const QString &code, const QString &original, const QString &eol);

    // Lance la requête sur la sélection principale. false (et message()) si rien n'est
    // sélectionné, s'il y a plusieurs sélections ou si une requête est en cours.
    bool start(EditorTab *editor, const AiSettings &settings);
    bool isBusy() const { return m_pending; }

Q_SIGNALS:
    // Texte pour la barre d'état (en cours, terminé, erreur).
    void message(const QString &text);
    // Requête terminée (code remplacé, réponse écartée ou erreur).
    void finished();

private:
    void onReply(const QString &content);
    void onFailed(const QString &error);
    void reset();

    AiClient *m_client;
    QPointer<EditorTab> m_editor;
    bool m_pending = false;
    int m_start = 0;      // plage envoyée, en positions Scintilla (octets)
    int m_end = 0;
    QString m_original;
};
