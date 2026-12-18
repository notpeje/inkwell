#pragma once

// « IA : réécrire la note » (cahier) : la note entière est envoyée à l'IA, qui la renvoie
// corrigée (orthographe, grammaire, clarté) et remise en forme : d'après son modèle si elle
// en vient (propriété « type: »), sinon librement, dans des règles fixées par la consigne.
//
// « IA : rédiger la fiche » (mode Draft) : la note contient du texte en vrac collé (mail,
// signature, notes de réunion) ; l'IA en fait une fiche suivant son modèle : propriétés de
// l'en-tête remplies d'après le texte, corps rédigé dans les sections du modèle.
//
// Rien n'est remplacé à l'arrivée : la réponse passe d'abord un garde-fou (check), puis est
// proposée (proposed) ; elle ne remplace la note que sur accept(), en une action annulable,
// et seulement si la note n'a pas changé depuis l'envoi.

#include "config/AiSettings.h"

#include <QDate>
#include <QJsonArray>
#include <QObject>
#include <QPointer>

class AiClient;
class EditorTab;

class AiNoteWriter : public QObject
{
    Q_OBJECT

public:
    enum class Mode { Rewrite, Draft };

    // Au-delà, la note n'est pas envoyée (temps de réponse, taille de contexte du modèle).
    static constexpr qsizetype MaxSize = 64 * 1024;

    // client : non propriétaire, partagé avec les autres commandes IA.
    explicit AiNoteWriter(AiClient *client, QObject *parent = nullptr);

    // Conversation envoyée : consigne (système), puis nom du fichier, modèle éventuel (texte
    // brut, sans « dossier: ») et note. templateText vide : réécriture sans modèle. Draft :
    // today sert aux dates relatives du texte (« vendredi prochain »).
    static QJsonArray buildMessages(const QString &note, const QString &templateText, const QString &fileName,
                                    Mode mode = Mode::Rewrite, const QDate &today = {});
    // Note de la réponse : un bloc ``` qui entourerait toute la réponse est retiré (pas ceux
    // de la note) ; fins de ligne ramenées à \n.
    static QString extractText(const QString &reply);
    // Garde-fou : pourquoi la proposition est refusée (réponse vide, valeur de l'en-tête,
    // lien, tag, adresse ou case à cocher perdus, texte réduit de plus de moitié) ; vide si
    // elle est acceptable. Textes en \n. Draft : un texte peut fondre (signature, historique
    // du mail), mais aucune adresse mail ni aucun numéro de téléphone ne doit se perdre.
    static QString check(const QString &original, const QString &proposal, Mode mode = Mode::Rewrite);

    // Envoie la note de l'éditeur. false (et message()) si une requête ou une proposition est
    // en cours, si la note est vide ou trop grande.
    bool start(EditorTab *editor, const AiSettings &settings, const QString &templateText,
               Mode mode = Mode::Rewrite);
    Mode mode() const { return m_mode; }
    bool isBusy() const { return m_pending; }
    bool hasProposal() const { return m_hasProposal; }
    // Note de la proposition en cours, et la note telle qu'envoyée (en \n).
    QString original() const { return m_original; }
    QString proposal() const { return m_proposal; }
    EditorTab *editor() const { return m_editor; }
    // La note n'a pas changé depuis l'envoi (onglet encore ouvert).
    bool isCurrent() const;

    // Remplace la note par la proposition, en une action annulable ; false (et message()) si
    // l'onglet est fermé ou si la note a changé. La proposition est oubliée dans tous les cas.
    bool accept();
    // Oublie la proposition, ou abandonne la requête en cours.
    void reject();

Q_SIGNALS:
    void started();
    // Proposition qui a passé le garde-fou (textes en \n).
    void proposed(const QString &original, const QString &proposal);
    // Erreur de l'IA ou refus du garde-fou.
    void failed(const QString &error);
    // Texte pour la barre d'état.
    void message(const QString &text);

private:
    void onReply(const QString &content);
    void onFailed(const QString &error);
    void reset();
    // « réécriture » ou « rédaction ».
    QString actionName() const;

    AiClient *m_client;
    QPointer<EditorTab> m_editor;
    bool m_pending = false;
    bool m_hasProposal = false;
    Mode m_mode = Mode::Rewrite;
    QString m_sent;       // texte exact de l'éditeur à l'envoi
    QString m_original;   // le même, en \n
    QString m_proposal;
};
