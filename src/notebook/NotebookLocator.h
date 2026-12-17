#pragma once

// Dossier du cahier : lu dans config.json (« notebook.path »), demandé et retenu s'il manque.
//
// Les dialogues passent par des fonctions remplaçables, pour les tests.

#include <QString>

#include <functional>

class Config;
class QWidget;

class NotebookLocator
{
public:
    using FolderAsker = std::function<QString()>;                  // vide : annulé
    using Confirmer = std::function<bool(const QString &question)>;

    // window : parent des dialogues ; config : non propriétaire.
    NotebookLocator(Config *config, QWidget *window);

    void setFolderAsker(FolderAsker asker) { m_askFolder = std::move(asker); }
    // Prépare un dossier choisi pour être chiffré, avant qu'il ne soit retenu ; faux : annulé
    // (error vide) ou impossible.
    using Preparer = std::function<bool(const QString &dir, QString *error)>;
    void setPreparer(Preparer preparer) { m_prepare = std::move(preparer); }
    void setEncrypt(bool encrypt) { m_encrypt = encrypt; }
    void setConfirmer(Confirmer confirmer) { m_confirm = std::move(confirmer); }

    // Dossier réglé, « ~ » développé ; vide : non réglé. Aucune question, rien de vérifié.
    QString configured() const;
    // Dossier prêt à servir : demandé s'il n'est pas réglé, créé (après accord) s'il n'existe
    // pas. Vide si annulé (error vide) ou impossible (error rempli).
    QString ensure(QString *error);
    // Question oui / annuler, posée comme celles d'ensure.
    bool confirm(const QString &question) const { return m_confirm(question); }
    // path est-il le cahier, ou dedans ?
    bool contains(const QString &path) const;

    // Message si dir ne peut pas servir de cahier (racine, dossier personnel, chemin relatif).
    static QString folderError(const QString &dir);

private:
    Config *m_config;
    FolderAsker m_askFolder;
    Confirmer m_confirm;
    Preparer m_prepare;
    bool m_encrypt = false;   // case cochée en choisissant le dossier
};
