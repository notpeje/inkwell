#include "app/FileActions.h"

#include "editor/EditorTab.h"
#include "editor/EditorColumns.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QInputDialog>
#include <QMessageBox>

namespace {

bool present(const QString &path)
{
    const QFileInfo info(path);
    return info.exists() || info.isSymLink();   // un lien cassé occupe aussi le nom
}

// Chemin tel que le portent les onglets : dossier réel, puis le nom.
QString realPath(const QString &path)
{
    const QFileInfo info(path);
    return QDir(QFileInfo(info.absolutePath()).canonicalFilePath()).filePath(info.fileName());
}

} // namespace

FileActions::FileActions(EditorColumns *columns, QWidget *window)
    : QObject(window)
    , m_columns(columns)
{
    m_askName = [window](const QString &title, const QString &initial) {
        bool ok = false;
        const QString name = QInputDialog::getText(window, title, tr("Nom :"), QLineEdit::Normal, initial, &ok);
        return ok ? name : QString();
    };
    m_confirm = [window](const QString &question) {
        QMessageBox box(QMessageBox::Question, tr("Corbeille"), question, QMessageBox::Yes | QMessageBox::Cancel, window);
        box.setTextFormat(Qt::PlainText);   // le nom vient du projet
        box.setDefaultButton(QMessageBox::Yes);
        return box.exec() == QMessageBox::Yes;
    };
}

QString FileActions::nameError(const QString &dir, const QString &name)
{
    if (name.trimmed().isEmpty() || name == QLatin1String(".") || name == QLatin1String(".."))
        return tr("Nom vide ou réservé.");
    if (name.contains(QLatin1Char('/')) || name.contains(QChar(0)))
        return tr("Un nom ne peut pas contenir « / ».");
    if (present(QDir(dir).filePath(name)))
        return tr("« %1 » existe déjà.").arg(name);
    return {};
}

QString FileActions::askPath(const QString &title, const QString &dir, const QString &initial, const QString &suffix)
{
    QString name = m_askName(title, initial);
    if (name.isEmpty() || name == initial)
        return {};
    // Nom exact et non « a un point » : « Plan v1.2 » n'a pas d'extension.
    if (!name.trimmed().isEmpty() && !name.trimmed().endsWith(suffix, Qt::CaseInsensitive))
        name = name.trimmed() + suffix;
    const QString error = nameError(dir, name);
    if (!error.isEmpty()) {
        Q_EMIT errorOccurred(title, error);
        return {};
    }
    return QDir(dir).filePath(name);
}

void FileActions::newFile(const QString &dir)
{
    const QString title = tr("Nouveau fichier");
    createFile(title, askPath(title, dir, {}));
}

QString FileActions::newDrawing(const QString &dir, const QString &suffix)
{
    const QString title = tr("Nouveau dessin");
    const QString path = askPath(title, dir, {}, suffix);
    return createFile(title, path) ? path : QString();
}

bool FileActions::create(const QString &title, const QString &dir, const QString &name, const QByteArray &content)
{
    const QString error = nameError(dir, name);
    if (!error.isEmpty()) {
        Q_EMIT errorOccurred(title, error);
        return false;
    }
    return createFile(title, QDir(dir).filePath(name), content);
}

bool FileActions::createFile(const QString &title, const QString &path, const QByteArray &content)
{
    if (path.isEmpty())
        return false;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly)   // jamais par-dessus un autre
        || file.write(content) != content.size() || !file.flush()) {
        Q_EMIT errorOccurred(title, tr("Impossible de créer %1 :\n%2").arg(path, file.errorString()));
        return false;
    }
    file.close();
    Q_EMIT created(path, false);
    Q_EMIT changed();
    return true;
}

void FileActions::newFolder(const QString &dir)
{
    const QString title = tr("Nouveau dossier");
    const QString path = askPath(title, dir, {});
    if (path.isEmpty())
        return;
    if (!QDir().mkdir(path)) {
        Q_EMIT errorOccurred(title, tr("Impossible de créer %1.").arg(path));
        return;
    }
    Q_EMIT created(path, true);
    Q_EMIT changed();
}

void FileActions::rename(const QString &path)
{
    renameKeeping(path, {});
}

void FileActions::renameKeeping(const QString &path, const QString &suffix)
{
    const QString title = tr("Renommer");
    const QFileInfo info(path);
    const QString target = askPath(title, info.absolutePath(), info.fileName(), suffix);
    if (target.isEmpty())
        return;
    // Un lien renommé ne déplace pas sa cible : les onglets, ouverts sur elle, ne bougent pas.
    const QString from = info.isSymLink() ? QString() : realPath(path);
    const QString to = realPath(target);
    if (EditorTab *other = m_columns->findEditor(to)) {
        Q_EMIT errorOccurred(title, tr("Un onglet est déjà ouvert sur %1.").arg(other->filePath()));
        return;
    }
    QFile file(path);
    if (!file.rename(target)) {
        Q_EMIT errorOccurred(title, tr("Impossible de renommer %1 :\n%2").arg(path, file.errorString()));
        return;
    }
    if (!from.isEmpty()) {
        for (EditorTab *editor : m_columns->editors()) {
            const QString current = editor->filePath();
            if (current == from || current.startsWith(from + QLatin1Char('/')))
                editor->relocate(to + current.mid(from.size()));
        }
    }
    Q_EMIT renamed(path, target);
    Q_EMIT changed();
}

void FileActions::trash(const QString &path)
{
    const QFileInfo info(path);
    if (!present(path)
        || !m_confirm(info.isDir() && !info.isSymLink() ? tr("Mettre le dossier « %1 » et son contenu à la corbeille ?").arg(info.fileName())
                                                       : tr("Mettre « %1 » à la corbeille ?").arg(info.fileName())))
        return;
    QFile file(path);
    if (!file.moveToTrash()) {
        Q_EMIT errorOccurred(tr("Corbeille"), tr("Impossible de mettre %1 à la corbeille (rien n'a été supprimé) :\n%2")
                                                  .arg(path, file.errorString()));
        return;
    }
    Q_EMIT changed();
}
