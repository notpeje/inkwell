#include "app/CommandLine.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

#include <algorithm>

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
            static const QRegularExpression re(QStringLiteral("^(.+?):(\\d{1,9})(?::(\\d{1,9}))?:?$"));
            const QRegularExpressionMatch m = re.match(arg);
            if (!info.exists() && m.hasMatch() && QFileInfo(m.captured(1)).isFile()) {
                const QString path = QFileInfo(m.captured(1)).absoluteFilePath();
                req.files << path;
                req.positions.insert(path, {std::max(1, m.captured(2).toInt()), std::max(1, m.captured(3).toInt())});
                continue;
            }
            // Un fichier inexistant est accepté : il sera créé au premier enregistrement.
            req.files << info.absoluteFilePath();
        }
    }
    if (req.projectDir.isEmpty() && !req.files.isEmpty())
        req.projectDir = QFileInfo(req.files.first()).absolutePath();
    return req;
}
