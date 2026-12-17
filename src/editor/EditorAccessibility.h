#pragma once

// Accessibilité de l'éditeur en veille tant qu'aucun lecteur d'écran n'est actif. Celle de
// QScintilla, créée dès l'affichage, recompte les caractères depuis le début du document à
// chaque mouvement du curseur : 100 ms au milieu d'un journal de 90 Mo. Dès qu'un lecteur
// d'écran apparaît, les éditeurs déjà ouverts la retrouvent.

#include <QAccessible>

class EditorAccessibility : public QAccessible::ActivationObserver
{
public:
    // Une fois pour l'application, avant le premier éditeur affiché.
    static void install();

    void accessibilityActiveChanged(bool active) override;

private:
    EditorAccessibility() = default;
    static EditorAccessibility &instance();
    static QAccessibleInterface *create(const QString &className, QObject *object);

    bool m_active = QAccessible::isActive();   // puis tenu par les notifications
};
