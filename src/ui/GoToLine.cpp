#include "ui/GoToLine.h"

#include "editor/EditorTab.h"

#include <QLineEdit>
#include <QRegularExpression>

#include <algorithm>

GoToLine::GoToLine(QWidget *window)
    : FuzzyPopup(window)
{
    field()->setPlaceholderText(tr("Ligne, ou ligne:colonne"));
}

void GoToLine::toggle(EditorTab *editor)
{
    if (isOpen()) {
        dismiss();
        return;
    }
    if (!editor)
        return;
    m_editor = editor;
    setItems({Item{tr("Aller à cette ligne"), tr("de 1 à %1").arg(editor->lines()), {}}});
    popup();
}

std::optional<std::pair<int, int>> GoToLine::parse(const QString &text)
{
    static const QRegularExpression re(QStringLiteral("^\\s*:?(\\d{1,9})(?::(\\d{1,9})?)?\\s*$"));
    const QRegularExpressionMatch m = re.match(text);
    if (!m.hasMatch())
        return std::nullopt;
    return std::pair{std::max(1, m.captured(1).toInt()), std::max(1, m.captured(2).toInt())};
}

QList<FuzzyPopup::Row> GoToLine::filter(const QString &query) const
{
    return parse(query) ? QList<Row>{Row{0, 0.0, {}, {}}} : QList<Row>{};
}

void GoToLine::accept(int)
{
    if (const auto target = parse(field()->text()); target && m_editor)
        m_editor->goTo(target->first - 1, target->second - 1);
}
