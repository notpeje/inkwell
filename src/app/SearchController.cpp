#include "app/SearchController.h"

#include "editor/EditorTab.h"
#include "editor/EditorColumns.h"
#include "editor/TextSearch.h"
#include "ui/FindBar.h"
#include "ui/SearchResultsView.h"

#include <QDir>
#include <QFileInfo>
#include <QLineEdit>
#include <QMessageBox>

namespace {

using Sci = QsciScintillaBase;

QString quoted(const QString &pattern)
{
    return SearchController::tr("« %1 »").arg(pattern);
}

} // namespace

SearchController::SearchController(FindBar *bar, SearchResultsView *view, EditorColumns *columns, QObject *parent)
    : QObject(parent)
    , m_bar(bar)
    , m_view(view)
    , m_columns(columns)
    , m_search(new FileSearch(this))
    , m_confirm([this](int hits, int files) { return defaultConfirm(hits, files); })
{
    connect(bar, &FindBar::replacementEdited, this, &SearchController::onReplacementEdited);
    connect(bar, &FindBar::searchChanged, this, &SearchController::onSearchChanged);
    connect(bar, &FindBar::folderSearchRequested, this, &SearchController::runFolderSearch);
    connect(bar, &FindBar::folderReplaceAllRequested, this, &SearchController::replaceInFolder);
    connect(bar, &FindBar::closed, this, [this] {
        if (m_mode == Mode::File)   // l'aperçu suit la barre ; les résultats d'un dossier restent
            closeResults();
    });
    connect(view, &SearchResultsView::hitActivated, this, &SearchController::activateHit);
    connect(view, &SearchResultsView::replaceAllRequested, this, &SearchController::replaceAllFromResults);
    connect(view, &SearchResultsView::closeRequested, this, &SearchController::closeResults);
    connect(m_search, &FileSearch::fileFound, this, &SearchController::onFileFound);
    connect(m_search, &FileSearch::finished, this, &SearchController::onFinished);
}

QString SearchController::countText(int hits, int files)
{
    const QString h = hits == 1 ? tr("1 occurrence") : tr("%1 occurrences").arg(hits);
    const QString f = files == 1 ? tr("1 fichier") : tr("%1 fichiers").arg(files);
    return tr("%1 dans %2").arg(h, f);
}

void SearchController::searchInFolder(const QString &dir)
{
    m_bar->showFindInFolder(dir);
}

void SearchController::showResults()
{
    if (m_view->isHidden()) {
        m_view->show();
        Q_EMIT resultsShown();
    }
}

void SearchController::updateReplacementPreview()
{
    const QString replacement = m_bar->replaceField()->text();
    m_view->setReplacement(replacement, m_bar->options().regex, !replacement.isEmpty());
}

void SearchController::onReplacementEdited()
{
    if (m_bar->scope() == FindBar::Scope::Folder) {
        if (m_mode == Mode::Folder)
            updateReplacementPreview();
        return;
    }
    // Portée fichier : la page s'ouvre dès qu'un remplacement est saisi.
    if (!m_bar->replaceField()->text().isEmpty() || (m_mode == Mode::File && !m_view->isHidden()))
        showFilePreview();
}

void SearchController::onSearchChanged()
{
    if (m_bar->scope() == FindBar::Scope::File) {
        if (m_mode == Mode::File && !m_view->isHidden())
            showFilePreview();
    } else if (m_mode == Mode::Folder) {
        updateReplacementPreview();   // l'option regex change le développement de $1
    }
}

