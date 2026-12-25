// Captures de la page de présentation, lancé par scripts/captures.sh (qui isole le dossier personnel).
//
//   ik_captures --liste
//   ik_captures <scène> <image à mettre à jour>
//
// L'image n'est réécrite que si l'écran a changé. Code de sortie : 0 inchangée, 10 changée, 1 échec.

#include "Scene.h"

#include "config/Language.h"
#include "ui/AppStyle.h"

#include <QApplication>
#include <QDir>

#include <cstdio>
#include <cstdlib>

namespace {

int take(const QString &name, const QString &path)
{
    const QImage taken = Scene(name, QDir::homePath()).play();
    if (taken.isNull()) {
        std::fprintf(stderr, "%s : échec\n", qPrintable(name));
        return 1;
    }
    const QImage previous(path);
    if (previous.convertToFormat(QImage::Format_RGB32) == taken.convertToFormat(QImage::Format_RGB32))
        return 0;
    return taken.save(path, "PNG", 0) ? 10 : 1;
}

} // namespace

int main(int argc, char *argv[])
{
    // Les scènes écrivent config.json : jamais dans le dossier personnel de l'utilisateur.
    if (!qEnvironmentVariableIsSet("IK_CAPTURES")) {
        std::fprintf(stderr, "À lancer par scripts/captures.sh\n");
        return 2;
    }
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("inkwell"));
    QApplication::setStyle(new AppStyle);
    Language::install(&app, qEnvironmentVariable("IK_LANGUE", QStringLiteral("fr")));
    QApplication::setCursorFlashTime(0);   // curseur fixe
    const QStringList args = QApplication::arguments();
    if (args.value(1) == QLatin1String("--liste")) {
        std::printf("%s\n", qPrintable(Scene::names().join(QLatin1Char('\n'))));
        return 0;
    }
    if (args.size() != 3 || !Scene::names().contains(args.at(1)))
        return 2;
    return take(args.at(1), args.at(2));
}
