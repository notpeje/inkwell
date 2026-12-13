#include "ui/FileFinder.h"

#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "project/ProjectIndex.h"
#include "ui/FuzzyMatcher.h"

#include <QDir>
#include <QFileInfo>
#include <QLineEdit>
#include <QLocale>
#include <QRegularExpression>
#include <QSet>

FileFinder::FileFinder(EditorTabs *tabs, ProjectIndex *index, QWidget *window)
    : FuzzyPopup(window)
    , m_tabs(tabs)
    , m_index(index)
{
    field()->setPlaceholderText(tr("Nom du fichier (nom:ligne pour aller à une ligne)"));
    // Nouveau parcours fini pendant que la popup est ouverte : liste mise à jour, motif gardé.
    connect(m_index, &ProjectIndex::updated, this, [this] {
        if (isOpen() && m_source == Source::Project)
            reload();
    });
}

void FileFinder::toggle(Source source)
{
    if (isOpen() && source == m_source) {
        dismiss();
        return;
    }
    m_source = source;
    if (source == Source::Project)
        m_index->refresh();
    field()->setPlaceholderText(source == Source::Project ? tr("Nom du fichier (nom:ligne pour aller à une ligne)")
                                                          : tr("Onglet ouvert"));
    reload();
    popup();
}

std::pair<QString, int> FileFinder::splitLine(const QString &query)
{
    static const QRegularExpression re(QStringLiteral("^(.*):(\\d+)\\s*$"));
    const QRegularExpressionMatch m = re.match(query);
    if (!m.hasMatch())
        return {query, 0};
    return {m.captured(1), m.captured(2).toInt()};
}

void FileFinder::reload()
{
    QList<Item> items;
    m_paths.clear();
    m_editors.clear();
    // Onglets repérés par leur chemin relatif à la racine (canonique, comme les chemins des
    // onglets) : comparer des textes, sans relire le disque pour chaque fichier de l'index.
    QSet<QString> seen;
    const QString root = m_index->root();
    const QString canonicalRoot = root.isEmpty() ? QString() : QFileInfo(root).canonicalFilePath();
    const QDir rootDir(canonicalRoot.isEmpty() ? root : canonicalRoot);
    auto shown = [&](const QString &path) {
        // Relatif à la racine si le fichier est dedans, sinon absolu.
        const QString rel = root.isEmpty() ? path : rootDir.relativeFilePath(path);
        return rel.startsWith(QLatin1String("../")) ? path : rel;
    };

    // Onglets, du plus récent au plus ancien ; l'onglet courant à la fin (entrée = l'onglet
    // d'avant, comme le buffer finder de Pulsar).
    QList<EditorTab *> editors = m_tabs->recentEditors();
    if (EditorTab *current = m_tabs->currentEditor(); current && editors.removeOne(current))
        editors << current;
    for (EditorTab *e : editors) {
        const QString path = e->isUntitled() ? QString() : e->filePath();
        const QString detail = path.isEmpty() ? QString() : shown(path);
        if (!detail.isEmpty())
            seen.insert(detail);
        items << Item{e->displayName(), detail, {}};
        m_paths << path;
        m_editors << e;
    }
    if (m_source == Source::Project) {
        const QStringList files = m_index->files();
        items.reserve(items.size() + files.size());
        for (const QString &rel : files) {
            if (seen.contains(rel))
                continue;
            items << Item{rel.mid(rel.lastIndexOf(QLatin1Char('/')) + 1), rel, {}};
            m_paths << m_index->absolutePath(rel);
            m_editors << nullptr;
        }
    }
    updateStatus();
    setItems(items);
}

void FileFinder::updateStatus()
{
    if (m_source == Source::OpenFiles) {
        setStatus(m_paths.isEmpty() ? tr("Aucun onglet ouvert") : QString());
    } else if (m_index->root().isEmpty()) {
        setStatus(tr("Aucun projet ouvert : onglets seulement"));
    } else if (!m_index->isReady()) {
        setStatus(tr("Indexation du projet…"));
    } else if (m_index->isTruncated()) {
        setStatus(tr("Liste limitée à %1 fichiers").arg(QLocale().toString(ProjectIndex::FileLimit)));
    } else {
        setStatus({});
    }
}

QList<FuzzyPopup::Row> FileFinder::filter(const QString &query) const
{
    const FuzzyMatcher matcher(splitLine(query).first, FuzzyMatcher::Mode::Path);
    const QList<Item> all = items();
    QList<Row> rows;
    if (matcher.isEmpty()) {
        for (int i = 0; i < all.size() && i < MaxRows; ++i)
            rows << Row{i, 0.0, {}, {}};
        return rows;
    }
    // Clé : le chemin affiché (relatif), ou le nom d'un onglet sans titre.
    auto key = [&all](int i) -> const QString & {
        return all.at(i).detail.isEmpty() ? all.at(i).text : all.at(i).detail;
    };
    for (int i = 0; i < all.size(); ++i) {
        if (const std::optional<double> s = matcher.score(key(i)))
            rows << Row{i, *s, {}, {}};
    }
    keepBest(&rows);
    for (Row &row : rows) {
        const Item &item = all.at(row.item);
        const QList<int> pos = matcher.positions(key(row.item));
        if (item.detail.isEmpty()) {
            row.textMatches = pos;
            continue;
        }
        row.detailMatches = pos;
        // Le nom affiché en gros est la fin du chemin : positions décalées.
        const qsizetype offset = item.detail.size() - item.text.size();
        if (item.detail.endsWith(item.text)) {
            for (int p : pos) {
                if (p >= offset)
                    row.textMatches << static_cast<int>(p - offset);
            }
        }
    }
    return rows;
}

void FileFinder::accept(int item)
{
    if (item < 0 || item >= m_paths.size())
        return;
    const int line = splitLine(field()->text()).second;
    EditorTab *editor = m_editors.at(item);
    if (editor)
        m_tabs->setCurrentWidget(editor);
    else
        editor = m_tabs->openFile(m_paths.at(item));
    if (!editor)
        return;
    if (line > 0) {
        const int target = std::min(line, editor->lines()) - 1;
        editor->setCursorPosition(target, 0);
        editor->ensureLineVisible(target);
    }
    editor->setFocus(Qt::OtherFocusReason);
}
