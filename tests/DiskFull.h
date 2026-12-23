#pragma once

// Disque plein simulé : plus aucun fichier ne dépasse cette taille tant que l'objet vit.
// Comme sur un vrai disque plein, la dernière écriture n'est faite qu'en partie.

#include <csignal>
#include <sys/resource.h>

class DiskFull
{
public:
    explicit DiskFull(rlim_t bytes)
    {
        m_handler = std::signal(SIGXFSZ, SIG_IGN);
        getrlimit(RLIMIT_FSIZE, &m_old);
        const rlimit small{bytes, m_old.rlim_max};
        setrlimit(RLIMIT_FSIZE, &small);
    }
    ~DiskFull()
    {
        setrlimit(RLIMIT_FSIZE, &m_old);
        std::signal(SIGXFSZ, m_handler);
    }
    DiskFull(const DiskFull &) = delete;
    DiskFull &operator=(const DiskFull &) = delete;

private:
    rlimit m_old{};
    void (*m_handler)(int) = SIG_DFL;
};
