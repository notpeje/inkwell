#include "ui/EditorStatus.h"

#include "editor/EditorTab.h"
#include "editor/LexerFactory.h"
#include "ui/StatusItem.h"
#include "ui/ToolTip.h"

#include <QDir>
#include <QEvent>
#include <QMenu>
#include <QStatusBar>

EditorStatus::EditorStatus(QStatusBar *bar, QObject *parent)
    : QObject(parent)
    , m_bar(bar)
    , m_path(new StatusItem(bar))
    , m_cursor(new StatusItem(bar))
    , m_eol(new StatusItem(bar))
    , m_encoding(new StatusItem(bar))
    , m_language(new StatusItem(bar))
{
    m_path->setTextFormat(Qt::PlainText);
    bar->installEventFilter(this);
    // Un chemin long est coupé plutôt que d'élargir la fenêtre.
    m_path->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    bar->addWidget(m_path, 1);
    for (StatusItem *item : {m_cursor, m_eol, m_encoding, m_language})
        bar->addPermanentWidget(item);
    m_cursor->setToolTip(tr("Ligne:colonne (lignes, caractères sélectionnés)"));
    m_eol->setToolTip(tr("Fins de ligne : cliquer pour convertir"));
    m_eol->setClickable(true);
    m_language->setToolTip(tr("Langage : cliquer pour le choisir (ctrl-shift-l)"));
    m_language->setClickable(true);
    connect(m_eol, &StatusItem::clicked, this, &EditorStatus::showEolMenu);
    connect(m_encoding, &StatusItem::clicked, this, &EditorStatus::showEncodingMenu);
    connect(m_language, &StatusItem::clicked, this, &EditorStatus::languageClicked);
    refreshAll();
}

bool EditorStatus::eventFilter(QObject *watched, QEvent *event)
{
    // QStatusBar ne cache, à l'arrivée d'un message, que les éléments déjà visibles : un
    // message donné avant l'ouverture de la fenêtre (« Prêt ») s'écrirait sur le chemin.
    // L'attribut effacé, comme le fait QStatusBar, lui laisse le soin de le remontrer.
    if (watched == m_bar && event->type() == QEvent::Show && !m_bar->currentMessage().isEmpty()) {
        m_path->hide();
        m_path->setAttribute(Qt::WA_WState_ExplicitShowHide, false);
    }
    return QObject::eventFilter(watched, event);
}

void EditorStatus::setEditor(EditorTab *editor)
{
    if (editor != m_editor) {
        if (m_editor)
            disconnect(m_editor, nullptr, this, nullptr);
        m_editor = editor;
        if (editor) {
            connect(editor, &QsciScintilla::cursorPositionChanged, this, &EditorStatus::refreshCursor);
            connect(editor, &QsciScintilla::selectionChanged, this, &EditorStatus::refreshCursor);
            connect(editor, &QsciScintilla::modificationChanged, this, &EditorStatus::refreshPath);
            connect(editor, &EditorTab::filePathChanged, this, &EditorStatus::refreshPath);
            connect(editor, &EditorTab::eolModeChanged, this, &EditorStatus::refreshEol);
            connect(editor, &EditorTab::encodingChanged, this, &EditorStatus::refreshEncoding);
            connect(editor, &EditorTab::languageChanged, this, &EditorStatus::refreshLanguage);
        }
    }
    refreshAll();
}

void EditorStatus::setProjectDir(const QString &dir)
{
    m_projectDir = dir;
    refreshPath();
}

QString EditorStatus::cursorText(EditorTab *editor)
{
    auto send = [editor](unsigned int msg, unsigned long w = 0, long l = 0) {
        return editor->SendScintilla(msg, w, l);
    };
    const long caret = send(QsciScintillaBase::SCI_GETCURRENTPOS);
    const long line = send(QsciScintillaBase::SCI_LINEFROMPOSITION, static_cast<unsigned long>(caret));
    const long lineStart = send(QsciScintillaBase::SCI_POSITIONFROMLINE, static_cast<unsigned long>(line));
    const long column = send(QsciScintillaBase::SCI_COUNTCHARACTERS, static_cast<unsigned long>(lineStart), caret);
    QString text = QStringLiteral("%1:%2").arg(line + 1).arg(column + 1);

    const long selections = send(QsciScintillaBase::SCI_GETSELECTIONS);
    if (selections > 1)
        return text + QLatin1Char(' ') + tr("(%n sélections)", nullptr, static_cast<int>(selections));
    const long start = send(QsciScintillaBase::SCI_GETSELECTIONSTART);
    const long end = send(QsciScintillaBase::SCI_GETSELECTIONEND);
    if (start == end)
        return text;
    const long chars = send(QsciScintillaBase::SCI_COUNTCHARACTERS, static_cast<unsigned long>(start), end);
    const long first = send(QsciScintillaBase::SCI_LINEFROMPOSITION, static_cast<unsigned long>(start));
    long last = send(QsciScintillaBase::SCI_LINEFROMPOSITION, static_cast<unsigned long>(end));
    // Une sélection qui finit au début d'une ligne ne compte pas cette ligne.
    if (last > first && send(QsciScintillaBase::SCI_POSITIONFROMLINE, static_cast<unsigned long>(last)) == end)
        --last;
    return text + QStringLiteral(" (%1, %2)").arg(last - first + 1).arg(chars);
}

