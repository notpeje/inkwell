// Banc de torture d'Inkwell, lancé par scripts/torture.sh (qui isole la configuration).
//
//   ik_torture <données> <projet> <travail|repos|extremes|fuites> [minutes] [cahier]

#include "Measures.h"
#include "Robot.h"

#include "ui/AppStyle.h"

#include <QMessageBox>
#include <QTimer>

#include <cstdio>

int main(int argc, char *argv[])
{
    Measures::now();   // départ de l'horloge
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    TimedApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("inkwell"));
    QApplication::setStyle(new AppStyle);
    const QStringList args = QApplication::arguments();
    // Le robot écrit et efface : jamais avec la configuration de l'utilisateur.
    if (args.size() < 4 || !qEnvironmentVariable("XDG_CONFIG_HOME").startsWith(args.value(1))) {
        std::fprintf(stderr, "À lancer par scripts/torture.sh\n");
        return 2;
    }

    // Personne pour répondre : une question inattendue est refusée, et signalée.
    QTimer dialogs;
    QObject::connect(&dialogs, &QTimer::timeout, &app, [] {
        QWidget *modal = QApplication::activeModalWidget();
        if (!modal)
            return;
        const auto *box = qobject_cast<QMessageBox *>(modal);
        Measures::instance().fail(QStringLiteral("question inattendue : ")
                                  + (box ? box->text().section(QLatin1Char('\n'), 0, 0) : modal->windowTitle()));
        modal->close();
    });
    dialogs.start(500);

    const QString mode = args.at(3);
    const double minutes = args.value(4, QStringLiteral("2")).toDouble();
    Robot robot(args.at(1), args.at(2));
    if (mode == QLatin1String("travail"))
        robot.work(minutes, args.contains(QStringLiteral("cahier")));
    else if (mode == QLatin1String("repos"))
        robot.idle(minutes);
    else if (mode == QLatin1String("extremes"))
        robot.extremes();
    else if (mode == QLatin1String("fuites"))
        robot.leaks();
    else
        return 2;
    return Measures::instance().report();
}
