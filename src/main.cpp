// Point d'entrée d'Inkwell (exécutable « ik »).
//
//   ik                    ouvre le répertoire courant comme projet (sauf ~ et /)
//   ik <dossier>          ouvre le dossier comme projet
//   ik <fichier>:42       ouvre le fichier à la ligne 42
//   ik <fichier> [...]    ouvre les fichiers ; le dossier parent du premier devient le projet
//   ik --doctor           vérifie l'installation, sans fenêtre

#include "app/CommandLine.h"
#include "app/HealthCheck.h"
#include "app/MainWindow.h"
#include "app/SessionStore.h"
#include "config/Config.h"
#include "config/Language.h"
#include "ui/AppStyle.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QIcon>
#include <QTextStream>

#include <cstring>

namespace {

// Avant tout texte montré : la fenêtre garde la langue de son ouverture.
void installLanguage(QCoreApplication &app)
{
    Config config(Config::defaultPath());
    config.load();
    Language::install(&app, config.language());
}

// Code de sortie : 0 si tout va bien, 1 s'il y a quelque chose à régler.
int runDoctor(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("inkwell"));
    installLanguage(app);
    const auto items = HealthCheck::run(Config::defaultPath(), SessionStore::defaultStateDir());
    QTextStream(stdout) << HealthCheck::report(items);
    return HealthCheck::allOk(items) ? 0 : 1;
}

} // namespace

int main(int argc, char *argv[])
{
    // Avant QApplication, qui s'arrête s'il n'y a pas d'écran.
    if (argc == 2 && std::strcmp(argv[1], "--doctor") == 0)
        return runDoctor(argc, argv);

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("inkwell"));
    QApplication::setApplicationDisplayName(QStringLiteral("Inkwell"));
    QApplication::setApplicationVersion(QStringLiteral(IK_VERSION));
    QApplication::setDesktopFileName(QStringLiteral("inkwell"));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/inkwell.svg")));
    // Fusion, qui suit fidèlement la palette du thème (sombre par défaut), retouché par
    // AppStyle (bouton de fermeture des onglets). QApplication prend le style en charge.
    QApplication::setStyle(new AppStyle);

    installLanguage(app);

    QCommandLineParser parser;
    parser.setApplicationDescription(QCoreApplication::translate("main", "Inkwell — éditeur de code léger"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(QCoreApplication::translate("main", "chemins"),
                                 QCoreApplication::translate("main", "Dossier à ouvrir comme projet, ou fichiers à ouvrir."),
                                 QCoreApplication::translate("main", "[dossier | fichier[:ligne[:colonne]]…]"));
    // Option de test : quitter dès que la fenêtre est affichée (mesure du démarrage, CI).
    QCommandLineOption quitOption(QStringLiteral("quit-after-start"),
                                  QCoreApplication::translate("main", "Quitter dès la fenêtre affichée (tests)."));
    parser.addOption(quitOption);
    // Traitée plus haut quand elle est seule ; ici pour l'aide.
    QCommandLineOption doctorOption(QStringLiteral("doctor"),
                                    QCoreApplication::translate("main", "Vérifier l'installation et dire quoi installer (option à donner seule)."));
    parser.addOption(doctorOption);
    parser.process(app);
    if (parser.isSet(doctorOption)) {
        QTextStream(stderr) << QCoreApplication::translate("main", "ik : --doctor s'emploie seule.") + QLatin1Char('\n');
        return 2;
    }

    const OpenRequest req = parseOpenRequest(parser.positionalArguments(), QDir::currentPath());

    MainWindow window;
    const bool measuring = parser.isSet(quitOption);   // ni session ni récupération
    if (req.files.isEmpty() && !measuring)
        window.restoreSession(req.projectDir);
    else if (!req.projectDir.isEmpty())
        window.openProject(req.projectDir);
    for (const QString &file : req.files)
        window.openFileAt(file, req.positions.value(file, {0, 0}));
    window.show();
    if (!measuring)
        window.offerRecovery();

    if (measuring)
        QMetaObject::invokeMethod(&app, &QApplication::quit, Qt::QueuedConnection);

    return app.exec();
}
