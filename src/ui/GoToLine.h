#pragma once

// ctrl-g (go-to-line de Pulsar) : « 42 » ou « 42:7 » (ligne, colonne) dans l'onglet courant.

#include "ui/FuzzyPopup.h"

#include <QPointer>

#include <optional>
#include <utility>

class EditorTab;

class GoToLine : public FuzzyPopup
{
    Q_OBJECT

public:
    explicit GoToLine(QWidget *window);

    // Ouvre la popup pour cet éditeur ; déjà ouverte : la ferme.
    void toggle(EditorTab *editor);
    // Ligne et colonne depuis 1 (colonne 1 par défaut) ; nullopt si ce n'en est pas.
    static std::optional<std::pair<int, int>> parse(const QString &text);

protected:
    QList<Row> filter(const QString &query) const override;
    void accept(int item) override;

private:
    QPointer<EditorTab> m_editor;
};
