#include "app/CommandLine.h"

#include <QFileInfo>

OpenRequest parseOpenRequest(const QStringList &args)
{
    OpenRequest req;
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
