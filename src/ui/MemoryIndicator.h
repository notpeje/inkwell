#pragma once

// Empreinte mémoire d'Inkwell en direct (« 38 Mo »), discrète, dans la barre d'état.
// Mémoire résidente lue dans /proc/self/statm toutes les 2 s, seulement quand le widget
// est visible. Style discret commun aux éléments de la barre d'état (StatusItem).

#include "ui/StatusItem.h"

#include <QTimer>

class MemoryIndicator : public StatusItem
{
    Q_OBJECT

public:
    explicit MemoryIndicator(QWidget *parent = nullptr);

    // Mémoire résidente du processus en octets ; -1 si illisible (hors Linux).
    static qint64 residentBytes();
    // « 38 Mo », « 1,2 Go ».
    static QString format(qint64 bytes);

    void refresh();

protected:
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    QTimer m_timer;   // membre : détruit avec le widget
};