void SearchController::showFilePreview()
{
    if (m_mode == Mode::Folder)
        m_search->cancel();
    m_mode = Mode::File;
    QsciScintilla *editor = m_bar->editor();
    m_previewEditor = editor;
    const TextSearch::Options options = m_bar->options();
    const auto *tab = qobject_cast<EditorTab *>(editor);
    const QString name = tab ? tab->displayName() : tr("sans titre");
    m_view->begin(tr("%1 dans %2").arg(quoted(options.pattern), name));

    QString summary;
    if (!editor) {
        summary = tr("Aucun fichier ouvert");
    } else if (options.pattern.isEmpty()) {
        summary = tr("Motif vide");
    } else if (!TextSearch::isValid(options)) {
        summary = tr("Regex invalide");
    } else {
        FileHits file;
        file.path = tab ? tab->filePath() : QString();
        file.displayName = name;
        const QList<TextSearch::Match> matches = TextSearch::findAll(editor, options, FindBar::HighlightLimit);
        for (const TextSearch::Match &m : matches) {
            SearchHit hit;
            hit.line = static_cast<int>(editor->SendScintilla(Sci::SCI_LINEFROMPOSITION, static_cast<unsigned long>(m.start)));
            const auto lineStart = static_cast<int>(editor->SendScintilla(Sci::SCI_POSITIONFROMLINE, static_cast<unsigned long>(hit.line)));
            const auto lineEnd = static_cast<int>(editor->SendScintilla(Sci::SCI_GETLINEENDPOSITION, static_cast<unsigned long>(hit.line)));
            // Texte partagé entre les occurrences d'une même ligne (fichier minifié).
            const bool sameLine = !file.hits.isEmpty() && file.hits.last().line == hit.line;
            hit.lineText = sameLine ? file.hits.last().lineText : editor->text(lineStart, lineEnd);
            hit.column = editor->text(lineStart, static_cast<int>(m.start)).size();
            hit.length = editor->text(static_cast<int>(m.start), std::min(static_cast<int>(m.end), lineEnd)).size();
            hit.captures = TextSearch::captures(editor, options, m);
            hit.position = m.start;
            hit.endPosition = m.end;
            file.hits << hit;
        }
        if (matches.isEmpty()) {
            summary = tr("Aucun résultat");
        } else {
            m_view->setFiles({file});
            summary = countText(static_cast<int>(matches.size()), 1);
            if (matches.size() >= FindBar::HighlightLimit)
                summary += tr(" (les %1 premières)").arg(FindBar::HighlightLimit);
        }
    }
    m_view->setSummary(summary);
    updateReplacementPreview();
    showResults();
}

bool SearchController::runFolderSearch()
{
    m_replaceAfterSearch = false;
    const QString dir = m_bar->folder();
    if (dir.isEmpty() || !QFileInfo(dir).isDir()) {
        m_bar->setFolderStatus(tr("Dossier introuvable"));
        return false;
    }
    const TextSearch::Options options = m_bar->options();
    if (options.pattern.isEmpty()) {
        m_bar->setFolderStatus(tr("Motif vide"));
        return false;
    }
    if (!SearchPattern(options).isValid())
        return false;   // la barre affiche déjà « Regex invalide »
    m_mode = Mode::Folder;
    m_searchedFolder = QDir(dir).absolutePath();
    m_searchedOptions = options;
    FileSearch::Request request{m_searchedFolder, options, {}, m_skippedSuffixes};
    // Fichiers ouverts : le texte de l'éditeur, modifications non enregistrées comprises.
    for (EditorTab *e : m_columns->editors()) {
        if (!e->isUntitled())
            request.openTexts.insert(EditorTab::normalizedPath(e->filePath()), e->text());
    }
    m_folderTitle = QDir(dir).dirName().isEmpty() ? dir : QDir(dir).dirName();
    m_view->begin(tr("%1 dans %2").arg(quoted(options.pattern), m_folderTitle));
    m_view->setSummary(tr("Recherche…"));
    m_bar->setFolderStatus(tr("Recherche…"));
    updateReplacementPreview();
    showResults();
    m_search->start(request);
    return true;
}

void SearchController::onFileFound(const FileHits &hits)
{
    if (m_mode != Mode::Folder)
        return;
    m_view->addFile(hits);
    m_view->setSummary(tr("Recherche… %1").arg(countText(m_view->hitCount(), static_cast<int>(m_view->files().size()))));
}

