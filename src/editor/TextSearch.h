#pragma once

// Recherche et remplacement dans un éditeur, sur la recherche native de Scintilla
// (SCI_SEARCHINTARGET) : casse, mot entier, expressions régulières (std::regex
// ECMAScript, SCFIND_CXX11REGEX, proche des expressions de Pulsar).
//
// Positions : octets du document (UTF-8), comme Scintilla.
// Remplacement en mode regex : syntaxe de Pulsar (JavaScript) : $1…$9, $& (tout le
// texte trouvé), $$ (un dollar), et \n, \t, \\ pour saut de ligne, tabulation, barre.

#include <QList>
#include <QString>
#include <QStringList>

#include <functional>
#include <optional>

class QsciScintilla;

class TextSearch
{
public:
    // Indicateur Scintilla qui surligne les occurrences (style posé par Theme).
    static constexpr int Indicator = 12;

    struct Options
    {
        QString pattern;
        bool caseSensitive = false;
        bool wholeWord = false;
        bool regex = false;
        bool operator==(const Options &) const = default;
    };

    struct Match
    {
        long start = 0;
        long end = 0;
        bool operator==(const Match &) const = default;
    };

    // Motif vide ou expression invalide : rien à chercher. error reçoit la raison.
    static bool isValid(QsciScintilla *editor, const Options &options, QString *error = nullptr);

    // Prochaine occurrence à partir de from (vers l'avant : commençant à from ou après ;
    // vers l'arrière : finissant à from ou avant). wrap : reprend à l'autre bout ;
    // wrapped indique alors si c'est arrivé.
    static std::optional<Match> find(QsciScintilla *editor, const Options &options, long from,
                                     bool forward = true, bool wrap = true, bool *wrapped = nullptr);

    // Toutes les occurrences, dans l'ordre (au plus limit ; limit < 0 : sans limite).
    static QList<Match> findAll(QsciScintilla *editor, const Options &options, int limit = -1);

    // Remplace l'occurrence m (qui doit correspondre au motif) ; renvoie la fin du texte
    // inséré, ou -1 si m n'est plus une occurrence.
    static long replace(QsciScintilla *editor, const Options &options, const Match &m,
                        const QString &replacement);
    // Remplace toutes les occurrences, en une seule action d'annulation. Renvoie le nombre.
    static int replaceAll(QsciScintilla *editor, const Options &options, const QString &replacement);

    // Remplacement à la Pulsar ($1…$9, $&, $$, \n, \t, \\) ; group(n) donne le groupe n
    // (0 : tout le texte trouvé). Sans éditeur : sert aussi à la recherche dans les fichiers.
    static QString expand(const QString &replacement, const std::function<QString(int)> &group);
    // Groupes d'une occurrence : [0] le texte trouvé, puis $1…$9 en mode regex.
    static QStringList captures(QsciScintilla *editor, const Options &options, const Match &m);

    // Texte de remplacement pour l'occurrence venant d'être trouvée par Scintilla
    // (groupes lus par SCI_GETTAG) ; texte tel quel hors regex.
    static QString expandReplacement(QsciScintilla *editor, const Options &options, const QString &replacement);

private:
    // Cherche entre start et end (start > end : vers l'arrière) ; -1 si rien, -2 si regex invalide.
    static long searchIn(QsciScintilla *editor, const Options &options, long start, long end, long *matchEnd);
    // Dernière occurrence finissant à limit ou avant.
    static long searchBackward(QsciScintilla *editor, const Options &options, long limit, long *matchEnd);
};
