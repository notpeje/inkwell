#pragma once

// Résultat du linter pour l'onglet courant, dans la barre d'état : « ✓ ruff », « ✕ 2 ⚠ 3 »,
// ou « ruff ✕ » s'il a échoué (détail dans l'infobulle). Masqué sans linter. Clic : problème
// suivant.

#include "ui/StatusItem.h"

class EditorTab;

class LintIndicator : public StatusItem
{
    Q_OBJECT

public:
    explicit LintIndicator(QWidget *parent = nullptr);

    // tool vide : masqué.
    void show(const QString &tool, const QString &error, const EditorTab *editor);
};
