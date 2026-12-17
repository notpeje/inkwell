#pragma once

// Utilisateur frénétique : pilote une vraie MainWindow (touches, commandes, souris).

#include <QString>

#include <memory>

class EditorTab;
class MainWindow;
class Measures;
class QWidget;

class Robot
{
public:
    // root : dossier fait par generer.py ; project : projet1, projet2…
    Robot(const QString &root, const QString &project);
    ~Robot();

    void work(double minutes, bool notebook);   // journée en accéléré
    void idle(double minutes);                  // au repos, puis frappe à rythme humain
    void extremes();                            // fichiers énormes, 200 onglets
    void leaks();                               // chaque action répétée : le tas doit se stabiliser

private:
    EditorTab *editor() const;
    void command(const char *id);
    void type(const QString &label, QWidget *target, const QString &text, int pause = 0);
    void closeTabs();
    QString randomFile() const;
    QString workFile(int index) const;
    QString note(int index) const;

    void editFiles();
    void navigate();
    void searchProject();
    void changeFilesOutside();
    void useGit();
    void previewMarkdown();
    void useTerminal();
    void useNotebook(int cycle);
    void draw(const QString &path);
    void longLines();
    void repeat(const QString &label, int times, const std::function<void()> &action);

    QString m_root;
    QString m_project;
    QString m_name;
    Measures &m_measures;
    std::unique_ptr<MainWindow> m_window;
};
