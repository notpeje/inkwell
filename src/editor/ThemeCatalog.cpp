#include "editor/ThemeCatalog.h"

#include <QObject>
#include <QColor>

#include <algorithm>
#include <cstring>
#include <iterator>

namespace {

// Couleurs d'un thème, en 0xRRGGBB. Les marges et le pliage prennent le fond de l'éditeur.
struct Spec
{
    const char *id;
    const char *name;
    const char *url;
    bool dark;
    QRgb background, foreground, caret, selection, currentLine, marginForeground;
    QRgb braceMatch, braceBad, guides, whitespace, findMatch;
    QRgb windowBackground, panelBackground, highlight;
    QRgb gitAdded, gitModified, gitConflict, gitIgnored;
    QRgb comment, keyword, string, number, operatorColor, preprocessor, definition, error;
    // Couleurs ANSI du terminal : noir, rouge, vert, jaune, bleu, magenta, cyan, blanc,
    // puis leurs versions vives (palette « terminal » publiée avec chaque thème).
    QRgb ansi[16];
};

// Ordre de la liste de config.json : les deux thèmes d'origine, ceux d'Inkwell, les sombres,
// les clairs.
const Spec specs[] = {
    {
        // Tons du thème « One Dark » d'Atom.
        .id = "dark", .name = "One Dark", .url = "https://github.com/atom/one-dark-syntax",
        .dark = true,
        .background = 0x282c34, .foreground = 0xabb2bf, .caret = 0x528bff,
        .selection = 0x3e4451, .currentLine = 0x2f333d, .marginForeground = 0x636d83,
        .braceMatch = 0x515a6b, .braceBad = 0xe06c75, .guides = 0x3b4048,
        .whitespace = 0x4b5263, .findMatch = 0xe5c07b,
        .windowBackground = 0x21252b, .panelBackground = 0x21252b, .highlight = 0x2c518f,
        .gitAdded = 0x73c990, .gitModified = 0xe2c08d, .gitConflict = 0xe06c75, .gitIgnored = 0x5c6370,
        .comment = 0x5c6370, .keyword = 0xc678dd, .string = 0x98c379, .number = 0xd19a66,
        .operatorColor = 0x56b6c2, .preprocessor = 0xe5c07b, .definition = 0x61afef, .error = 0xe06c75,
        .ansi = {0x282c34, 0xe06c75, 0x98c379, 0xe5c07b, 0x61afef, 0xc678dd, 0x56b6c2, 0xabb2bf,
                 0x5c6370, 0xe06c75, 0x98c379, 0xe5c07b, 0x61afef, 0xc678dd, 0x56b6c2, 0xffffff},
    },
    {
        // Tons du thème « One Light » d'Atom.
        .id = "light", .name = "One Light", .url = "https://github.com/atom/one-light-syntax",
        .dark = false,
        .background = 0xfafafa, .foreground = 0x383a42, .caret = 0x526fff,
        .selection = 0xe5e5e6, .currentLine = 0xf0f0f1, .marginForeground = 0x9d9d9f,
        .braceMatch = 0xd0d0d4, .braceBad = 0xe45649, .guides = 0xe6e6e8,
        .whitespace = 0xc8c8cc, .findMatch = 0xc18401,
        .windowBackground = 0xeaeaeb, .panelBackground = 0xf0f0f1, .highlight = 0xc6d6f7,
        .gitAdded = 0x2db448, .gitModified = 0xc18401, .gitConflict = 0xe45649, .gitIgnored = 0xa0a1a7,
        .comment = 0xa0a1a7, .keyword = 0xa626a4, .string = 0x50a14f, .number = 0x986801,
        .operatorColor = 0x0184bc, .preprocessor = 0xc18401, .definition = 0x4078f2, .error = 0xe45649,
        .ansi = {0x383a42, 0xe45649, 0x50a14f, 0xc18401, 0x4078f2, 0xa626a4, 0x0184bc, 0xa0a1a7,
                 0x4f525e, 0xe06c75, 0x98c379, 0xe5c07b, 0x61afef, 0xc678dd, 0x56b6c2, 0xffffff},
    },
    {
        // Bleu nuit, texte neutre, mots-clés bleu encre (la goutte de l'icône).
        .id = "encre", .name = "Encre", .url = "",
        .dark = true,
        .background = 0x12151c, .foreground = 0xd5dae6, .caret = 0x8aa4ff,
        .selection = 0x2a3550, .currentLine = 0x181d28, .marginForeground = 0x56607a,
        .braceMatch = 0x3a4768, .braceBad = 0xff7a8a, .guides = 0x222838,
        .whitespace = 0x323a4e, .findMatch = 0xf2c879,
        .windowBackground = 0x0d1016, .panelBackground = 0x171b24, .highlight = 0x2c3a60,
        .gitAdded = 0x9ed9a5, .gitModified = 0xf2b482, .gitConflict = 0xff7a8a, .gitIgnored = 0x5a6478,
        .comment = 0x7a859c, .keyword = 0x8aa4ff, .string = 0x9ed9a5, .number = 0xf2b482,
        .operatorColor = 0xaab3c8, .preprocessor = 0xc3a6f5, .definition = 0x6fd6e8, .error = 0xff7a8a,
        .ansi = {0x222838, 0xff7a8a, 0x9ed9a5, 0xf2c879, 0x8aa4ff, 0xc3a6f5, 0x6fd6e8, 0xd5dae6,
                 0x5a6478, 0xff98a5, 0xb5e6bb, 0xf7d89b, 0xa9bcff, 0xd5bffa, 0x95e3f0, 0xffffff},
    },
    {
        // « Encre » en clair, sur fond ivoire.
        .id = "papier", .name = "Papier", .url = "",
        .dark = false,
        .background = 0xfaf8f4, .foreground = 0x2a3040, .caret = 0x3350c8,
        .selection = 0xd9e0f5, .currentLine = 0xf2efe8, .marginForeground = 0xa09a8e,
        .braceMatch = 0xcdd4ea, .braceBad = 0xc0303f, .guides = 0xe8e4da,
        .whitespace = 0xd2ccbe, .findMatch = 0xc98a1b,
        .windowBackground = 0xebe7de, .panelBackground = 0xf3f0e9, .highlight = 0xcdd7f4,
        .gitAdded = 0x3f7d4a, .gitModified = 0xa8681a, .gitConflict = 0xc0303f, .gitIgnored = 0xa09a8e,
        .comment = 0x716e68, .keyword = 0x3350c8, .string = 0x3b7546, .number = 0xa5561a,
        .operatorColor = 0x565e70, .preprocessor = 0x7a4bb0, .definition = 0x0f7285, .error = 0xc0303f,
        .ansi = {0x2a3040, 0xc0303f, 0x3b7546, 0x94650f, 0x3350c8, 0x7a4bb0, 0x0f7285, 0x8a867d,
                 0x6b6f7a, 0xd24a58, 0x4c8f58, 0xa8771f, 0x4b68dc, 0x9163c8, 0x1f8a9e, 0x2a3040},
    },
    {
        // Sombre et chaud : brun, terracotta, ambre.
        .id = "braise", .name = "Braise", .url = "",
        .dark = true,
        .background = 0x1f1a18, .foreground = 0xe8dcd0, .caret = 0xff9e64,
        .selection = 0x4a3830, .currentLine = 0x29221f, .marginForeground = 0x7d6c62,
        .braceMatch = 0x5c463b, .braceBad = 0xff6b5a, .guides = 0x352c28,
        .whitespace = 0x4a3e38, .findMatch = 0xffc66d,
        .windowBackground = 0x191412, .panelBackground = 0x251f1c, .highlight = 0x5a4034,
        .gitAdded = 0xb3c274, .gitModified = 0xffb454, .gitConflict = 0xff6b5a, .gitIgnored = 0x7d6c62,
        .comment = 0x94826f, .keyword = 0xe8825a, .string = 0xb3c274, .number = 0xffc66d,
        .operatorColor = 0xcdb8a6, .preprocessor = 0xd99ab0, .definition = 0xf0b074, .error = 0xff6b5a,
        .ansi = {0x352c28, 0xff6b5a, 0xb3c274, 0xffc66d, 0xe8825a, 0xd99ab0, 0x8fbfae, 0xe8dcd0,
                 0x7d6c62, 0xff8a7c, 0xc8d68e, 0xffd68f, 0xf39b76, 0xe8b3c5, 0xa9d4c5, 0xfff6ec},
    },
    {
        // Nuit violette, rose néon, turquoise, orange de coucher de soleil.
        .id = "vice", .name = "Vice", .url = "",
        .dark = true,
        .background = 0x1a1130, .foreground = 0xf4e8ff, .caret = 0xff5fb0,
        .selection = 0x4a2a6e, .currentLine = 0x231740, .marginForeground = 0x7c67a8,
        .braceMatch = 0x5d3a8a, .braceBad = 0xff4d6d, .guides = 0x2f2050,
        .whitespace = 0x46326e, .findMatch = 0xffe07a,
        .windowBackground = 0x130b24, .panelBackground = 0x211539, .highlight = 0x6a2f80,
        .gitAdded = 0x45e6c8, .gitModified = 0xffad5c, .gitConflict = 0xff4d6d, .gitIgnored = 0x7c67a8,
        .comment = 0x8f7abf, .keyword = 0xff5fb0, .string = 0xffb27a, .number = 0xffe07a,
        .operatorColor = 0x7fd8ff, .preprocessor = 0xc792ff, .definition = 0x45e6d4, .error = 0xff4d6d,
        .ansi = {0x2f2050, 0xff4d6d, 0x45e6a8, 0xffe07a, 0xff6ac1, 0xc792ff, 0x45e6d4, 0xf4e8ff,
                 0x7c67a8, 0xff7a92, 0x7cf5c6, 0xffeca6, 0xff94d4, 0xdab8ff, 0x8af5e8, 0xffffff},
    },
    {
        // Bleu d'encre franc, texte crème : fait pour le mode cahier.
        .id = "cahier", .name = "Cahier", .url = "",
        .dark = true,
        .background = 0x152a4a, .foreground = 0xf1ecdd, .caret = 0xffd479,
        .selection = 0x2f5285, .currentLine = 0x1a3256, .marginForeground = 0x6f8ab3,
        .braceMatch = 0x3f659c, .braceBad = 0xff8a8a, .guides = 0x223c63,
        .whitespace = 0x35517c, .findMatch = 0xffd479,
        .windowBackground = 0x0f203a, .panelBackground = 0x1a3154, .highlight = 0x335d9c,
        .gitAdded = 0xa8dca0, .gitModified = 0xffc08a, .gitConflict = 0xff8a8a, .gitIgnored = 0x6f8ab3,
        .comment = 0x8fa8cc, .keyword = 0x8cc0ff, .string = 0xb4dfa8, .number = 0xffc08a,
        .operatorColor = 0xbccbe4, .preprocessor = 0xd3b5f7, .definition = 0xffd479, .error = 0xff8a8a,
        .ansi = {0x223c63, 0xff8a8a, 0xa8dca0, 0xffd479, 0x8cc0ff, 0xd3b5f7, 0x86dbe0, 0xf1ecdd,
                 0x6f8ab3, 0xffa8a8, 0xc3e9bc, 0xffe2a3, 0xaed3ff, 0xe3cffb, 0xa8e8ec, 0xffffff},
    },
    {
        // Vert sapin, texte crème : fait pour les agents.
        .id = "agents", .name = "Agents", .url = "",
        .dark = true,
        .background = 0x14382f, .foreground = 0xf1ecdd, .caret = 0xffd479,
        .selection = 0x2b6353, .currentLine = 0x194238, .marginForeground = 0x6fa594,
        .braceMatch = 0x3b7a68, .braceBad = 0xff8a8a, .guides = 0x215044,
        .whitespace = 0x33685a, .findMatch = 0xffd479,
        .windowBackground = 0x0d2821, .panelBackground = 0x19433a, .highlight = 0x2f7561,
        .gitAdded = 0xa8dca0, .gitModified = 0xffc08a, .gitConflict = 0xff8a8a, .gitIgnored = 0x6fa594,
        .comment = 0x92c2b3, .keyword = 0x7fe0c0, .string = 0xb4dfa8, .number = 0xffc08a,
        .operatorColor = 0xd8d8d8, .preprocessor = 0xd3b5f7, .definition = 0xffd479, .error = 0xff8a8a,
        .ansi = {0x215044, 0xff8a8a, 0xa8dca0, 0xffd479, 0x7fe0c0, 0xd3b5f7, 0x86dbe0, 0xf1ecdd,
                 0x6fa594, 0xffa8a8, 0xc3e9bc, 0xffe2a3, 0xaed3ff, 0xe3cffb, 0xa8e8ec, 0xffffff},
    },
    {
        // Bleu nuit adouci, texte gris clair : pas de blanc pur.
        .id = "minuit", .name = "Minuit", .url = "",
        .dark = true,
        .background = 0x1b2130, .foreground = 0xd3dae3, .caret = 0x6a9fdc,
        .selection = 0x33415e, .currentLine = 0x222939, .marginForeground = 0x68728a,
        .braceMatch = 0x455578, .braceBad = 0xe06c75, .guides = 0x2c3448,
        .whitespace = 0x3c465c, .findMatch = 0xe5c07b,
        .windowBackground = 0x161b27, .panelBackground = 0x202738, .highlight = 0x35507a,
        .gitAdded = 0x98c379, .gitModified = 0xe5c07b, .gitConflict = 0xe06c75, .gitIgnored = 0x68728a,
        .comment = 0x7d8799, .keyword = 0xbd8bd0, .string = 0x98c379, .number = 0xd9a878,
        .operatorColor = 0x56b6c2, .preprocessor = 0xe5c07b, .definition = 0x6a9fdc, .error = 0xe06c75,
        .ansi = {0x2f343f, 0xe06c75, 0x98c379, 0xe5c07b, 0x6a9fdc, 0xbd8bd0, 0x56b6c2, 0xd3dae3,
                 0x747c8a, 0xef7a85, 0xa9d48a, 0xf0ce8c, 0x73aef0, 0xcda3de, 0x6fcbd6, 0xe6eaf0},
    },
    {
        // Chocolat noir, texte crème, caramel : chaud et peu contrasté.
        .id = "chocolat", .name = "Chocolat", .url = "",
        .dark = true,
        .background = 0x2a1e18, .foreground = 0xd9ccb8, .caret = 0xd0a070,
        .selection = 0x523c30, .currentLine = 0x33251e, .marginForeground = 0x857060,
        .braceMatch = 0x684c3c, .braceBad = 0xd9776a, .guides = 0x3f3027,
        .whitespace = 0x554236, .findMatch = 0xd9b36c,
        .windowBackground = 0x221812, .panelBackground = 0x30231c, .highlight = 0x65483a,
        .gitAdded = 0xa9b073, .gitModified = 0xd9b36c, .gitConflict = 0xd9776a, .gitIgnored = 0x857060,
        .comment = 0x958070, .keyword = 0xc99a72, .string = 0xa9b073, .number = 0xd9b36c,
        .operatorColor = 0xa3b09a, .preprocessor = 0xc08fa8, .definition = 0x9ab4c0, .error = 0xd9776a,
        .ansi = {0x3d2e26, 0xd9776a, 0xa9b073, 0xd9b36c, 0xc99a72, 0xc08fa8, 0xa3b09a, 0xd9ccb8,
                 0x8a7565, 0xe58e80, 0xbfc58a, 0xe6c586, 0xdbb08a, 0xd3a6bc, 0xb9c5b0, 0xf0e6d6},
    },
    {
        // Vert de forêt sombre, texte sauge pâle.
        .id = "sous-bois", .name = "Sous-bois", .url = "",
        .dark = true,
        .background = 0x18251e, .foreground = 0xcbd8c8, .caret = 0x8fc48a,
        .selection = 0x2f4a3b, .currentLine = 0x1f2e26, .marginForeground = 0x64796b,
        .braceMatch = 0x41634f, .braceBad = 0xd98078, .guides = 0x283a30,
        .whitespace = 0x3a5044, .findMatch = 0xd2c07c,
        .windowBackground = 0x121d17, .panelBackground = 0x1d2c24, .highlight = 0x355a46,
        .gitAdded = 0x8fc48a, .gitModified = 0xd2c07c, .gitConflict = 0xd98078, .gitIgnored = 0x64796b,
        .comment = 0x788f80, .keyword = 0xb89bb8, .string = 0x8fc48a, .number = 0xd2c07c,
        .operatorColor = 0x74bda0, .preprocessor = 0xd8a890, .definition = 0x7fb0b0, .error = 0xd98078,
        .ansi = {0x263a2f, 0xd98078, 0x8fc48a, 0xd2c07c, 0x7fb0b0, 0xb89bb8, 0x74bda0, 0xcbd8c8,
                 0x6f8877, 0xe59a92, 0xa8d6a2, 0xe2d396, 0x9ac6c6, 0xccb2cc, 0x92d0b7, 0xe6efe2},
    },
    {
        .id = "dracula", .name = "Dracula", .url = "https://draculatheme.com",
        .dark = true,
        .background = 0x282a36, .foreground = 0xf8f8f2, .caret = 0xf8f8f2,
        .selection = 0x44475a, .currentLine = 0x313341, .marginForeground = 0x6272a4,
        .braceMatch = 0x565b74, .braceBad = 0xff5555, .guides = 0x3b3e4f,
        .whitespace = 0x4d5066, .findMatch = 0xf1fa8c,
        .windowBackground = 0x21222c, .panelBackground = 0x21222c, .highlight = 0x4f5370,
        .gitAdded = 0x50fa7b, .gitModified = 0xffb86c, .gitConflict = 0xff5555, .gitIgnored = 0x6272a4,
        .comment = 0x6272a4, .keyword = 0xff79c6, .string = 0xf1fa8c, .number = 0xbd93f9,
        .operatorColor = 0x8be9fd, .preprocessor = 0xffb86c, .definition = 0x50fa7b, .error = 0xff5555,
        .ansi = {0x21222c, 0xff5555, 0x50fa7b, 0xf1fa8c, 0xbd93f9, 0xff79c6, 0x8be9fd, 0xf8f8f2,
                 0x6272a4, 0xff6e6e, 0x69ff94, 0xffffa5, 0xd6acff, 0xff92df, 0xa4ffff, 0xffffff},
    },
    {
        // Monokai d'origine (TextMate, Wimer Hazenberg).
        .id = "monokai", .name = "Monokai", .url = "https://github.com/ku1ik/vim-monokai",
        .dark = true,
        .background = 0x272822, .foreground = 0xf8f8f2, .caret = 0xf8f8f0,
        .selection = 0x49483e, .currentLine = 0x3e3d32, .marginForeground = 0x90908a,
        .braceMatch = 0x575649, .braceBad = 0xf92672, .guides = 0x3b3a32,
        .whitespace = 0x464741, .findMatch = 0xe6db74,
        .windowBackground = 0x1e1f1c, .panelBackground = 0x1e1f1c, .highlight = 0x49483e,
        .gitAdded = 0xa6e22e, .gitModified = 0xe6db74, .gitConflict = 0xf92672, .gitIgnored = 0x75715e,
        .comment = 0x75715e, .keyword = 0xf92672, .string = 0xe6db74, .number = 0xae81ff,
        .operatorColor = 0xf92672, .preprocessor = 0xfd971f, .definition = 0xa6e22e, .error = 0xf92672,
        .ansi = {0x272822, 0xf92672, 0xa6e22e, 0xf4bf75, 0x66d9ef, 0xae81ff, 0xa1efe4, 0xf8f8f2,
                 0x75715e, 0xf92672, 0xa6e22e, 0xf4bf75, 0x66d9ef, 0xae81ff, 0xa1efe4, 0xf9f8f5},
    },
    {
        .id = "nord", .name = "Nord", .url = "https://www.nordtheme.com",
        .dark = true,
        .background = 0x2e3440, .foreground = 0xd8dee9, .caret = 0xd8dee9,
        .selection = 0x434c5e, .currentLine = 0x3b4252, .marginForeground = 0x616e88,
        .braceMatch = 0x4c566a, .braceBad = 0xbf616a, .guides = 0x434c5e,
        .whitespace = 0x4c566a, .findMatch = 0x88c0d0,
        .windowBackground = 0x242933, .panelBackground = 0x242933, .highlight = 0x4c566a,
        .gitAdded = 0xa3be8c, .gitModified = 0xebcb8b, .gitConflict = 0xbf616a, .gitIgnored = 0x616e88,
        .comment = 0x616e88, .keyword = 0x81a1c1, .string = 0xa3be8c, .number = 0xb48ead,
        .operatorColor = 0x81a1c1, .preprocessor = 0xd08770, .definition = 0x88c0d0, .error = 0xbf616a,
        .ansi = {0x3b4252, 0xbf616a, 0xa3be8c, 0xebcb8b, 0x81a1c1, 0xb48ead, 0x88c0d0, 0xe5e9f0,
                 0x4c566a, 0xbf616a, 0xa3be8c, 0xebcb8b, 0x81a1c1, 0xb48ead, 0x8fbcbb, 0xeceff4},
    },
    {
        .id = "gruvbox-dark", .name = "Gruvbox Dark", .url = "https://github.com/morhetz/gruvbox",
        .dark = true,
        .background = 0x282828, .foreground = 0xebdbb2, .caret = 0xebdbb2,
        .selection = 0x504945, .currentLine = 0x32302f, .marginForeground = 0x7c6f64,
        .braceMatch = 0x665c54, .braceBad = 0xfb4934, .guides = 0x3c3836,
        .whitespace = 0x665c54, .findMatch = 0xfabd2f,
        .windowBackground = 0x1d2021, .panelBackground = 0x1d2021, .highlight = 0x665c54,
        .gitAdded = 0xb8bb26, .gitModified = 0xfabd2f, .gitConflict = 0xfb4934, .gitIgnored = 0x7c6f64,
        .comment = 0x928374, .keyword = 0xfb4934, .string = 0xb8bb26, .number = 0xd3869b,
        .operatorColor = 0xfe8019, .preprocessor = 0x8ec07c, .definition = 0x83a598, .error = 0xfb4934,
        .ansi = {0x282828, 0xcc241d, 0x98971a, 0xd79921, 0x458588, 0xb16286, 0x689d6a, 0xa89984,
                 0x928374, 0xfb4934, 0xb8bb26, 0xfabd2f, 0x83a598, 0xd3869b, 0x8ec07c, 0xebdbb2},
    },
    {
        .id = "solarized-dark", .name = "Solarized Dark", .url = "https://ethanschoonover.com/solarized/",
        .dark = true,
        .background = 0x002b36, .foreground = 0x839496, .caret = 0x93a1a1,
        .selection = 0x274642, .currentLine = 0x073642, .marginForeground = 0x586e75,
        .braceMatch = 0x2b4f57, .braceBad = 0xdc322f, .guides = 0x0a3d4a,
        .whitespace = 0x284b54, .findMatch = 0xb58900,
        .windowBackground = 0x00212b, .panelBackground = 0x00212b, .highlight = 0x2a5560,
        .gitAdded = 0x859900, .gitModified = 0xb58900, .gitConflict = 0xdc322f, .gitIgnored = 0x586e75,
        .comment = 0x586e75, .keyword = 0x859900, .string = 0x2aa198, .number = 0xd33682,
        .operatorColor = 0x859900, .preprocessor = 0xcb4b16, .definition = 0x268bd2, .error = 0xdc322f,
        .ansi = {0x073642, 0xdc322f, 0x859900, 0xb58900, 0x268bd2, 0xd33682, 0x2aa198, 0xeee8d5,
                 0x002b36, 0xcb4b16, 0x586e75, 0x657b83, 0x839496, 0x6c71c4, 0x93a1a1, 0xfdf6e3},
    },
    {
        .id = "tokyo-night", .name = "Tokyo Night", .url = "https://github.com/tokyo-night/tokyo-night-vscode-theme",
        .dark = true,
        .background = 0x1a1b26, .foreground = 0xa9b1d6, .caret = 0xc0caf5,
        .selection = 0x283457, .currentLine = 0x1e202e, .marginForeground = 0x565f89,
        .braceMatch = 0x3b4261, .braceBad = 0xf7768e, .guides = 0x292e42,
        .whitespace = 0x363b54, .findMatch = 0xe0af68,
        .windowBackground = 0x16161e, .panelBackground = 0x16161e, .highlight = 0x2e3c64,
        .gitAdded = 0x9ece6a, .gitModified = 0xe0af68, .gitConflict = 0xf7768e, .gitIgnored = 0x565f89,
        .comment = 0x565f89, .keyword = 0xbb9af7, .string = 0x9ece6a, .number = 0xff9e64,
        .operatorColor = 0x89ddff, .preprocessor = 0x7dcfff, .definition = 0x7aa2f7, .error = 0xf7768e,
        .ansi = {0x15161e, 0xf7768e, 0x9ece6a, 0xe0af68, 0x7aa2f7, 0xbb9af7, 0x7dcfff, 0xa9b1d6,
                 0x414868, 0xf7768e, 0x9ece6a, 0xe0af68, 0x7aa2f7, 0xbb9af7, 0x7dcfff, 0xc0caf5},
    },
    {
        // Couleurs de Primer (thème « GitHub Light Default »).
        .id = "github-light", .name = "GitHub Light", .url = "https://github.com/primer/github-vscode-theme",
        .dark = false,
        .background = 0xffffff, .foreground = 0x24292f, .caret = 0x0969da,
        .selection = 0xcde1f8, .currentLine = 0xf6f8fa, .marginForeground = 0x8c959f,
        .braceMatch = 0xd0d7de, .braceBad = 0xcf222e, .guides = 0xeaeef2,
        .whitespace = 0xd0d7de, .findMatch = 0xbf8700,
        .windowBackground = 0xeaeef2, .panelBackground = 0xf6f8fa, .highlight = 0xb6e3ff,
        .gitAdded = 0x1a7f37, .gitModified = 0x9a6700, .gitConflict = 0xcf222e, .gitIgnored = 0x8c959f,
        .comment = 0x6e7781, .keyword = 0xcf222e, .string = 0x0a3069, .number = 0x0550ae,
        .operatorColor = 0xcf222e, .preprocessor = 0x953800, .definition = 0x8250df, .error = 0x82071e,
        .ansi = {0x24292f, 0xcf222e, 0x116329, 0x4d2d00, 0x0969da, 0x8250df, 0x1b7c83, 0x6e7781,
                 0x57606a, 0xa40e26, 0x1a7f37, 0x633c01, 0x218bff, 0xa475f9, 0x3192aa, 0x8c959f},
    },
    {
        .id = "gruvbox-light", .name = "Gruvbox Light", .url = "https://github.com/morhetz/gruvbox",
        .dark = false,
        .background = 0xfbf1c7, .foreground = 0x3c3836, .caret = 0x3c3836,
        .selection = 0xebdbb2, .currentLine = 0xf2e5bc, .marginForeground = 0xa89984,
        .braceMatch = 0xd5c4a1, .braceBad = 0x9d0006, .guides = 0xebdbb2,
        .whitespace = 0xd5c4a1, .findMatch = 0xb57614,
        .windowBackground = 0xebdbb2, .panelBackground = 0xf2e5bc, .highlight = 0xd5c4a1,
        .gitAdded = 0x79740e, .gitModified = 0xb57614, .gitConflict = 0x9d0006, .gitIgnored = 0xa89984,
        .comment = 0x928374, .keyword = 0x9d0006, .string = 0x79740e, .number = 0x8f3f71,
        .operatorColor = 0xaf3a03, .preprocessor = 0x427b58, .definition = 0x076678, .error = 0x9d0006,
        .ansi = {0xfbf1c7, 0xcc241d, 0x98971a, 0xd79921, 0x458588, 0xb16286, 0x689d6a, 0x7c6f64,
                 0x928374, 0x9d0006, 0x79740e, 0xb57614, 0x076678, 0x8f3f71, 0x427b58, 0x3c3836},
    },
    {
        // Texte en base01 (et non base00) : contraste suffisant sur le fond base3.
        .id = "solarized-light", .name = "Solarized Light", .url = "https://ethanschoonover.com/solarized/",
        .dark = false,
        .background = 0xfdf6e3, .foreground = 0x586e75, .caret = 0x586e75,
        .selection = 0xddd6c1, .currentLine = 0xeee8d5, .marginForeground = 0x93a1a1,
        .braceMatch = 0xcfc8b2, .braceBad = 0xdc322f, .guides = 0xeee8d5,
        .whitespace = 0xd3cbb7, .findMatch = 0xb58900,
        .windowBackground = 0xeee8d5, .panelBackground = 0xf5efdc, .highlight = 0xd3cbb7,
        .gitAdded = 0x859900, .gitModified = 0xb58900, .gitConflict = 0xdc322f, .gitIgnored = 0x93a1a1,
        .comment = 0x93a1a1, .keyword = 0x859900, .string = 0x2aa198, .number = 0xd33682,
        .operatorColor = 0x859900, .preprocessor = 0xcb4b16, .definition = 0x268bd2, .error = 0xdc322f,
        .ansi = {0x073642, 0xdc322f, 0x859900, 0xb58900, 0x268bd2, 0xd33682, 0x2aa198, 0xeee8d5,
                 0x002b36, 0xcb4b16, 0x586e75, 0x657b83, 0x839496, 0x6c71c4, 0x93a1a1, 0xfdf6e3},
    },
};

const Spec *find(const QString &id)
{
    const auto it = std::find_if(std::begin(specs), std::end(specs),
                                 [&id](const Spec &s) { return id == QLatin1String(s.id); });
    return it == std::end(specs) ? nullptr : it;
}

Theme build(const Spec &s)
{
    auto c = [](QRgb rgb) { return QColor::fromRgb(rgb); };
    Theme t;
    t.name = QLatin1String(s.id);
    t.displayName = QLatin1String(s.name);
    t.url = QLatin1String(s.url);
    t.isDark = s.dark;
    t.background = c(s.background);
    t.foreground = c(s.foreground);
    t.caret = c(s.caret);
    t.selection = c(s.selection);
    t.currentLine = c(s.currentLine);
    t.marginBackground = t.background;
    t.marginForeground = c(s.marginForeground);
    t.foldMargin = t.background;
    t.braceMatch = c(s.braceMatch);
    t.braceBad = c(s.braceBad);
    t.guides = c(s.guides);
    t.whitespace = c(s.whitespace);
    t.findMatch = c(s.findMatch);
    t.windowBackground = c(s.windowBackground);
    t.panelBackground = c(s.panelBackground);
    t.highlight = c(s.highlight);
    t.gitAdded = c(s.gitAdded);
    t.gitModified = c(s.gitModified);
    t.gitConflict = c(s.gitConflict);
    t.gitIgnored = c(s.gitIgnored);
    t.comment = c(s.comment);
    t.keyword = c(s.keyword);
    t.string = c(s.string);
    t.number = c(s.number);
    t.operatorColor = c(s.operatorColor);
    t.preprocessor = c(s.preprocessor);
    t.definition = c(s.definition);
    t.error = c(s.error);
    for (int i = 0; i < 16; ++i)
        t.ansi[i] = c(s.ansi[i]);
    return t;
}

} // namespace

