#pragma once

// Rangée de filtres de la liste de tâches : une pastille par tag (une seule allumée à la fois,
// « sans tag » en plus), un bouton de période (du … au …, raccourcis), « Effacer les filtres ».
// Ne filtre rien lui-même : il émet changed, la page relit tagFilter et period.

#include <QDate>
#include <QWidget>

#include <functional>
#include <utility>

class QDateEdit;
class QHBoxLayout;
class QToolButton;
class Theme;

class TodoFilterBar : public QWidget
{
    Q_OBJECT

public:
    using TagColor = std::function<QColor(const QString &tag)>;

    explicit TodoFilterBar(QWidget *parent = nullptr);

    void setTheme(const Theme &theme, TagColor color);
    // Tags proposés ; le tag allumé disparu de la liste s'éteint (changed émis).
    void setTags(const QStringList &tags, bool untagged);

    bool byTag() const { return m_byTag; }
    QString tag() const { return m_tag; }   // vide avec byTag : « sans tag »
    void setTagFilter(bool byTag, const QString &tag = {});
    QDate from() const { return m_from; }
    QDate to() const { return m_to; }
    void setPeriod(const QDate &from, const QDate &to);
    bool isActive() const { return m_byTag || m_from.isValid() || m_to.isValid(); }
    // Tag et période remis à zéro.
    void clear();
    // « Effacer les filtres » montré : un filtre de la barre ou la recherche de la page.
    void setClearShown(bool shown);

    QToolButton *periodButton() const { return m_period; }
    QToolButton *clearButton() const { return m_clear; }
    QList<QToolButton *> chips() const { return m_chips; }
    // Texte du bouton de période : « Dates : toutes », « 01/12/2026 → 15/12/2026 », « depuis … ».
    static QString periodText(const QDate &from, const QDate &to);
    // Raccourcis du panneau de période, autour de today : semaine du lundi au dimanche, mois, année.
    enum class Preset { Week, Month, Year };
    static std::pair<QDate, QDate> preset(Preset preset, const QDate &today);
    void applyPreset(Preset preset) { const auto [a, b] = this->preset(preset, QDate::currentDate()); setPeriod(a, b); }

Q_SIGNALS:
    void changed();
    void clearRequested();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void buildPeriodMenu();
    void rebuildChips();
    void styleChips();
    void updatePeriod();
    QToolButton *chipFor(const QString &tag, bool untagged);

    QHBoxLayout *m_chipLayout;
    QList<QToolButton *> m_chips;
    QToolButton *m_period;
    QToolButton *m_clear;
    QDateEdit *m_fromEdit = nullptr;
    QDateEdit *m_toEdit = nullptr;
    QStringList m_tags;
    bool m_untagged = false;
    bool m_byTag = false;
    QString m_tag;
    QDate m_from, m_to;
    TagColor m_color;
    QColor m_base, m_text, m_dim, m_accent;
    bool m_updating = false;
};
