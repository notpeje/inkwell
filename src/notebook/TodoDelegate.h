#pragma once

// Ligne d'une liste de tâches : rond à cocher, tag en pastille (couleur tirée du tag), texte,
// date (« 12/12/2026 » : de création, puis « début → fin » une fois faite), puis
// crayon et corbeille montrés au survol ; filet entre les lignes. Clic sur le rond : coche
// (espace aussi) ; sur la pastille, le crayon ou la corbeille : demande émise.

#include "ui/PaintedItemDelegate.h"

#include <QColor>
#include <QDateTime>

class TodoDelegate : public PaintedItemDelegate
{
    Q_OBJECT

public:
    enum Role { IdRole = Qt::UserRole, CreatedRole, DoneAtRole, TagRole };
    enum class Part { None, Circle, Tag, Edit, Delete };
    static constexpr int RowHeight = 40;

    using PaintedItemDelegate::PaintedItemDelegate;

    void setColors(const QColor &accent, const QColor &dim);
    // Couleurs des tags : une par tag, toujours la même pour un même tag.
    void setTagColors(const QList<QColor> &colors) { m_tagColors = colors; }
    QColor tagColor(const QString &tag) const;
    // Largeur de la colonne des tags (la plus large pastille de la liste) : textes alignés ; 0 sans tags.
    void setTagColumn(int width) { m_tagColumn = width; }
    static int tagWidth(const QFont &font, const QString &tag);
    // Pastille du tag de la ligne ; vide sans tag.
    static QRect tagRect(const QStyleOptionViewItem &option, const QString &tag);
    // Partie de la ligne row sous le point pos.
    static Part partAt(const QRect &row, const QPoint &pos);
    static QRect partRect(const QRect &row, Part part);
    // « 02/12/2026 » (JJ/MM/AAAA) ; vide si invalide.
    static QString dateText(const QDate &date);
    // Dates de la ligne, sans texte devant : création, et « création → fin » une fois faite.
    static QString label(const QModelIndex &index);

    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    void setEditorData(QWidget *editor, const QModelIndex &index) const override;
    // N'écrit pas dans le modèle : émet taskEdited (texte et tag ensemble, une seule annulation).
    void setModelData(QWidget *editor, QAbstractItemModel *model, const QModelIndex &index) const override;
    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                              const QModelIndex &index) const override;
    bool helpEvent(QHelpEvent *event, QAbstractItemView *view, const QStyleOptionViewItem &option,
                   const QModelIndex &index) override;

Q_SIGNALS:
    void editRequested(const QModelIndex &index);
    void deleteRequested(const QModelIndex &index);
    void tagRequested(const QModelIndex &index);
    void taskEdited(const QString &id, const QString &text, const QString &tag) const;

protected:
    bool eventFilter(QObject *object, QEvent *event) override;
    bool editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option,
                     const QModelIndex &index) override;

private:
    static QRect circleRect(const QRect &row) { return partRect(row, Part::Circle); }
    void drawActions(QPainter *painter, const QStyleOptionViewItem &option, const QColor &idle) const;
    QRect textRect(const QStyleOptionViewItem &option, const QModelIndex &index) const;

    QColor m_accent, m_dim;
    QList<QColor> m_tagColors;
    int m_tagColumn = 0;
};
