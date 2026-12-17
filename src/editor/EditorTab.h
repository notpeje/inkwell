#pragma once

// Un éditeur par fichier : chargement, enregistrement atomique (QSaveFile), état modifié.
// Un onglet sans chemin est un fichier « sans titre », à enregistrer sous un nom.

#include "config/EditorSettings.h"
#include "editor/LineOps.h"
#include "editor/TextEncoding.h"
#include "editor/Theme.h"
#include "git/LineDiff.h"
#include "lint/LintProblem.h"

#include <Qsci/qsciscintilla.h>

#include <QKeySequence>
#include <QList>
#include <QPointer>

#include <memory>
#include <optional>
#include <utility>

class Autocomplete;
class QAction;
class QMenu;
class MultiCursor;
class SnippetLibrary;
class SnippetSession;

class EditorTab : public QsciScintilla
{
    Q_OBJECT

public:
    // État du fichier sur le disque par rapport à l'éditeur (surveillance, étape 9).
    enum class DiskState {
        Synced,    // rien à signaler
        Changed,   // modifié sur le disque alors que l'éditeur a des modifications
        Removed,   // supprimé ou renommé sur le disque
    };

    explicit EditorTab(QWidget *parent = nullptr);
    ~EditorTab() override;

    // Charge un fichier (UTF-8, Latin-1 ou Windows-1252). Un fichier absent donne un éditeur vide associé à ce
    // chemin : il sera créé au premier enregistrement. En cas d'échec, rien ne change.
    bool load(const QString &path, QString *error = nullptr);
    // Relit le fichier depuis le disque, en une action annulable : curseur et défilement
    // gardés au mieux, état « non modifié » ensuite. Échoue si le fichier est illisible.
    bool reload(QString *error = nullptr);
    // Enregistre sous le chemin courant (échoue si l'onglet est sans titre).
    bool save(QString *error = nullptr);
    // Enregistre sous un nouveau chemin, qui devient le chemin de l'onglet.
    bool saveAs(const QString &path, QString *error = nullptr);

    // Le fichier a été renommé sur le disque : l'onglet suit, texte et état inchangés.
    void relocate(const QString &path);

    // Texte couvert par une autre vue (dessin du cahier) : ni commandes d'édition, ni mots
    // proposés aux autres onglets.
    void setTextHidden(bool hidden);
    bool isTextHidden() const { return m_textHidden; }

    QString filePath() const { return m_filePath; }
    bool isUntitled() const { return m_filePath.isEmpty(); }
    // Nom affiché dans l'onglet : nom du fichier, ou « sans titre ».
    QString displayName() const;

    // Fins de ligne de tout le document converties (une seule action annulable) ; les
    // nouvelles lignes suivent. Comme line-ending-selector de Pulsar.
    void setLineEndings(EolMode mode);

    // Curseur sur cette ligne et cette colonne (depuis 0, bornées), bloc déplié, ligne vue.
    void goTo(int line, int column = 0);

    // Texte entre deux positions de Scintilla (octets), sans copier tout le document.
    QString readRange(long from, long to) const;

    // Plus longue ligne (octets) au-delà de laquelle le cache de mesures grandit.
    static constexpr int LongLine = 10000;
    static constexpr int MaxMeasuredSegments = 1 << 18;

    // Problèmes du linter : soulignés, message au survol. Positions en octets, justes au
    // moment de l'analyse (les soulignés suivent ensuite le texte, la suivante corrige).
    struct LocatedProblem
    {
        long start = 0;
        long end = 0;
        LintProblem problem;
    };
    // Indicateurs Scintilla, un par gravité (TextSearch::Indicator : 12).
    static constexpr int ProblemIndicator = 13;
    void setProblems(const QList<LintProblem> &problems);
    const QList<LocatedProblem> &problems() const { return m_problems; }
    // Curseur au problème suivant (step 1) ou précédent (-1), en boucle ; nullptr : aucun.
    const LintProblem *goToProblem(int step);
    // Messages sous cette position, une ligne par problème ; vide : aucun.
    QString problemTextAt(long position) const;

