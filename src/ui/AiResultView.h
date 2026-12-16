#pragma once

// Page de réponse de l'IA, à droite des éditeurs (même place que les résultats de recherche
// et le graphe Git, une seule à la fois) : en-tête (titre, origine « main.cpp, lignes 12 à
// 30 », fermer), puis la réponse en Markdown, en lecture seule, sélectionnable et copiable.
// Échap : ferme la page.

#include "editor/Theme.h"

#include <QWidget>

class MarkdownBrowser;
class PanelHeader;

class AiResultView : public QWidget
{
    Q_OBJECT

public:
    explicit AiResultView(QWidget *parent = nullptr);

    void setTheme(const Theme &theme);

    // Requête partie : en-tête rempli, « En attente de l'IA… » dans la page.
    void showPending(const QString &title, const QString &origin);
    void showAnswer(const QString &markdown);
    void showError(const QString &error);

    QString title() const;
    QString origin() const;
    MarkdownBrowser *browser() const { return m_browser; }
    void focusText();

Q_SIGNALS:
    void closeRequested();

private:
    PanelHeader *m_header;   // enfants Qt
    MarkdownBrowser *m_browser;
};
