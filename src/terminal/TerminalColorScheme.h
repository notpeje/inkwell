#pragma once

// Schéma de couleurs du terminal assorti au thème de l'éditeur.
//
// QTermWidget ne connaît que ses schémas (.colorscheme, format de Konsole), mais accepte
// le chemin complet d'un fichier. Pour chaque thème, un fichier est écrit dans
// ~/.cache/inkwell/terminal/<thème>.colorscheme : fond et texte de l'éditeur, 16 couleurs
// ANSI du thème. Écrit seulement à l'ouverture du terminal (ou au changement de thème
// s'il est ouvert), et seulement si son contenu change.

#include <QByteArray>
#include <QString>

class Theme;

class TerminalColorScheme
{
public:
    // ~/.cache/inkwell/terminal (selon XDG_CACHE_HOME).
    static QString defaultDir();
    // Contenu du fichier .colorscheme pour ce thème.
    static QByteArray content(const Theme &theme);
    // Écrit (si besoin) le fichier du thème dans dir et renvoie son chemin ; vide en cas
    // d'échec (dossier non inscriptible…), message dans error.
    static QString ensureFile(const Theme &theme, const QString &dir = defaultDir(),
                              QString *error = nullptr);
};