    // Différences avec l'index Git (GitGutter), dans la marge : ligne ajoutée, modifiée, ou
    // suivie d'une suppression.
    enum ChangeMarker { AddedMarker = 10, ModifiedMarker, DeletedMarker };
    void setChanges(const QList<LineDiff::Hunk> &hunks);
    const QList<LineDiff::Hunk> &changes() const { return m_changes; }
    // Remplace count lignes à partir de first (LineDiff::split) par lines, en une annulation.
    void replaceLines(int first, int count, const QStringList &lines);

    // Encodage lu dans le fichier, gardé à l'enregistrement ; setEncoding : celui des
    // prochains enregistrements (sans effet sur un fichier illisible, voir ci-dessous).
    TextEncoding::Id encoding() const { return m_encoding; }
    void setEncoding(TextEncoding::Id encoding);
    // Octets que save() écrirait ; nullopt : caractère absent de l'encodage (message).
    std::optional<QByteArray> encodedText(QString *error = nullptr) const;
    // Remplace tout le texte en une action annulable (copie de secours) : reste « modifié ».
    void restoreText(const QString &text, TextEncoding::Id encoding);

    // Fichier binaire ou d'encodage inconnu : octets remplacés par U+FFFD dans le texte.
    // save et saveAs refusent alors d'écraser ce fichier ; une copie sous un autre nom est
    // permise, et remet à faux.
    bool hasInvalidUtf8() const { return m_invalidUtf8; }
    // Le fichier lu commençait par un BOM UTF-8 : hors du texte, remis à l'enregistrement.
    bool hasBom() const { return m_bom; }

    DiskState diskState() const { return m_diskState; }
    void setDiskState(DiskState state);

    // Identifiant du langage (LexerFactory) ; vide pour du texte brut.
    QString language() const { return m_language; }
    // Langage choisi à la main (ctrl-shift-l, comme grammar-selector de Pulsar) : prioritaire
    // sur la détection, gardé après rechargement et « enregistrer sous », jusqu'à la fermeture
    // de l'onglet. Identifiant vide = texte brut forcé ; inconnu = ignoré.
    void forceLanguage(const QString &id);
    // Retour à la détection (nom, extension, ligne #!).
    void clearForcedLanguage();
    bool isLanguageForced() const { return m_languageForced; }

    // Réglages et thème ; réappliqués aussitôt (changement de config.json).
    void applySettings(const EditorSettings &settings, const Theme &theme);
    const EditorSettings &settings() const { return m_settings; }

    // Chemin comparable pour éviter les doublons : canonique si le fichier existe.
    static QString normalizedPath(const QString &path);

    // Multi-curseur de cet éditeur (ctrl-d, ctrl-u, échap…).
    MultiCursor *multiCursor() const { return m_multiCursor.get(); }
    // Snippet déployé (Tab / shift-Tab entre les champs) et complétion pendant la frappe.
    SnippetSession *snippetSession() const { return m_snippets.get(); }
    Autocomplete *autocomplete() const { return m_autocomplete.get(); }
    // Snippets disponibles (non propriétaire, tenue par la fenêtre) ; nullptr : aucun.
    void setSnippetLibrary(const SnippetLibrary *library) { m_library = library; }
    const SnippetLibrary *snippetLibrary() const { return m_library; }
    // Tab sans liste ni snippet en cours : déploie le snippet dont le préfixe finit au
    // curseur (un seul curseur, rien de sélectionné). false si aucun.
    bool expandSnippet();

    // Syntaxe de commentaire du langage courant (vide pour du texte brut).
    LineOps::CommentSyntax commentSyntax() const;

    // Touches prises par les commandes de la fenêtre : retirées des raccourcis internes
    // de Scintilla (ctrl-d y duplique la ligne, échap…), qui sinon les garderaient.
    // Les autres raccourcis de Scintilla reprennent leur touche d'origine.
    void setReservedKeys(const QList<QKeySequence> &keys);

