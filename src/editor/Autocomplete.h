#pragma once

// Complétion pendant la frappe, comme autocomplete-plus de Pulsar : dès que le mot sous
// le curseur atteint la longueur minimale (réglage autocompleteMinLength), une liste
// propose les snippets du langage (icône, en tête) puis les mots des onglets ouverts,
// triés par score flou (FuzzyMatcher, première lettre imposée). Tab ou Entrée valide,
// échap ferme. ctrl-space ouvre la liste à la demande, alt-shift-s liste tous les snippets.
//
// Liste native de Scintilla (liste « utilisateur ») : rien à créer, rien à dessiner.
// Mots d'un document : relus seulement s'il a changé depuis, au plus MaxWords.

#include "editor/SnippetLibrary.h"

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

#include <functional>
#include <optional>

class EditorTab;

class Autocomplete
{
public:
    static constexpr int ListId = 1;          // identifiant de la liste Scintilla
    static constexpr int MaxItems = 50;
    static constexpr int MinWordLength = 3;   // mots plus courts jamais proposés
    static constexpr int MaxWords = 5000;     // par document
    static constexpr int MaxScannedChars = 2 * 1024 * 1024;
    static constexpr int MaxPrefixBytes = 1024;   // mot plus long avant le curseur : pas de liste

    struct Candidate
    {
        QString text;     // mot, ou préfixe du snippet
        QString label;    // ligne de la liste
        bool isSnippet = false;
        QString body;     // snippet
    };

    // Éditeurs dont les mots sont proposés (les onglets ouverts, lui compris).
    using Peers = std::function<QList<EditorTab *>()>;

    // Source propre à un contexte (liens du cahier) : prend la main sur les mots et les snippets
    // quand elle répond. before, after : la ligne de part et d'autre du curseur.
    struct External
    {
        QList<Candidate> candidates;   // vide : pas de liste
        QString replaced;              // fin de before remplacée par le choix
    };
    using Source = std::function<std::optional<External>(const QString &before, const QString &after)>;

    explicit Autocomplete(EditorTab *editor);

    void setSource(Source source) { m_source = std::move(source); }

    void setPeers(Peers peers) { m_peers = std::move(peers); }

    // Après une frappe de texte : ouvre, filtre ou ferme la liste.
    void textTyped(const QString &text);
    // Après retour arrière / suppr quand la liste était ouverte : la refiltre.
    void textErased();
    // ctrl-space : la liste, quelle que soit la longueur du mot.
    void activate();
    // alt-shift-s : tous les snippets du langage, insérés au curseur.
    void showSnippets();
    // Choix dans la liste (signal userListActivated de l'éditeur).
    void choose(int id, const QString &label);

    // Mot (lettres, chiffres, « _ ») qui finit au curseur.
    QString prefixAtCaret() const;
    QList<Candidate> candidates(const QString &prefix) const;
    // Mots du document, relus s'il a changé (markDirty).
    const QStringList &words() const;
    void markDirty() { m_dirty = true; }
    static QStringList extractWords(const QString &text, int maxCount = MaxWords);

private:
    // Montre la liste pour ce préfixe ; force : même sous la longueur minimale.
    void show(const QString &prefix, bool force);
    // Vrai si m_source a répondu (liste montrée ou fermée).
    bool showExternal();
    void showList(const QList<Candidate> &list, long replaceFrom);
    bool caretOnScreen() const;
    bool hasSingleSelection() const;
    // Préfixe exact d'un snippet du langage (« if », « bp ») : liste ouverte même sous la
    // longueur minimale.
    bool isSnippetPrefix(const QString &prefix) const;

    EditorTab *m_editor;   // non propriétaire : l'éditeur possède cet objet
    Peers m_peers;
    Source m_source;
    mutable QStringList m_words;
    mutable bool m_dirty = true;
    QHash<QString, Candidate> m_shown;   // ligne de la liste → candidat
    long m_replaceFrom = -1;             // début du texte remplacé par le choix
    bool m_imageRegistered = false;
};
