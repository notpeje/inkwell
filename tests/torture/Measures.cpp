#include "Measures.h"

#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QTimer>

#include <algorithm>
#include <cstdio>
#include <malloc.h>
#include <sys/resource.h>
#include <unistd.h>

namespace {

double quantile(const std::vector<double> &sorted, double q)
{
    return sorted.at(static_cast<size_t>(q * static_cast<double>(sorted.size() - 1)));
}

double median(std::vector<double> values)
{
    std::sort(values.begin(), values.end());
    return quantile(values, 0.5);
}

} // namespace

Measures &Measures::instance()
{
    static Measures measures;
    return measures;
}

double Measures::now()
{
    static const QElapsedTimer clock = [] {
        QElapsedTimer t;
        t.start();
        return t;
    }();
    return static_cast<double>(clock.nsecsElapsed()) / 1e6;
}

double Measures::residentMb()
{
    QFile file(QStringLiteral("/proc/self/statm"));
    if (!file.open(QIODevice::ReadOnly))
        return 0;
    return file.readAll().split(' ').value(1).toDouble() * static_cast<double>(sysconf(_SC_PAGESIZE)) / 1048576.0;
}

double Measures::heapMb()
{
    const auto info = mallinfo2();
    return static_cast<double>(info.uordblks + info.hblkhd) / 1048576.0;
}

double Measures::cpuSeconds()
{
    rusage usage{};
    getrusage(RUSAGE_SELF, &usage);
    return static_cast<double>(usage.ru_utime.tv_sec + usage.ru_stime.tv_sec)
           + static_cast<double>(usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) / 1e6;
}

void Measures::act(const QString &label, const std::function<void()> &action)
{
    m_label = label;
    const double start = now();
    action();
    // Comme la boucle principale : onglets fermés détruits tout de suite, pas au prochain repos.
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QCoreApplication::processEvents();
    QCoreApplication::processEvents();   // le redessin demandé par le premier tour
    m_durations[label].push_back(now() - start);
}

bool Measures::until(const QString &label, const std::function<bool()> &condition, int timeout)
{
    m_label = label;
    const double start = now();
    while (!condition()) {
        if (now() - start > timeout) {
            fail(QStringLiteral("délai dépassé : ") + label);
            return false;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents | QEventLoop::WaitForMoreEvents, 20);
    }
    m_durations[label].push_back(now() - start);
    return true;
}

void Measures::rest(int ms)
{
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
}

void Measures::sample(const QString &tag, const QObject *window)
{
    const double time = now();
    const double cpu = cpuSeconds();
    std::printf("MES %-14s %5.0f s  rss %4.0f Mo  tas %4.0f Mo  objets %5lld  processeur %3.0f %%\n", qPrintable(tag),
                time / 1000, residentMb(), heapMb(), static_cast<long long>(window->findChildren<QObject *>().size()),
                100 * (cpu - m_sampleCpu) / std::max(0.001, (time - m_sampleTime) / 1000));
    m_sampleTime = time;
    m_sampleCpu = cpu;
}

void Measures::addStall(double ms, const QString &source)
{
    Stall &stall = m_stalls[m_label + QStringLiteral(" | ") + source];
    ++stall.count;
    stall.longest = std::max(stall.longest, ms);
}

void Measures::fail(const QString &problem)
{
    if (!m_problems.contains(problem))
        m_problems << problem;
}

void Measures::require(bool ok, const QString &problem)
{
    if (!ok)
        fail(problem);
}

void Measures::requireP99(const QString &label, double limit)
{
    const auto it = m_durations.find(label);
    if (it == m_durations.end())
        return;
    std::vector<double> sorted = it->second;
    std::sort(sorted.begin(), sorted.end());
    const double value = quantile(sorted, 0.99);
    require(value <= limit, QStringLiteral("%1 : 99 % sous %2 ms, limite %3").arg(label).arg(value, 0, 'f', 0).arg(limit));
}

int Measures::report()
{
    // début, fin : médianes du premier et du dernier quart, pour voir un ralentissement.
    std::printf("\n%-34s %7s %8s %8s %8s %8s %8s\n", "action (ms)", "fois", "médiane", "99 %", "pire", "début", "fin");
    for (const auto &[label, values] : m_durations) {
        std::vector<double> sorted = values;
        std::sort(sorted.begin(), sorted.end());
        const auto quarter = static_cast<std::ptrdiff_t>(std::max<size_t>(1, values.size() / 4));
        std::printf("%-34s %7zu %8.1f %8.1f %8.1f %8.1f %8.1f\n", qPrintable(label), values.size(), quantile(sorted, 0.5),
                    quantile(sorted, 0.99), sorted.back(), median({values.begin(), values.begin() + quarter}),
                    median({values.end() - quarter, values.end()}));
    }
    std::vector<std::pair<double, QString>> stalls;
    for (const auto &[source, stall] : m_stalls)
        stalls.emplace_back(stall.longest, QStringLiteral("%1 x  %2").arg(stall.count, 5).arg(source));
    std::sort(stalls.rbegin(), stalls.rend());
    std::printf("\nBlocages de plus de %.0f ms :%s\n", TimedApplication::StallLimit, stalls.empty() ? " aucun" : "");
    for (const auto &[longest, text] : stalls)
        std::printf("  %6.0f ms  %s\n", longest, qPrintable(text));
    for (const QString &problem : std::as_const(m_problems))
        std::printf("PROBLÈME %s\n", qPrintable(problem));
    std::printf("VERDICT %s\n", m_problems.isEmpty() ? "bon" : "à voir");
    return m_problems.isEmpty() ? 0 : 1;
}

bool TimedApplication::notify(QObject *receiver, QEvent *event)
{
    if (m_inside)
        return QApplication::notify(receiver, event);
    // Lu avant : l'événement peut détruire son destinataire.
    const char *name = receiver->metaObject()->className();
    const char *parent = receiver->parent() ? receiver->parent()->metaObject()->className() : "";
    const int type = event->type();
    m_inside = true;
    const double start = Measures::now();
    const bool result = QApplication::notify(receiver, event);
    const double duration = Measures::now() - start;
    m_inside = false;
    if (duration > StallLimit)
        Measures::instance().addStall(duration, QStringLiteral("%1 > %2, événement %3")
                                                    .arg(QLatin1String(parent), QLatin1String(name)).arg(type));
    return result;
}