    // Actions du menu du clic droit (« IA : commenter »…). Non propriétaire : actions du
    // registre de commandes.
    void setContextActions(const QList<QAction *> &actions);
    // Menu du clic droit : les actions posées seulement, sans le menu de QScintilla
    // (annuler, couper, copier… restent au clavier). Vide : pas de menu.
    std::unique_ptr<QMenu> contextMenu();

Q_SIGNALS:
    void filePathChanged(const QString &path);
    // Fichier écrit sur le disque (enregistrer, enregistrer sous).
    void saved(const QString &path);
    void diskStateChanged(EditorTab::DiskState state);
    void languageChanged(const QString &id);
    // Fins de ligne lues dans le fichier ou converties.
    void eolModeChanged();
    // encoding, hasInvalidUtf8 ou hasBom a changé (chargement, rechargement, enregistrement).
    void encodingChanged();

protected:
    // Échap pris par l'éditeur quand une liste ou un snippet est en cours.
    bool event(QEvent *event) override;
    // Tab / shift-Tab (snippets), échap, et complétion après la frappe.
    void keyPressEvent(QKeyEvent *event) override;
    // ctrl-clic : curseur ajouté (ou retiré). Le Scintilla de QScintilla 2.14 ne le fait pas.
    void mousePressEvent(QMouseEvent *event) override;
    // Clic droit : contextMenu().
    void contextMenuEvent(QContextMenuEvent *event) override;

public:
    // Taille au-delà de laquelle un fichier n'est pas ouvert.
    static constexpr qint64 MaxFileSize = 128 * 1024 * 1024;

private:
    // Faux (et message) si path n'est pas un fichier ordinaire ou dépasse MaxFileSize.
    static bool readFile(const QString &path, QByteArray *data, QString *error);
    // Décode data (BOM retiré) et note son encodage ; encodingChanged si changé.
    QString decode(const QByteArray &data);
    void setEncodingState(TextEncoding::Id encoding, bool invalidUtf8, bool bom);
    // Remplace le document en une seule modification annulable, limitée aux lignes qui changent.
    void replaceAllText(const QString &text);
    // Fin de ligne du fichier conservée pour les nouvelles lignes.
    void setEolModeFrom(const QByteArray &data);
    bool writeTo(const QString &path, QString *error);
    // Vrai (et message) si écrire dans path détruirait les octets non UTF-8 du fichier lu.
    bool wouldLoseBytes(const QString &path, QString *error) const;
    void setFilePath(const QString &path);
    // Choisit le lexer (langage forcé, sinon d'après le chemin et la première ligne), puis
    // réapplique le style.
    void updateLanguage();
    void applyStyle();
    // Chevrons dans la marge à la place des carrés et des traits de Scintilla.
    void applyFoldMarkers();
    void updateLineNumberWidth();
    // Texte inséré : cache de mesures de Scintilla agrandi si une ligne est très longue.
    void fitMeasureCache(long position, const char *text, int length);
    QFont editorFont() const;

    bool m_textHidden = false;
    QString m_filePath;
    QString m_language;
    QString m_forcedLanguage;
    bool m_languageForced = false;
    TextEncoding::Id m_encoding = TextEncoding::Id::Utf8;
    bool m_invalidUtf8 = false;
    bool m_bom = false;
    DiskState m_diskState = DiskState::Synced;
    QsciLexer *m_lexer = nullptr;   // enfant Qt de l'éditeur
    EditorSettings m_settings;
    Theme m_theme = Theme::dark();
    int m_lineNumberDigits = 0;
    long m_measuredSegments = 0;   // 0 : cache de Scintilla par défaut
    QList<LineDiff::Hunk> m_changes;
    QList<LocatedProblem> m_problems;   // dans l'ordre du texte
    std::unique_ptr<MultiCursor> m_multiCursor;
    std::unique_ptr<SnippetSession> m_snippets;
    std::unique_ptr<Autocomplete> m_autocomplete;
    const SnippetLibrary *m_library = nullptr;
    QList<std::pair<int, int>> m_defaultCommandKeys;
    QList<QPointer<QAction>> m_contextActions;   // touche, touche alternative
};