QString EditorStatus::eolName(QsciScintilla::EolMode mode)
{
    switch (mode) {
    case QsciScintilla::EolWindows:
        return QStringLiteral("CRLF");
    case QsciScintilla::EolMac:
        return QStringLiteral("CR");
    case QsciScintilla::EolUnix:
        break;
    }
    return QStringLiteral("LF");
}

QString EditorStatus::displayPath(const QString &path, const QString &projectDir)
{
    if (path.isEmpty())
        return tr("sans titre");
    if (!projectDir.isEmpty()) {
        const QString relative = QDir(projectDir).relativeFilePath(path);
        if (!relative.startsWith(QLatin1String("..")) && !QDir::isAbsolutePath(relative))
            return relative;
    }
    const QString home = QDir::homePath();
    if (path.startsWith(home + QLatin1Char('/')))
        return QLatin1Char('~') + path.mid(home.size());
    return path;
}

void EditorStatus::showEolMenu()
{
    if (!m_editor)
        return;
    QMenu menu;
    const QsciScintilla::EolMode current = m_editor->eolMode();
    for (QsciScintilla::EolMode mode : {QsciScintilla::EolUnix, QsciScintilla::EolWindows}) {
        QAction *action = menu.addAction(eolName(mode));
        action->setCheckable(true);
        action->setChecked(mode == current);
        connect(action, &QAction::triggered, this, [this, mode] {
            if (m_editor)
                m_editor->setLineEndings(mode);
        });
    }
    // Au-dessus de l'élément : la barre d'état est en bas de la fenêtre.
    const QPoint at = m_eol->mapToGlobal(QPoint(0, 0));
    menu.exec(at - QPoint(0, menu.sizeHint().height()));
}

void EditorStatus::refreshAll()
{
    const bool visible = m_editor;
    // Le chemin n'est jamais masqué ici : la barre d'état le cache elle-même le temps d'un
    // message temporaire, et ne le remontrerait pas après un hide() explicite.
    if (!visible) {
        m_path->clear();
        m_path->setToolTip(QString());
    }
    for (StatusItem *item : {m_cursor, m_eol, m_encoding, m_language})
        item->setVisible(visible);
    if (!visible)
        return;
    refreshPath();
    refreshCursor();
    refreshEol();
    refreshEncoding();
    refreshLanguage();
}

void EditorStatus::refreshPath()
{
    if (!m_editor)
        return;
    QString text = displayPath(m_editor->filePath(), m_projectDir);
    if (m_editor->isModified())
        text += QStringLiteral(" *");
    m_path->setText(text);
    m_path->setToolTip(ToolTip::plain(m_editor->filePath()));
}

void EditorStatus::refreshCursor()
{
    if (m_editor)
        m_cursor->setText(cursorText(m_editor));
}

void EditorStatus::refreshEol()
{
    if (m_editor)
        m_eol->setText(eolName(m_editor->eolMode()));
}

void EditorStatus::refreshEncoding()
{
    if (!m_editor)
        return;
    const bool invalid = m_editor->hasInvalidUtf8();
    m_encoding->setClickable(!invalid);
    if (invalid) {
        m_encoding->setText(tr("Encodage ⚠"));
        m_encoding->setToolTip(tr("Fichier binaire ou d'encodage inconnu : les octets illisibles sont "
                                  "remplacés à l'écran, et l'enregistrement est refusé pour ne pas les perdre"));
        return;
    }
    m_encoding->setText(TextEncoding::name(m_editor->encoding()) + (m_editor->hasBom() ? QStringLiteral(" BOM") : QString()));
    m_encoding->setToolTip(tr("Encodage du fichier : cliquer pour en changer"));
}

void EditorStatus::showEncodingMenu()
{
    if (!m_editor || m_editor->hasInvalidUtf8())
        return;
    QMenu menu;
    for (TextEncoding::Id id : {TextEncoding::Id::Utf8, TextEncoding::Id::Latin1, TextEncoding::Id::Windows1252}) {
        QAction *action = menu.addAction(tr("Enregistrer en %1").arg(TextEncoding::name(id)));
        action->setCheckable(true);
        action->setChecked(id == m_editor->encoding());
        connect(action, &QAction::triggered, this, [this, id] {
            if (m_editor)
                m_editor->setEncoding(id);
        });
    }
    const QPoint at = m_encoding->mapToGlobal(QPoint(0, 0));
    menu.exec(at - QPoint(0, menu.sizeHint().height()));
}

void EditorStatus::refreshLanguage()
{
    if (!m_editor)
        return;
    const LexerFactory::Language *language = LexerFactory::language(m_editor->language());
    m_language->setText(language ? language->name : tr("Texte brut"));
}