QStringList ThemeCatalog::ids()
{
    QStringList list;
    for (const Spec &s : specs)
        list << QLatin1String(s.id);
    return list;
}

bool ThemeCatalog::contains(const QString &id)
{
    return find(id) != nullptr;
}

QString ThemeCatalog::defaultId()
{
    return QStringLiteral("minuit");   // choix de l'utilisateur
}

Theme ThemeCatalog::byId(const QString &id)
{
    const Spec *s = find(id);
    return build(s ? *s : *find(defaultId()));
}

QByteArray ThemeCatalog::configHelp()
{
    // Colonnes alignées : identifiant, nom (sombre/clair), lien.
    qsizetype idWidth = 0, nameWidth = 0;
    QStringList names;
    for (const Spec &s : specs) {
        names << QStringLiteral("%1 (%2)").arg(QLatin1String(s.name),
                                               s.dark ? QObject::tr("sombre", "thème") : QObject::tr("clair", "thème"));
        idWidth = std::max(idWidth, qsizetype(std::strlen(s.id) + 2));
        nameWidth = std::max(nameWidth, names.last().size());
    }
    QString help;
    int i = 0;
    for (const Spec &s : specs) {
        const QString id = QLatin1Char('"') + QLatin1String(s.id) + QLatin1Char('"');
        help += QStringLiteral("  //   %1  %2  %3\n")
                    .arg(id.leftJustified(idWidth), names.at(i++).leftJustified(nameWidth),
                         *s.url ? QString(QLatin1String(s.url)) : QObject::tr("propre à Inkwell"));
    }
    return help.toUtf8();
}
