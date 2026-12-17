#include "editor/EditorAccessibility.h"

#include "editor/EditorTab.h"

#include <QAccessibleWidget>
#include <QApplication>

namespace {

// Le strict nécessaire : un champ de texte, sans son contenu.
class SleepingInterface : public QAccessibleWidget
{
public:
    explicit SleepingInterface(QWidget *widget)
        : QAccessibleWidget(widget, QAccessible::EditableText)
    {
    }
};

} // namespace

EditorAccessibility &EditorAccessibility::instance()
{
    static EditorAccessibility observer;
    return observer;
}

void EditorAccessibility::install()
{
    static const bool installed = [] {
        QAccessible::installFactory(&EditorAccessibility::create);
        QAccessible::installActivationObserver(&instance());
        return true;
    }();
    Q_UNUSED(installed)
}

QAccessibleInterface *EditorAccessibility::create(const QString &, QObject *object)
{
    // Sinon nullptr : QScintilla fournit la sienne.
    auto *editor = qobject_cast<EditorTab *>(object);
    return editor && !instance().m_active ? new SleepingInterface(editor) : nullptr;   // Qt en prend possession
}

void EditorAccessibility::accessibilityActiveChanged(bool active)
{
    m_active = active;
    if (!active)
        return;
    for (QWidget *widget : QApplication::allWidgets()) {
        if (!qobject_cast<EditorTab *>(widget))
            continue;
        QAccessibleInterface *interface = QAccessible::queryAccessibleInterface(widget);
        // Retirée : redemandée à la prochaine question, à QScintilla cette fois.
        if (dynamic_cast<SleepingInterface *>(interface))
            QAccessible::deleteAccessibleInterface(QAccessible::uniqueId(interface));
    }
}
