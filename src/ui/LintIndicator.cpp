#include "ui/LintIndicator.h"

#include "editor/EditorTab.h"
#include "ui/ToolTip.h"

LintIndicator::LintIndicator(QWidget *parent)
    : StatusItem(parent)
{
    setTextFormat(Qt::PlainText);
    setClickable(true);
    hide();
}

void LintIndicator::show(const QString &tool, const QString &error, const EditorTab *editor)
{
    setVisible(!tool.isEmpty() && editor);
    if (tool.isEmpty() || !editor)
        return;
    if (!error.isEmpty()) {
        setText(tool + QStringLiteral(" ✕"));
        setToolTip(ToolTip::plain(error));
        return;
    }
    int errors = 0;
    int others = 0;
    for (const EditorTab::LocatedProblem &p : editor->problems())
        ++(p.problem.severity == LintProblem::Severity::Error ? errors : others);
    QStringList parts;
    if (errors > 0)
        parts << QStringLiteral("✕ %1").arg(errors);
    if (others > 0)
        parts << QStringLiteral("⚠ %1").arg(others);
    setText(parts.isEmpty() ? QStringLiteral("✓ ") + tool : parts.join(QLatin1Char(' ')));
    setToolTip(parts.isEmpty() ? tr("%1 : aucun problème").arg(tool)
                               : tr("%1 : %2 erreur(s), %3 remarque(s). Cliquer : problème suivant (f8)")
                                     .arg(tool).arg(errors).arg(others));
}
