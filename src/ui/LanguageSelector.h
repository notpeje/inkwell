#pragma once

// ctrl-shift-l : choisir le langage de l'onglet courant, comme grammar-selector de Pulsar.
// « Détection automatique » en tête (retour au nom, à l'extension, à la ligne #!), puis
// « Texte brut » et les langages de LexerFactory par nom. Le langage actuel est marqué à
// droite. Le choix est forcé sur l'onglet (EditorTab::forceLanguage) jusqu'à sa fermeture.

#include "ui/FuzzyPopup.h"

#include <QPointer>
#include <QStringList>

class EditorTab;

class LanguageSelector : public FuzzyPopup
{
    Q_OBJECT

public:
    static constexpr const char *AutoDetect = "auto";   // identifiant de la première ligne

    explicit LanguageSelector(QWidget *window);

    // Ouvre la popup pour cet éditeur ; déjà ouverte : la ferme. Sans éditeur : rien.
    void toggle(EditorTab *editor);
    EditorTab *editor() const { return m_editor; }
    // Identifiant de chaque élément, dans l'ordre (AutoDetect, "" pour texte brut, langages).
    QStringList ids() const { return m_ids; }

protected:
    void accept(int item) override;

private:
    void reload();

    QPointer<EditorTab> m_editor;
    QStringList m_ids;
};
