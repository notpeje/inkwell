#pragma once

// Copies de secours du texte non enregistré, pour le retrouver après un plantage, une
// coupure ou une session à distance interrompue.
//
// Chaque fenêtre a son dossier (<état>/backups/<identifiant>), créé à la première copie et
// gardé par un verrou (QLockFile). Quelques secondes après une modification, chaque onglet
// modifié y est écrit ; sa copie est effacée dès qu'il est enregistré ou fermé, et tout le
// dossier à la fermeture normale. Un dossier dont le verrou est libre vient donc d'une
// fenêtre morte : findOrphans le réserve et lit ses copies. Les fichiers du projet ne sont
// jamais touchés. Dossiers en 700, copies en 600 (elles peuvent contenir des secrets).

#include "editor/TextEncoding.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>

#include <memory>
#include <vector>

class EditorTab;
class EditorColumns;
class QLockFile;
class QTimer;

class BackupStore : public QObject
{
    Q_OBJECT

public:
    struct Backup
    {
        QString path;        // vide : onglet sans titre
        QString text;
        TextEncoding::Id encoding = TextEncoding::Id::Utf8;
        QByteArray diskHash; // fichier sur le disque au moment de la copie ; vide : absent
    };

    static constexpr int Delay = 2000;                      // ms après une modification
    static constexpr int MaxTextSize = 16 * 1024 * 1024;    // au-delà : pas de copie

    // Suit les onglets de tabs (non propriétaire), présents et à venir. onlyIn : l'état peut
    // venir d'ailleurs (cahier reçu) ; une copie d'un fichier hors de ce dossier est rendue
    // sans titre, elle ne doit pas pouvoir l'écraser.
    BackupStore(const QString &stateDir, EditorColumns *columns, QObject *parent = nullptr, const QString &onlyIn = {});
    ~BackupStore() override;

    // Copies laissées par des fenêtres mortes, réservées à cette fenêtre jusqu'à restore ou
    // discard (sinon rendues à sa fermeture). Celles identiques au fichier sont effacées.
    const QList<Backup> &findOrphans();
    // Rouvre les copies réservées dans des onglets modifiés ; renvoie leur nombre.
    int restoreOrphans();
    void discardOrphans();

    // Écrit tout de suite les copies en attente.
    void flush();
    // Fermeture normale : plus aucune copie de cette fenêtre, et plus rien n'est suivi.
    void finish();

    // Dossier de cette fenêtre ; vide tant qu'aucune copie n'a été écrite.
    QString dir() const { return m_dir; }

private:
    void track(EditorTab *editor);
    bool ensureDir();
    bool write(const QString &file, const EditorTab *editor) const;
    static bool read(const QString &file, Backup *backup);
    static QByteArray hashOf(const QString &path);
    bool isAllowed(const QString &path) const;

    QString m_root;   // <état>/backups
    QString m_onlyIn;   // vide : partout
    QString m_dir;
    EditorColumns *m_columns;
    QTimer *m_timer;
    std::unique_ptr<QLockFile> m_lock;
    QHash<EditorTab *, QString> m_files;   // copie de chaque onglet (clé jamais déréférencée)
    QSet<EditorTab *> m_dirty;             // modifiés depuis leur dernière copie
    int m_next = 0;
    bool m_finished = false;

    struct Orphan
    {
        QString dir;
        std::unique_ptr<QLockFile> lock;
    };
    std::vector<Orphan> m_orphanDirs;
    QList<Backup> m_orphans;
};
