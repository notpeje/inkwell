#pragma once

// Texte Markdown rendu, en lecture seule, aux couleurs du thème : aperçu d'un fichier
// (MarkdownView) et réponse de l'IA (AiResultView). Échap demande la fermeture de la page.
//
// Le Markdown peut venir de n'importe qui : HTML brut montré tel quel, aucun lien suivi ici,
// aucun accès au réseau. Images : PNG, JPEG, GIF, WebP et BMP du dossier permis seulement
// (liens symboliques résolus) ; les autres sont remplacées par un cadre vide. Pas de SVG :
// il peut faire lire d'autres fichiers.

#include "editor/Theme.h"

#include <QTextBrowser>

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

private:
    void render();
    // Police et fond des morceaux de code.
    void styleCode();
    // Tableaux : filets, en-tête en gras ; citations estompées.
    void styleTables();
    void styleQuotes();
    QImage loadImage(const QString &path) const;

    QString m_markdown;
    QString m_baseDir;
    QString m_rootDir;
    QColor m_codeBackground = Theme::dark().background;
    QColor m_faint = Theme::dark().foreground;    // citations
    QColor m_line = Theme::dark().selection;      // filets des tableaux
    QTimer *m_resizeTimer;      // images remises à la largeur de la page
    bool m_hasImages = false;
};
