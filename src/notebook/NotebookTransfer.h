#pragma once

// Export et import du cahier en un seul fichier chiffré (NotebookArchive) : questions,
// comparaison des dates, échange des dossiers. Le chiffrement du cahier sur le disque
// n'est pas l'affaire d'Inkwell (disque chiffré par LUKS).

#include "notebook/ArchivePrompts.h"

#include <QDateTime>
#include <QObject>
#include <QString>

class QWidget;

class NotebookTransfer : public QObject
{
    Q_OBJECT

public:
    // window : parent des dialogues et des jauges.
    explicit NotebookTransfer(QWidget *window, QObject *parent = nullptr);

    void setPrompts(ArchivePrompts prompts) { m_prompts = std::move(prompts); }

    // Notes de dir dans file, après phrase de passe ; vrai si le fichier est écrit.
    bool exportTo(const QString &dir, const QString &file);
    // file à la place de dir (l'actuel gardé à côté) ; newest : dernière note du cahier actuel,
    // invalide s'il n'y en a pas. Vrai si dir est maintenant le cahier importé.
    bool importFrom(const QString &file, const QString &dir, const QDateTime &newest);

Q_SIGNALS:
    void message(const QString &text);
    void errorOccurred(const QString &title, const QString &text);

private:
    QWidget *m_window;
    ArchivePrompts m_prompts;
};
