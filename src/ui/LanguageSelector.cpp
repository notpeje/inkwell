#include "ui/LanguageSelector.h"

#include "editor/EditorTab.h"
#include "editor/LexerFactory.h"

#include <QCollator>
#include <QLineEdit>

#include <algorithm>

LanguageSelector::LanguageSelector(QWidget *window)
    : FuzzyPopup(window)
{
    field()->setPlaceholderText(tr("Langage"));
}

void LanguageSelector::toggle(EditorTab *editor)
{
    if (isOpen()) {
        dismiss();
        return;
    }
    if (!editor)
        return;
    m_editor = editor;
    reload();
    popup();
}

void LanguageSelector::reload()
{
    const QString current = tr("actuel");
    const bool forced = m_editor && m_editor->isLanguageForced();
    const QString language = m_editor ? m_editor->language() : QString();

    QList<Item> items;
    m_ids.clear();
    // Détection automatique : marquée quand rien n'est forcé ; le détail dit ce qu'elle donne.
    const LexerFactory::Language *detected = forced ? nullptr : LexerFactory::language(language);
    m_ids << QLatin1String(AutoDetect);
    items << Item{tr("Détection automatique"), detected ? detected->name : tr("texte brut"),
                  forced ? QString() : current};
    m_ids << QString();
    items << Item{tr("Texte brut"), QStringLiteral("text"), forced && language.isEmpty() ? current : QString()};

    QList<const LexerFactory::Language *> languages;
    for (const QString &id : LexerFactory::languageIds())
        languages << LexerFactory::language(id);
    QCollator collator;
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::stable_sort(languages.begin(), languages.end(), [&collator](const auto *a, const auto *b) {
        return collator.compare(a->name, b->name) < 0;
    });
    for (const LexerFactory::Language *l : languages) {
        m_ids << l->id;
        items << Item{l->name, l->id, forced && l->id == language ? current : QString()};
    }
    setItems(items);
}

void LanguageSelector::accept(int item)
{
    if (!m_editor || item < 0 || item >= m_ids.size())
        return;
    const QString &id = m_ids.at(item);
    if (id == QLatin1String(AutoDetect))
        m_editor->clearForcedLanguage();
    else
        m_editor->forceLanguage(id);
}
