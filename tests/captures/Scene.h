#pragma once

// Une capture de la page de présentation : ouvre le projet ou le cahier de démonstration dans
// une vraie fenêtre, la met dans l'état à montrer, et rend l'image.

#include <QImage>
#include <QJsonObject>
#include <QString>
#include <QStringList>

class MainWindow;
class QTreeView;

class Scene
{
public:
    // `home` : dossier personnel de démonstration, avec meteo/ et cahier/.
    Scene(QString name, QString home);

    static QStringList names();
    // Image réduite ; nulle si la scène n'a pas pu être jouée (cause sur la sortie d'erreur).
    QImage play();

private:
    bool writeConfig() const;
    bool openProject(MainWindow &window);
    bool openAgents(MainWindow &window);
    bool openAgentPage(MainWindow &window);
    bool openNotebook(MainWindow &window);
    bool run(MainWindow &window, const char *command);
    void expand(QTreeView *tree, const QStringList &folders);
    QImage grab(MainWindow &window) const;

    QString m_name;
    // Nom d'un fichier ou mot de la démonstration, dans la langue de la capture.
    QString word(const char *french) const;

    QString m_home;
    QJsonObject m_words;
};
