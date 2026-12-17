#pragma once

// Le coffre vu d'une fenêtre : l'ouvrir (mot de passe, trousseau, clé de secours), le refermer
// quand le cahier ne sert plus, quand la dernière fenêtre s'en va ou après un plantage ; le
// créer, l'exporter, l'importer. Cahier non chiffré : ne fait rien.

#include "config/NotebookSettings.h"
#include "notebook/Vault.h"
#include "notebook/VaultPresence.h"
#include "notebook/VaultPrompts.h"

#include <QObject>
#include <QPointer>

#include <functional>
#include <optional>

class QTimer;
class QWidget;

class VaultController : public QObject
{
    Q_OBJECT

public:
    static constexpr int CheckInterval = 10000;   // ms

    explicit VaultController(QWidget *window);
    ~VaultController() override;

    void setPrompts(VaultPrompts prompts) { m_prompts = std::move(prompts); }
    void setSettings(const NotebookSettings &settings) { m_settings = settings; }

    // Dossier du cahier, chiffré ou non. Referme un coffre resté ouvert après un plantage.
    void attach(const QString &dir);
    // Cette fenêtre s'en va : la dernière referme le coffre.
    void leave();

    bool isVault() const { return m_vault.has_value(); }
    const Vault *vault() const { return m_vault ? &*m_vault : nullptr; }
    bool isOpen() const { return m_vault && m_vault->state() == Vault::State::Open; }

    // Ouvre le coffre, mot de passe demandé s'il est fermé ; faux : annulé ou impossible.
    bool open();
    bool lock();
    // Crée un coffre dans un dossier vide et montre sa clé de secours ; faux : annulé (error
    // vide) ou impossible.
    bool create(const QString &dir, QString *error);
    void changePassword();
    void exportTo(const QString &file);
    // Remplace dir par le coffre de l'archive, après accord. Le dossier remplacé est gardé à
    // côté. newest : note la plus récente du cahier actuel.
    bool importFrom(const QString &file, const QString &dir, const QDateTime &newest);
    // Copie un cahier en clair dans un nouveau coffre, relit tout, et renvoie son dossier.
    // L'original reste en place.
    QString encryptCopy(const QString &dir);

    // Émet idle() quand space n'a pas servi depuis notebook.lockAfterMinutes ; nul : arrête.
    void watch(QWidget *space);
    void checkIdle();
    // Secondes, veille comprise. Remplaçable pour les tests.
    void setClock(std::function<qint64()> clock) { m_clock = std::move(clock); }

Q_SIGNALS:
    void idle();
    // Notes copiées dans le coffre vault ; plain reste à supprimer par l'utilisateur.
    void encrypted(const QString &plain, const QString &vault);
    void message(const QString &text);
    void errorOccurred(const QString &title, const QString &text);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    bool askAndOpen(Vault *vault, const QString &text, int idleMinutes, QString *password);
    bool rescue(Vault *vault, QString *password);
    QString keyringId() const;
    void updateKeyring(const QString &password);
    bool isIdle() const;

    QWidget *m_window;
    VaultPrompts m_prompts;
    NotebookSettings m_settings;
    std::optional<Vault> m_vault;
    VaultPresence m_presence;
    QPointer<QWidget> m_space;
    QTimer *m_timer;
    std::function<qint64()> m_clock;
    qint64 m_lastUse = 0;
};
