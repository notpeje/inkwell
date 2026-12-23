#include "notebook/NoteRewriter.h"

#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "notebook/FrontMatter.h"
#include "notebook/NoteSaver.h"

#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

#include <algorithm>

NoteRewriter::NoteRewriter(NoteIndex *notes, EditorTabs *tabs, NoteSaver *saver, QObject *parent)
    : QObject(parent)
    , m_notes(notes)
    , m_tabs(tabs)
    , m_saver(saver)
{
}

void NoteRewriter::updateLinks(const QString &from, const QString &to)
{
    const QList<NoteIndex::Change> changes = m_notes->rename(m_notes->relative(from), m_notes->relative(to));
    int done = 0;
    QStringList failed;
    for (const NoteIndex::Change &change : changes) {
        const auto retarget = [&change](const QString &text) -> std::optional<QString> {
            return WikiLinks::retarget(text, change.targets);
        };
        if (rewrite(change.note, retarget))
            ++done;
        else
            failed << change.note;
    }
    if (!failed.isEmpty())
        Q_EMIT errorOccurred(tr("Renommer"), tr("Liens non mis à jour dans :\n%1").arg(failed.join(QLatin1Char('\n'))));
    else if (done > 0)
        Q_EMIT message(done == 1 ? tr("Liens mis à jour dans 1 note") : tr("Liens mis à jour dans %1 notes").arg(done));
}

bool NoteRewriter::setProperty(const QString &file, const QString &key, const QString &value)
{
    bool refused = false;
    const bool done = rewrite(file, [&](const QString &text) {
        const auto changed = FrontMatter::set(text, key, value);
        refused = !changed;
        return changed;
    });
    if (refused)
        Q_EMIT message(tr("« %1 » est trop particulier pour le tableau : à changer dans la note").arg(key));
    else if (!done)
        Q_EMIT message(tr("%1 n'a pas pu être modifiée").arg(file));
    else
        m_saver->flush();   // note ouverte : écrite tout de suite, le tableau la relit
    return done;
}

bool NoteRewriter::rewrite(const QString &note, const Change &change)
{
    if (m_guard && !m_guard())
        return false;
    const QString path = m_notes->absolute(note);
    if (EditorTab *editor = m_tabs->findEditor(path)) {   // annulable ; NoteSaver l'écrira
        const auto text = change(editor->text());
        if (!text)
            return false;
        int line = 0;
        int column = 0;
        editor->getCursorPosition(&line, &column);
        editor->restoreText(*text, editor->encoding());
        editor->setCursorPosition(line, std::min(column, editor->lineLength(line)));
        return true;
    }
    QFile file(path);
    if (QFileInfo(path).isSymLink() || !file.open(QIODevice::ReadOnly))
        return false;
    const QByteArray data = file.readAll();
    file.close();
    const QString text = QString::fromUtf8(data);
    const bool bom = data.startsWith("\xEF\xBB\xBF");
    const auto encode = [bom](const QString &s) { return (bom ? QByteArray("\xEF\xBB\xBF") : QByteArray()) + s.toUtf8(); };
    if (encode(text) != data)   // pas de l'UTF-8 : la réécrire l'abîmerait
        return false;
    const auto result = change(text);
    if (!result)
        return false;
    QSaveFile out(path);
    const QByteArray changed = encode(*result);
    if (!out.open(QIODevice::WriteOnly) || out.write(changed) != changed.size() || !out.commit())
        return false;
    m_notes->updateFile(path);
    return true;
}
