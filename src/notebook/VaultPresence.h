#pragma once

// Combien de fenêtres se servent du coffre ? Chacune tient un verrou partagé sur un fichier du
// dossier d'exécution, rendu par le noyau si elle meurt. La dernière à partir referme le
// coffre ; la première à arriver sait qu'un coffre déjà ouvert vient d'un plantage.

#include <QString>

class VaultPresence
{
public:
    static constexpr int JoinTimeout = 3000;   // ms : une fenêtre referme peut-être le coffre

    VaultPresence() = default;
    ~VaultPresence() { leave(); }
    Q_DISABLE_COPY_MOVE(VaultPresence)

    // alone : seule à présent ; reste seule jusqu'à share().
    bool join(const QString &dir, bool *alone);
    void share();
    bool isJoined() const { return m_fd >= 0; }
    // Vrai s'il ne reste personne d'autre ; appeler leave() une fois le coffre refermé.
    bool isLast();
    void leave();

private:
    int m_fd = -1;
};
