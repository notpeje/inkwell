#pragma once

// Fenêtre principale : arborescence du projet à gauche, onglets d'édition à droite.

#include <QMainWindow>

class Config;
class EditorTab;
class EditorTabs;
class FileTree;
class QSplitter;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    // config : chemin de config.json (vide : Config::defaultPath()).
    explicit MainWindow(const QString &configPath = {}, QWidget *parent = nullptr);

    // Ouvre un dossier comme projet (racine de l'arborescence).
    void openProject(const QString &dir);
    // Ouvre un fichier dans un onglet ; un fichier absent donne un onglet vide.
    void openFile(const QString &path);

    QString projectDir() const { return m_projectDir; }
    EditorTabs *editorTabs() const { return m_tabs; }
    Config *config() const { return m_config; }

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void createActions();
    void toggleFileTree();
    void chooseProject();
    void chooseFile();
    void showError(const QString &title, const QString &message);
    void updateTitle();
    // Crée config.json s'il manque, puis le relit (démarrage, enregistrement du fichier).
    void reloadConfig();
    // Thème et réglages de config.json appliqués à l'application et aux éditeurs.
    void applyConfig();
    void onFileSaved(const QString &path);

    Config *m_config;   // enfant Qt de la fenêtre
    QSplitter *m_splitter;
    FileTree *m_fileTree;
    EditorTabs *m_tabs;
    QString m_projectDir;
};
