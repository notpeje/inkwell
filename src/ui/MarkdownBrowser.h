#pragma once

// Texte Markdown rendu, en lecture seule, aux couleurs du thème : aperçu d'un fichier
// (MarkdownView) et réponse de l'IA (AiResultView). Échap demande la fermeture de la page.
//
// Texte préparé par MarkdownSource (commentaires, ajouts de Pandoc). Fond des blocs de code,
// filet des citations et des blocs « ::: » dessinés sous le texte (paintEvent).
//
// Le Markdown peut venir de n'importe qui : HTML brut montré tel quel, aucun lien suivi ici,
// aucun accès au réseau. Images : PNG, JPEG, GIF, WebP et BMP du dossier permis seulement
// (liens symboliques résolus) ; les autres sont remplacées par un cadre vide. Pas de SVG :
// il peut faire lire d'autres fichiers.

#include "editor/CodeHighlighter.h"
#include "editor/Theme.h"

#include <QImage>
#include <QTextBrowser>

#include <functional>

class QTimer;

class MarkdownBrowser : public QTextBrowser
{
    Q_OBJECT

public:
    explicit MarkdownBrowser(QWidget *parent = nullptr);

    void setTheme(const Theme &theme);
    // baseDir : dossier du fichier (chemins relatifs) ; rootDir : dossier du projet, hors
    // duquel rien n'est lu. Vides : aucune image. Le défilement est gardé.
    void showMarkdown(const QString &markdown, const QString &baseDir = {}, const QString &rootDir = {});
    void showText(const QString &text);
    // Images d'un format que Qt ne lit pas (dessins du cahier) : path est déjà contrôlé. wanted :
    // largeur demandée, 0 sinon ; page : largeur disponible. Image nulle : laissée au lecteur.
    using ImageLoader = std::function<QImage(const QString &path, int wanted, int page)>;
    void setImageLoader(ImageLoader loader) { m_loader = std::move(loader); }

    // Fichier ordinaire du projet visé par un lien ou une image ; vide : absent ou hors du
    // projet. « /docs/a.md » part de la racine du projet, comme sur GitHub.
    static QString localFile(const QUrl &url, const QString &baseDir, const QString &rootDir);
    // Va au titre visé par « #ancre » (règle de GitHub) ; false s'il n'existe pas.
    bool scrollToHeading(const QString &anchor);

    QVariant loadResource(int type, const QUrl &name) override;

Q_SIGNALS:
    void closeRequested();

protected:
    bool event(QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    // Suite de blocs décorée ensemble : fond (code) ou filet à gauche (citation, « ::: »).
    struct Run {
        enum class Kind { Code, Quote, Div } kind;
        int first;       // numéros de blocs
        int last;
        qreal left;      // bord gauche, dans le document
    };

    void render();
    // Repères de MarkdownSource : nom du bloc « ::: » en tête, fin réduite à un espace.
    void styleDivs();
    // Espace avant les titres, listes resserrées.
    void styleSpacing();
    qreal blockLeft(const QTextBlock &block) const;
    // Police, fond et couleurs des morceaux de code.
    void styleCode();
    // Tableaux : filets, en-tête en gras ; citations estompées.
    void styleTables();
    void styleQuotes();
    // fragment : largeur demandée (MarkdownSource::imageWidth).
    QImage loadImage(const QString &path, const QString &fragment) const;

    QString m_markdown;
    QString m_baseDir;
    QString m_rootDir;
    QColor m_codeBackground = Theme::dark().background;
    QColor m_faint = Theme::dark().foreground;    // citations
    QColor m_line = Theme::dark().selection;      // filets des tableaux
    QColor m_accent = Theme::dark().foreground;   // blocs « ::: »
    CodeHighlighter m_highlighter;
    QList<Run> m_runs;
    QTimer *m_resizeTimer;      // images remises à la largeur de la page
    bool m_hasImages = false;
    ImageLoader m_loader;
};
