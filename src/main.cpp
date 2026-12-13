// Point d'entrée d'Inkwell (exécutable « ik »).
//
//   ik                    ouvre l'éditeur
//   ik <dossier>          ouvre le dossier comme projet
//   ik <fichier> [...]    ouvre les fichiers ; le dossier parent du premier devient le projet

#include "app/CommandLine.h"
#include "app/MainWindow.h"
#include "ui/AppStyle.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("inkwell"));
    QApplication::setApplicationDisplayName(QStringLiteral("Inkwell"));
    QApplication::setApplicationVersion(QStringLiteral(IW_VERSION));
    QApplication::setDesktopFileName(QStringLiteral("inkwell"));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/inkwell.svg")));
    // Fusion, qui suit fidèlement la palette du thème (sombre par défaut), retouché par
    // AppStyle (bouton de fermeture des onglets). QApplication prend le style en charge.
    QApplication::setStyle(new AppStyle);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Inkwell — éditeur de code léger"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(QStringLiteral("chemins"),
                                 QStringLiteral("Dossier à ouvrir comme projet, ou fichiers à ouvrir."),
                                 QStringLiteral("[dossier | fichier…]"));
    // Option de test : quitter dès que la fenêtre est affichée (mesure du démarrage, CI).
    QCommandLineOption quitOption(QStringLiteral("quit-after-start"),
                                  QStringLiteral("Quitter dès la fenêtre affichée (tests)."));
    parser.addOption(quitOption);
    parser.process(app);

    const OpenRequest req = parseOpenRequest(parser.positionalArguments());

    MainWindow window;
    if (!req.projectDir.isEmpty())
        window.openProject(req.projectDir);
    for (const QString &file : req.files)
        window.openFile(file);
    window.show();

    if (parser.isSet(quitOption))
        QMetaObject::invokeMethod(&app, &QApplication::quit, Qt::QueuedConnection);

    return app.exec();
}
