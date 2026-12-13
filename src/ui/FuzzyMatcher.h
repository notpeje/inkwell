#pragma once

// Score flou d'un texte pour un motif, à la manière de fzy (et du fuzzy-finder de Pulsar) :
// les lettres du motif doivent apparaître dans l'ordre, pas forcément collées, sans tenir
// compte de la casse ni des accents (« selection » trouve « Sélection »). Le meilleur
// placement est choisi par programmation dynamique :
//   - bonus pour une lettre en début de mot (après « / », « _ », « - », « . », espace,
//     ou majuscule après une minuscule : « MainWindow ») et pour des lettres consécutives ;
//   - petite pénalité pour chaque caractère sauté.
// Mode chemin : une correspondance entièrement dans le nom du fichier (après le dernier
// « / ») gagne un bonus, pour que « main » préfère « src/main.cpp » à « main/x/y.cpp ».
// Les espaces du motif sont ignorés (« main cpp » = « maincpp »).

#include <QList>
#include <QString>

#include <optional>
#include <vector>

class FuzzyMatcher
{
public:
    enum class Mode { Text, Path };

    static constexpr double GapLeading = -0.005;    // caractère sauté avant la 1re lettre
    static constexpr double GapTrailing = -0.005;   // après la dernière
    static constexpr double GapInner = -0.01;       // entre deux lettres
    static constexpr double Consecutive = 1.0;
    static constexpr double BonusSlash = 0.9;
    static constexpr double BonusWord = 0.8;
    static constexpr double BonusCapital = 0.7;
    static constexpr double BonusDot = 0.6;
    static constexpr double BonusFileName = 1.0;    // mode chemin : tout dans le nom
    static constexpr int MaxLength = 1024;          // au-delà : correspondance au score minimal

    explicit FuzzyMatcher(const QString &query = {}, Mode mode = Mode::Text);

    QString query() const { return m_query; }
    bool isEmpty() const { return m_query.isEmpty(); }

    // Les lettres du motif sont-elles toutes dans le texte, dans l'ordre ?
    bool matches(const QString &text) const;
    // Score (plus grand = meilleur) ; nullopt si le texte ne correspond pas.
    // Motif vide : 0 pour tout texte.
    std::optional<double> score(const QString &text) const;
    // Positions (indices dans text) des lettres retenues par le meilleur placement,
    // pour le surlignage ; vide si pas de correspondance ou motif vide.
    QList<int> positions(const QString &text) const;

private:
    // Score sur text.mid(from), positions décalées de from si positions != nullptr.
    std::optional<double> compute(const QString &text, qsizetype from, QList<int> *positions) const;
    bool matchesFrom(const QString &text, qsizetype from) const;
    // Début du nom de fichier (après le dernier « / ») en mode chemin, sinon 0.
    qsizetype fileNameStart(const QString &text) const;

    QString m_query;   // en minuscules, sans accents ni espaces
    Mode m_mode;
    // Tampons réutilisés d'un appel à l'autre (le matcher n'est pas partagé entre fils).
    mutable std::vector<double> m_d;
    mutable std::vector<double> m_m;
    mutable std::vector<double> m_bonus;
};
