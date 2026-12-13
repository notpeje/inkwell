#include "ui/CommandPalette.h"

#include "app/CommandRegistry.h"
#include "app/KeymapManager.h"

#include <QAction>
#include <QCollator>
#include <QLineEdit>

#include <algorithm>

CommandPalette::CommandPalette(CommandRegistry *registry, KeymapManager *keymap, QWidget *window)
    : FuzzyPopup(window)
    , m_registry(registry)
    , m_keymap(keymap)
{
    field()->setPlaceholderText(tr("Commande"));
}

void CommandPalette::toggle()
{
    if (isOpen()) {
        dismiss();
        return;
    }
    reload();
    popup();
}

QString CommandPalette::cleanTitle(const QString &title)
{
    QString text = title;
    text.replace(QLatin1String("&&"), QLatin1String("\x01"));
    text.remove(QLatin1Char('&'));
    text.replace(QLatin1Char('\x01'), QLatin1Char('&'));
    if (text.endsWith(QChar(0x2026)))
        text.chop(1);
    else if (text.endsWith(QLatin1String("...")))
        text.chop(3);
    return text.trimmed();
}

void CommandPalette::reload()
{
    struct Entry
    {
        QString id;
        Item item;
    };
    QList<Entry> entries;
    for (const QString &id : m_registry->ids()) {
        const QAction *action = m_registry->action(id);
        if (id == QLatin1String(ToggleId) || !action || !action->isEnabled())
            continue;
        QStringList keys;
        for (const QKeySequence &seq : m_keymap->shortcuts(id))
            keys << seq.toString(QKeySequence::NativeText);
        entries << Entry{id, Item{cleanTitle(action->text()), id, keys.join(QLatin1String(", "))}};
    }
    QCollator collator;
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::stable_sort(entries.begin(), entries.end(), [&collator](const Entry &a, const Entry &b) {
        return collator.compare(a.item.text, b.item.text) < 0;
    });
    QList<Item> items;
    m_ids.clear();
    for (const Entry &e : entries) {
        m_ids << e.id;
        items << e.item;
    }
    setItems(items);
}

void CommandPalette::accept(int item)
{
    if (item >= 0 && item < m_ids.size())
        m_registry->run(m_ids.at(item));
}
