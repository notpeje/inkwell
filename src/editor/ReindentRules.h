#pragma once

// Règles de réindentation par famille de langages, internes à Reindenter.
// Chaque règle remplit ReindentText::now ; false si la structure est incertaine.

#include "editor/Reindenter.h"

// Texte en cours de réindentation. Les indentations sont en colonnes.
struct ReindentText
{
    ReindentText(const QList<Reindenter::Line> &source, const QString &language, int unit, int tabWidth);

    qsizetype size() const { return lines.size(); }
    bool isBlank(qsizetype i) const;
    // Ligne faite seulement d'un commentaire.
    bool isComment(qsizetype i) const { return !isBlank(i) && code.at(i).trimmed().isEmpty(); }
    qsizetype indentLength(qsizetype i) const;
    // Code de la ligne sans les blancs du début et de la fin.
    QByteArray trimmedCode(qsizetype i) const { return code.at(i).trimmed(); }
    // Laisse la ligne telle quelle.
    void keep(qsizetype i) { now[i] = old.at(i); touched[i] = false; }
    void set(qsizetype i, int column) { now[i] = column < 0 ? 0 : column; }
    // Colonne de la ligne i, décalée comme la ligne ref.
    int shifted(qsizetype i, qsizetype ref) const { return old.at(i) + now.at(ref) - old.at(ref); }
    // Décalée comme ref si elle est plus à droite qu'elle, sinon un niveau après elle.
    int continued(qsizetype i, qsizetype ref) const
    {
        return old.at(i) > old.at(ref) ? shifted(i, ref) : now.at(ref) + unit;
    }
    // Colonne d'un commentaire qui prolonge celui de fin de la ligne d'avant, ou -1.
    int trailingComment(qsizetype i) const;

    static int columns(const QByteArray &text, int tabWidth);

    QList<Reindenter::Line> lines;
    QString language;
    int unit;
    int tabWidth;
    QList<QByteArray> code;   // texte où chaînes = « " » et commentaires = espaces
    QList<int> old;
    QList<int> now;
    QList<bool> touched;
    QList<bool> trailing;     // commentaire qui prolonge celui de fin de la ligne d'avant
};

// Commentaires seuls sur leur ligne, placés une fois la ligne de code suivante connue.
class ReindentComments
{
public:
    explicit ReindentComments(ReindentText &text) : m_text(text) {}
    // fallback : colonne si le commentaire n'est pas aligné sur le code qui suit.
    void add(qsizetype line, int fallback);
    // Code suivant placé ; closing : il ferme un bloc, le commentaire reste dedans.
    void resolve(qsizetype codeLine, bool closing);
    void finish();

private:
    struct Pending
    {
        qsizetype line;
        int fallback;
    };
    ReindentText &m_text;
    QList<Pending> m_pending;
};

namespace ReindentRules {

bool braces(ReindentText &t);   // C, C++, Java, JavaScript, JSON, CSS
bool bash(ReindentText &t);
bool cmake(ReindentText &t);
bool markup(ReindentText &t);   // HTML, XML

// Python et YAML. levels reçoit la structure lue (entrées et sorties de blocs), à
// comparer avant et après.
bool python(ReindentText &t, QList<int> *levels);
bool yaml(ReindentText &t, QList<int> *levels);

}
