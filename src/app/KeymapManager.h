#pragma once

// Raccourcis clavier : défauts d'Inkwell, puis surcharges de la section « keymap »
// de config.json, posés sur les QAction de CommandRegistry.
//
// Notation à la manière d'Atom : « ctrl-shift-k », « alt-up », « f5 », « ctrl-\ »,
// « ctrl-- » (touche moins), et des enchaînements séparés par un espace (« ctrl-k ctrl-u »).
//
// Surcharges : "identifiant": "ctrl-x", ou une liste ["ctrl-y", "ctrl-shift-z"] ;
// "" ou [] retire tout raccourci. Une touche prise par une surcharge est retirée des
// défauts des autres commandes ; deux surcharges sur la même touche : la première
// (ordre alphabétique des identifiants) la garde, avertissement pour l'autre.

#include <QJsonObject>
#include <QKeySequence>
#include <QList>
#include <QObject>
#include <QStringList>

#include <utility>

class CommandRegistry;

class KeymapManager : public QObject
{
    Q_OBJECT

public:
    using Binding = std::pair<QString, QStringList>;   // identifiant, touches (notation Atom)

    explicit KeymapManager(CommandRegistry *registry, QObject *parent = nullptr);

    // Raccourcis par défaut, dans l'ordre de la documentation. Peut citer des commandes
    // pas encore enregistrées (étapes à venir) : elles sont alors ignorées.
    static const QList<Binding> &defaultBindings();
    // « ctrl-shift-k » → QKeySequence ; séquence vide si la notation est invalide.
    static QKeySequence parse(const QString &keys);

    // Défauts + surcharges posés sur les actions du registre. Renvoie les avertissements
    // (commande inconnue, touche illisible, conflit) ; les surcharges fautives sont ignorées.
    QStringList apply(const QJsonObject &overrides = {});

    // Raccourcis actuellement posés sur une commande.
    QList<QKeySequence> shortcuts(const QString &id) const;
    // Celles qui marchent aussi depuis un terminal : pages de droite et applis.
    QList<QKeySequence> terminalShortcuts() const;

    // Toutes les touches posées sur les commandes (après apply).
    QList<QKeySequence> allShortcuts() const;

    // Lignes de commentaire pour config.json : notation, commandes et raccourcis par défaut.
    QByteArray configHelp() const;

Q_SIGNALS:
    // Émis à la fin de chaque apply : les éditeurs libèrent ces touches.
    void shortcutsApplied();

private:
    CommandRegistry *m_registry;   // non propriétaire (la fenêtre possède les deux)
};
