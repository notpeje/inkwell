#pragma once

// Popup de recherche floue, commune à ctrl-p (FileFinder) et ctrl-shift-p (CommandPalette),
// comme le panneau modal de Pulsar : un champ en haut de la fenêtre, centré, et la liste
// des meilleurs éléments dessous, triés par score (FuzzyMatcher), lettres trouvées en gras.
//
// Dans le champ : haut / bas / pages pour se déplacer, entrée (ou clic) pour choisir,
// échap pour fermer. La popup se ferme aussi quand le focus part ailleurs ; le focus revient
// au widget qui l'avait (l'éditeur) quand on la ferme ou qu'on choisit.
//
// Créée à la première utilisation (rien au démarrage), enfant de la fenêtre.
// Les classes dérivées fournissent les éléments (setItems), peuvent remplacer le tri
// (filter) et agissent sur l'élément choisi (accept).

#include <QList>
#include <QPointer>
#include <QString>
#include <QWidget>

class QLabel;
class QLineEdit;
class QListView;
class QStandardItemModel;

class FuzzyPopup : public QWidget
{
    Q_OBJECT

public:
    struct Item
    {
        QString text;       // ligne principale
        QString detail;     // à la suite, estompé (chemin, identifiant) ; peut être vide
        QString shortcut;   // à droite ; peut être vide
    };

    struct Row
    {
        int item = -1;
        double score = 0.0;
        QList<int> textMatches;
        QList<int> detailMatches;
    };

    static constexpr int MaxRows = 100;      // lignes affichées au plus
    static constexpr int VisibleRows = 10;   // hauteur de la liste, en lignes

    explicit FuzzyPopup(QWidget *window);
    ~FuzzyPopup() override;

    // Affiche la popup, champ vidé, focus dans le champ.
    void popup();
    // Ferme la popup ; le focus revient au widget qui l'avait avant.
    void dismiss();
    bool isOpen() const { return !isHidden(); }

    QLineEdit *field() const { return m_field; }
    QListView *list() const { return m_list; }
    QList<Item> items() const { return m_items; }
    // Lignes affichées et élément de la ligne sélectionnée (-1 : aucune).
    int rowCount() const;
    int currentItem() const;
    // Texte principal d'une ligne affichée.
    QString rowText(int row) const;
    // Message sous la liste (« Indexation du projet… ») ; vide : masqué.
    void setStatus(const QString &text);
    QString status() const;

    // Choisit la ligne sélectionnée (comme entrée).
    void acceptCurrent();

protected:
    // Remplace les éléments et recalcule la liste pour le motif en cours.
    void setItems(const QList<Item> &items);
    // Lignes pour un motif. Par défaut : score du texte ou du détail (le meilleur des deux),
    // motif vide = éléments dans l'ordre donné.
    virtual QList<Row> filter(const QString &query) const;
    // L'élément choisi (la popup est déjà fermée).
    virtual void accept(int item) = 0;
    // Garde les MaxRows meilleures lignes : score décroissant, puis texte le plus court,
    // puis ordre des éléments.
    void keepBest(QList<Row> *rows) const;

    bool eventFilter(QObject *watched, QEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void changeEvent(QEvent *event) override;
    // Cadre arrondi et ombre ; l'ombre est dans le widget (marge Shadow).
    void paintEvent(QPaintEvent *event) override;

private:
    static constexpr int Shadow = 14;

    void applyColors();
    void refilter();
    void moveSelection(int delta, bool wrap);
    void place();

    QList<Item> m_items;
    QLineEdit *m_field;
    QListView *m_list;
    QStandardItemModel *m_model;
    QLabel *m_status;
    bool m_coloring = false;   // applyColors en cours
    QPointer<QWidget> m_previousFocus;
};
