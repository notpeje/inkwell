#pragma once

// Couleurs d'un morceau de code hors de l'éditeur (blocs de code de l'aperçu Markdown) :
// mêmes lexers et même thème que les onglets, dans un éditeur caché créé au premier besoin.
// Une session du shell Python (« >>> ») est reconnue sans langage : seules les lignes
// tapées sont colorées, pas les résultats.

#include "editor/Theme.h"

#include <QHash>
#include <QList>

#include <memory>

class QsciLexer;
class QsciScintilla;

class CodeHighlighter
{
public:
    static constexpr int MaxCodeSize = 100'000;   // caractères ; au-delà, pas de couleurs

    struct Span {
        int start;    // en caractères (UTF-16) depuis le début du code
        int length;
        QColor color;
        bool operator==(const Span &) const = default;
    };

    CodeHighlighter();
    ~CodeHighlighter();

    void setTheme(const Theme &theme);
    // tag : langage écrit après les marques du bloc (« python », « py », « c++ »…).
    // Les passages à la couleur du texte ordinaire ne sont pas rendus.
    QList<Span> highlight(const QString &tag, const QString &code);
    // Fin d'un rendu : oublie les blocs qui n'y étaient plus.
    void endPass();

    // Identifiant de LexerFactory ; vide : inconnu.
    static QString languageForTag(const QString &tag);

private:
    QList<Span> lex(const QString &language, const QString &code);
    QList<Span> lexSession(const QString &code);

    Theme m_theme = Theme::dark();
    std::unique_ptr<QsciScintilla> m_editor;
    QHash<QString, QsciLexer *> m_lexers;     // enfants de m_editor
    QHash<QString, QList<Span>> m_cache;      // rendu précédent
    QHash<QString, QList<Span>> m_current;    // rendu en cours
};
