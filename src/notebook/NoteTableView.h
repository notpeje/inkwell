#pragma once

// Tableau des fiches du cahier : choix du type, filtre, tri, colonnes à déplacer, élargir ou
// cacher (clic droit sur l'en-tête). Entrée ou double-clic : modifie la case, ou ouvre la note
// depuis son nom. Échap : revient aux notes.
//
// La présentation de chaque type est gardée dans l'état du cahier.

#include "notebook/NoteTableModel.h"

#include <QJsonObject>
#include <QWidget>

#include <functional>

class NoteIndex;
class NoteTableFilter;
class NoteTemplates;
class PanelHeader;
class QComboBox;
class QLineEdit;
class QPushButton;
class QTableView;
class QTimer;

class NoteTableView : public QWidget
{
    Q_OBJECT

public:
    static constexpr int MaxInitialWidth = 260;

    // index, templates : non propriétaires. statePath : présentation des tableaux.
    NoteTableView(const NoteIndex *index, const NoteTemplates *templates, const QString &statePath,
                  QWidget *parent = nullptr);

    void setEditor(NoteTableModel::Editor editor);
    // Faux : ne rien écrire (cahier passé à une autre fenêtre).
    void setGuard(std::function<bool()> guard) { m_guard = std::move(guard); }

    // Relit les fiches. type : celui à montrer ; vide : garde le choix actuel.
    void refresh(const QString &type = {});
    QString type() const;
    void focusTable();
    void focusFilter();
    void copyCell() const;
    void openCurrent();
    // Présentation écrite tout de suite.
    void saveState();

    QTableView *table() const { return m_table; }
    QComboBox *types() const { return m_types; }
    QLineEdit *filter() const { return m_filterField; }

Q_SIGNALS:
    void openRequested(const QString &file);
    void newRequested(const QString &type);
    void closeRequested();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void showType();
    void fill();
    void applyState();
    void rememberState();
    void updateSummary();
    void showColumnsMenu(const QPoint &position);
    bool isEditing() const;

    const NoteIndex *m_index;
    const NoteTemplates *m_templates;
    QString m_statePath;
    std::function<bool()> m_guard;
    PanelHeader *m_header;   // enfants Qt
    QComboBox *m_types;
    QLineEdit *m_filterField;
    QPushButton *m_new;
    QTableView *m_table;
    NoteTableModel *m_model;
    NoteTableFilter *m_filter;
    QTimer *m_saveTimer;
    QJsonObject m_state;     // par type
    QString m_shown;         // type dont la présentation est appliquée
    bool m_applying = false;
};