void SearchController::onFinished(const FileSearch::Summary &summary)
{
    if (m_mode != Mode::Folder)
        return;
    QString text;
    if (summary.hits == 0) {
        text = tr("Aucun résultat (%1 fichiers parcourus)").arg(summary.filesSearched);
        m_bar->setFolderStatus(tr("Aucun résultat"));
    } else {
        text = countText(summary.hits, summary.filesMatched);
        if (summary.truncated)
            text += tr(" — limité à %1").arg(FileSearch::HitLimit);
        m_bar->setFolderStatus(countText(summary.hits, summary.filesMatched));
    }
    // Relance après un remplacement : ce qui a été fait, puis ce qui reste.
    if (!m_replacedText.isEmpty()) {
        text = m_replacedText + QStringLiteral(" — ") + (summary.hits == 0 ? tr("plus rien à remplacer") : text);
        m_bar->setFolderStatus(m_replacedText);
        m_replacedText.clear();
    }
    m_view->setSummary(text);
    if (m_replaceAfterSearch) {
        m_replaceAfterSearch = false;
        if (summary.hits == 0)
            report(tr("Rien à remplacer : aucune occurrence"));
        else
            replaceListedFiles();
    }
}

void SearchController::report(const QString &text)
{
    m_bar->setFolderStatus(text);
    Q_EMIT message(text);
}

bool SearchController::defaultConfirm(int hits, int files)
{
    return QMessageBox::question(m_view, tr("Tout remplacer"),
                                 tr("Remplacer %1 ?\nLes fichiers ouverts sont modifiés dans leur onglet "
                                    "(annulable) ; les autres directement sur le disque.")
                                     .arg(countText(hits, files)))
        == QMessageBox::Yes;
}

void SearchController::replaceAllFromResults()
{
    if (m_mode == Mode::File)
        m_bar->replaceAll();   // l'aperçu suit (FindBar::searchChanged)
    else if (m_mode == Mode::Folder)
        replaceInFolder();
}

void SearchController::replaceInFolder()
{
    // La liste affichée doit être celle du motif et du dossier de la barre ; sinon (pas
    // de recherche, recherche en cours, barre modifiée depuis), recherche d'abord.
    const bool upToDate = m_mode == Mode::Folder && !m_search->isRunning()
                       && m_searchedFolder == QDir(m_bar->folder()).absolutePath()
                       && m_searchedOptions == m_bar->options();
    if (!upToDate) {
        if (runFolderSearch())
            m_replaceAfterSearch = true;
        return;
    }
    if (m_view->files().isEmpty()) {
        report(tr("Rien à remplacer : aucune occurrence"));
        return;
    }
    replaceListedFiles();
}

void SearchController::replaceListedFiles()
{
    const QList<FileHits> files = m_view->files();
    if (!m_confirm(m_view->hitCount(), static_cast<int>(files.size()))) {
        report(tr("Remplacement annulé"));
        return;
    }
    const SearchPattern pattern(m_bar->options());
    const QString replacement = m_bar->replaceField()->text();
    int total = 0;
    int changed = 0;
    QStringList errors;
    for (const FileHits &f : files) {
        QString error;
        int n = 0;
        if (EditorTab *editor = m_columns->findEditor(f.path))
            n = replaceInEditor(editor, pattern, replacement);
        else
            n = FileSearch::replaceInFile(f.path, pattern, replacement, &error);
        if (n < 0) {
            errors << QStringLiteral("%1 : %2").arg(f.displayName, error);
        } else if (n > 0) {
            total += n;
            ++changed;
        }
    }
    m_replacedText = tr("Remplacé : %1").arg(countText(total, changed));
    Q_EMIT message(m_replacedText);
    if (!errors.isEmpty())
        Q_EMIT errorOccurred(tr("Remplacement incomplet"), errors.join(QLatin1Char('\n')));
    if (!runFolderSearch())   // la page montre ce qui reste
        m_replacedText.clear();
}

