#include "app/CommandLine.h"

#include <QDir>
#include <QFileInfo>

OpenRequest parseOpenRequest(const QStringList &args, const QString &currentDir)
{
    OpenRequest req;
    if (args.isEmpty()) {
        if (currentDir.isEmpty())
            return req;
        const QString dir = QDir(currentDir).absolutePath();
        if (dir != QDir::homePath() && dir != QDir::rootPath() && QFileInfo(dir).isDir())
            req.projectDir = dir;
        return req;
    }
    for (const QString &arg : args) {
        const QFileInfo info(arg);
        if (info.isDir()) {
            if (req.projectDir.isEmpty())
                req.projectDir = info.absoluteFilePath();
        } else {
            // Un fichier inexistant est accepté : il sera créé au premier enregistrement.
            req.files << info.absoluteFilePath();
        }
    }
    if (req.projectDir.isEmpty() && !req.files.isEmpty())
        req.projectDir = QFileInfo(req.files.first()).absolutePath();
    return req;
}
