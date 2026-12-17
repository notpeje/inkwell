#pragma once

// Mesures du banc de torture : durée de chaque action jusqu'à l'écran à jour, blocages de
// l'interface, mémoire, processeur, et verdict selon des seuils.

#include <QApplication>
#include <QString>

#include <functional>
#include <map>
#include <vector>

class Measures
{
public:
    static Measures &instance();

    static double now();   // ms depuis le lancement
    static double residentMb();
    static double heapMb();       // allocations vivantes : monte seulement si quelque chose est gardé
    static double cpuSeconds();   // ce processus

    // Lance l'action, attend le redessin, retient la durée.
    void act(const QString &label, const std::function<void()> &action);
    // Attend une condition en laissant vivre l'interface ; faux (et problème noté) si trop long.
    bool until(const QString &label, const std::function<bool()> &condition, int timeout = 30000);
    // Laisse tourner la boucle d'événements, sans la charger.
    void rest(int ms);

    // Ligne « mémoire, processeur depuis la ligne précédente ».
    void sample(const QString &tag, const QObject *window);
    void addStall(double ms, const QString &source);
    // Problème : le verdict sera mauvais.
    void fail(const QString &problem);
    // 99 % des mesures de cette action sous limit ms, si elle a été mesurée.
    void requireP99(const QString &label, double limit);
    void require(bool ok, const QString &problem);

    int report();   // code de sortie : 0 si aucun problème

private:
    struct Stall
    {
        int count = 0;
        double longest = 0;
    };
    std::map<QString, std::vector<double>> m_durations;
    std::map<QString, Stall> m_stalls;
    QStringList m_problems;
    QString m_label;
    double m_sampleTime = 0;
    double m_sampleCpu = 0;
};

// Application qui chronomètre chaque événement : au-delà de StallLimit, l'utilisateur le voit.
class TimedApplication : public QApplication
{
public:
    static constexpr double StallLimit = 50;   // ms
    using QApplication::QApplication;
    bool notify(QObject *receiver, QEvent *event) override;

private:
    bool m_inside = false;
};