int SearchController::replaceInEditor(QsciScintilla *editor, const SearchPattern &pattern, const QString &replacement)
{
    const QString text = editor->text();
    const QList<SearchPattern::Occurrence> occurrences = pattern.findAll(text);
    if (occurrences.isEmpty())
        return 0;
    // Positions UTF-16 → octets, en un seul passage.
    struct Edit { long start; long end; QByteArray bytes; };
    QList<Edit> edits;
    long bytes = 0;
    qsizetype prev = 0;
    for (const SearchPattern::Occurrence &o : occurrences) {
        bytes += QStringView(text).mid(prev, o.start - prev).toUtf8().size();
        const long start = bytes;
        bytes += QStringView(text).mid(o.start, o.length).toUtf8().size();
        prev = o.start + o.length;
        edits << Edit{start, bytes, pattern.replacementFor(o, replacement).toUtf8()};
    }
    // De la fin vers le début : les positions restantes ne bougent pas.
    editor->SendScintilla(Sci::SCI_BEGINUNDOACTION);
    for (auto it = edits.crbegin(); it != edits.crend(); ++it) {
        editor->SendScintilla(Sci::SCI_SETTARGETRANGE, static_cast<unsigned long>(it->start), it->end);
        editor->SendScintilla(Sci::SCI_REPLACETARGET, static_cast<uintptr_t>(it->bytes.size()), it->bytes.constData());
    }
    editor->SendScintilla(Sci::SCI_ENDUNDOACTION);
    return static_cast<int>(edits.size());
}

long SearchController::positionOf(QsciScintilla *editor, int line, const QString &lineText, qsizetype column)
{
    const long lineStart = editor->SendScintilla(Sci::SCI_POSITIONFROMLINE, static_cast<unsigned long>(line));
    if (lineStart < 0)
        return editor->SendScintilla(Sci::SCI_GETLENGTH);
    const long lineEnd = editor->SendScintilla(Sci::SCI_GETLINEENDPOSITION, static_cast<unsigned long>(line));
    const long offset = QStringView(lineText).left(column).toUtf8().size();
    return std::min(lineStart + offset, lineEnd);
}

void SearchController::selectRange(QsciScintilla *editor, long start, long end)
{
    for (const long pos : {start, end}) {
        const long line = editor->SendScintilla(Sci::SCI_LINEFROMPOSITION, static_cast<unsigned long>(pos));
        editor->SendScintilla(Sci::SCI_ENSUREVISIBLEENFORCEPOLICY, static_cast<unsigned long>(line));
    }
    editor->SendScintilla(Sci::SCI_SETSEL, static_cast<unsigned long>(start), end);
    editor->SendScintilla(Sci::SCI_SCROLLRANGE, static_cast<unsigned long>(end), start);
    editor->setFocus();
}

void SearchController::activateHit(int file, int hit)
{
    const QList<FileHits> &files = m_view->files();
    if (file < 0 || file >= files.size() || hit < 0 || hit >= files.at(file).hits.size())
        return;
    const FileHits &f = files.at(file);
    const SearchHit &h = f.hits.at(hit);
    if (h.position >= 0) {   // aperçu du fichier courant
        if (!m_previewEditor)
            return;
        if (auto *tab = qobject_cast<EditorTab *>(m_previewEditor.data()))
            m_columns->show(tab);
        selectRange(m_previewEditor, h.position, h.endPosition);
        return;
    }
    EditorTab *editor = m_columns->openFile(f.path);
    if (!editor)
        return;
    selectRange(editor, positionOf(editor, h.line, h.lineText, h.column),
                positionOf(editor, h.line, h.lineText, h.column + h.length));
}

void SearchController::closeResults()
{
    m_search->cancel();
    m_view->hide();
    m_mode = Mode::None;
    m_previewEditor = nullptr;
    Q_EMIT resultsClosed();
}
