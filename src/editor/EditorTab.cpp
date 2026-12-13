#include "editor/EditorTab.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QSaveFile>

EditorTab::EditorTab(QWidget *parent)
    : QsciScintilla(parent)
{
    // Réglages minimaux : thème, lexers et marges arrivent à l'étape 3.
    setUtf8(true);
    setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    setEolMode(EolUnix);
}

QString EditorTab::normalizedPath(const QString &path)
{
    const QFileInfo info(path);
    const QString canonical = info.canonicalFilePath();   // vide si le fichier n'existe pas
    return canonical.isEmpty() ? QDir::cleanPath(info.absoluteFilePath()) : canonical;
}

QString EditorTab::displayName() const
{
    return isUntitled() ? tr("sans titre") : QFileInfo(m_filePath).fileName();
}

bool EditorTab::load(const QString &path, QString *error)
{
    QFile file(path);
    if (!file.exists()) {
        clear();
    } else {
        if (!file.open(QIODevice::ReadOnly)) {
            if (error)
                *error = file.errorString();
            return false;
        }
        const QByteArray data = file.readAll();
        // Fin de ligne du fichier conservée pour les nouvelles lignes.
        if (data.contains("\r\n"))
            setEolMode(EolWindows);
        else if (data.contains('\r') && !data.contains('\n'))
            setEolMode(EolMac);
        else
            setEolMode(EolUnix);
        setText(QString::fromUtf8(data));
    }
    // Le chargement ne doit pas pouvoir être annulé (ctrl-z viderait le fichier).
    SendScintilla(SCI_EMPTYUNDOBUFFER);
    setModified(false);
    setFilePath(normalizedPath(path));
    return true;
}

bool EditorTab::save(QString *error)
{
    if (isUntitled()) {
        if (error)
            *error = tr("Fichier sans titre : choisir un nom.");
        return false;
    }
    return writeTo(m_filePath, error);
}

bool EditorTab::saveAs(const QString &path, QString *error)
{
    if (!writeTo(path, error))
        return false;
    setFilePath(normalizedPath(path));
    return true;
}

bool EditorTab::writeTo(const QString &path, QString *error)
{
    // QSaveFile écrit dans un fichier temporaire puis le renomme : jamais de fichier
    // à moitié écrit. Repli en écriture directe si le dossier n'accepte pas de
    // fichier temporaire (fichier modifiable dans un dossier protégé).
    QSaveFile file(path);
    file.setDirectWriteFallback(true);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = file.errorString();
        return false;
    }
    const QByteArray data = text().toUtf8();
    if (file.write(data) != data.size() || !file.commit()) {
        if (error)
            *error = file.errorString();
        file.cancelWriting();
        return false;
    }
    setModified(false);
    return true;
}

void EditorTab::setFilePath(const QString &path)
{
    if (path == m_filePath)
        return;
    m_filePath = path;
    Q_EMIT filePathChanged(path);
}
