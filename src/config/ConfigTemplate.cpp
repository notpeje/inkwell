#include "config/ConfigTemplate.h"

#include "editor/ThemeCatalog.h"

namespace ConfigTemplate {

QByteArray servers()
{
    return QByteArrayLiteral(
        "  // Transferts de fichiers : un bloc { … } par serveur, séparés par des virgules.\n"
        "  // Mots de passe en clair : ne partage pas ce fichier.\n"
        "  //   protocol : \"sftp\" (SSH, conseillé), \"ftps\" (FTP chiffré), \"ftp\" (tout passe en clair).\n"
        "  //   port : 0 = celui du protocole. path : dossier ouvert à la connexion, \"\" = l'accueil.\n"
        "  //   keyFile (sftp) : clé SSH, ex. \"~/.ssh/id_ed25519\" ; password est alors sa phrase de passe.\n"
        "  // Modèle à recopier entre les crochets, sans les // :\n"
        "  //   { \"name\": \"Mon site\", \"protocol\": \"sftp\", \"host\": \"exemple.fr\", \"port\": 0,\n"
        "  //     \"user\": \"moi\", \"password\": \"\", \"keyFile\": \"\", \"path\": \"\" }\n"
        "  \"servers\": [\n"
        "  ],\n");
}

QByteArray mail()
{
    return QByteArrayLiteral(
        "  // Mail : une boîte, lue en IMAP, envoi en SMTP. Rien ne se connecte avant d'ouvrir l'appli.\n"
        "  // Gmail : imap.gmail.com et smtp.gmail.com, avec un « mot de passe d'application ».\n"
        "  \"mail\": {\n"
        "    // Couleur de l'appli (menu de la barre d'état) : \"#rrggbb\", ou un thème (voir CONFIG.md).\n"
        "    \"theme\": \"mail\",\n"
        "    // Ton nom et ton adresse, vus par les destinataires.\n"
        "    \"name\": \"\",\n"
        "    \"address\": \"\",\n"
        "    // Identifiant ; \"\" = l'adresse.\n"
        "    \"user\": \"\",\n"
        "    // Mot de passe, en clair : ne partage pas ce fichier.\n"
        "    \"password\": \"\",\n"
        "    // Sécurité : \"ssl\" (ports 993 et 465) ou \"starttls\" (ports 143 et 587).\n"
        "    \"imapHost\": \"\",\n"
        "    \"imapPort\": 993,\n"
        "    \"imapSecurity\": \"ssl\",\n"
        "    \"smtpHost\": \"\",\n"
        "    \"smtpPort\": 465,\n"
        "    \"smtpSecurity\": \"ssl\"\n"
        "  },\n");
}

QByteArray full(const QByteArray &keymapHelp)
{
    // Écrit à la main pour l'ordre et les commentaires ; un test vérifie qu'il redonne
    // exactement les défauts d'EditorSettings. Toute nouvelle option s'ajoute ici.
    return QByteArrayLiteral(
        "// Configuration d'Inkwell : seul endroit où régler l'éditeur.\n"
        "// Enregistrer ce fichier (dans Inkwell ou ailleurs) applique les changements aussitôt.\n"
        "// Une clé absente ou invalide reprend sa valeur par défaut (celles écrites ici).\n"
        "// JSON avec commentaires // et /* */ ; pas de virgule après le dernier élément.\n"
        "{\n"
        "  // Thème de l'éditeur, de la fenêtre et du terminal. Enregistrer ce fichier\n"
        "  // l'applique aussitôt : essaie-les ! Chaque lien montre le thème d'origine.\n")
        + ThemeCatalog::configHelp()
        + "  \"theme\": \"" + ThemeCatalog::defaultId().toLatin1() + "\",\n"
        + QByteArrayLiteral(
        "\n"
        "  // Barre des applis à gauche : code, cahier, transferts, mail (true / false).\n"
        "  \"appBar\": true,\n"
        "  // Couleur des transferts (menu de la barre d'état) : \"#rrggbb\", ou un thème listé plus haut.\n"
        "  \"transferTheme\": \"transferts\",\n"
        "\n"
        "  \"editor\": {\n"
        "    // Police ; \"\" = police à chasse fixe du système. Ex. : \"DejaVu Sans Mono\".\n"
        "    \"fontFamily\": \"\",\n"
        "    // Taille de la police en points, de 6 à 72.\n"
        "    \"fontSize\": 10,\n"
        "    // Largeur d'une tabulation et d'un niveau d'indentation, de 1 à 16.\n"
        "    \"tabWidth\": 4,\n"
        "    // true : la touche Tab insère des espaces ; false : un caractère tabulation.\n"
        "    \"softTabs\": true,\n"
        "    // Marge des numéros de ligne (true / false).\n"
        "    \"showLineNumbers\": true,\n"
        "    // Fond distinct pour la ligne du curseur (true / false).\n"
        "    \"highlightCurrentLine\": true,\n"
        "    // Surligne la parenthèse, l'accolade ou le crochet apparié (true / false).\n"
        "    \"matchBraces\": true,\n"
        "    // Marge de pliage des blocs, pour les fichiers colorés (true / false).\n"
        "    \"folding\": true,\n"
        "    // Guides verticaux d'indentation (true / false).\n"
        "    \"indentGuides\": true,\n"
        "    // Affiche espaces (·) et tabulations (→) (true / false).\n"
        "    \"showWhitespace\": false,\n"
        "    // Retour à la ligne automatique des lignes longues (true / false).\n"
        "    \"wordWrap\": false,\n"
        "    // Liste de complétion pendant la frappe : snippets et mots des onglets ouverts\n"
        "    // (true / false). ctrl-space l'ouvre à la demande dans tous les cas.\n"
        "    \"autocomplete\": true,\n"
        "    // Nombre de lettres tapées avant que la liste s'ouvre, de 1 à 10.\n"
        "    \"autocompleteMinLength\": 3,\n"
        "    // Souligne les erreurs pendant la frappe : ruff pour Python, shellcheck pour Bash,\n"
        "    // s'ils sont installés (true / false).\n"
        "    \"lint\": true,\n"
        "    // Au lancement, rouvre les onglets du projet ; lancé sans dossier depuis le menu du\n"
        "    // bureau, rouvre le dernier projet (true / false).\n"
        "    \"restoreSession\": true\n"
        "  },\n"
        "\n"
        "  // Terminal intégré (ctrl-shift-t).\n"
        "  \"terminal\": {\n"
        "    // Programme lancé ; \"\" = $SHELL, sinon /bin/bash. Ex. : \"/usr/bin/zsh\".\n"
        "    \"shell\": \"\",\n"
        "    // Police ; \"\" = celle de l'éditeur.\n"
        "    \"fontFamily\": \"\",\n"
        "    // Taille en points, de 6 à 72 ; 0 = celle de l'éditeur.\n"
        "    \"fontSize\": 0,\n"
        "    // Couleurs : \"\" = celles du thème. Sinon un schéma de QTermWidget : Linux,\n"
        "    // Solarized, SolarizedLight, Tango, Ubuntu, WhiteOnBlack, DarkPastels,\n"
        "    // BlackOnWhite, BreezeModified, Falcon, GreenOnBlack…\n"
        "    \"colorScheme\": \"\"\n"
        "  },\n"
        "\n"
        "  // IA, toute API compatible OpenAI (clic droit sur une sélection : « IA : commenter »).\n"
        "  // Rien n'est envoyé tant qu'on ne lance pas une commande IA.\n"
        "  \"ai\": {\n"
        "    // Adresse de base de l'API, sans /chat/completions. Ex. : OpenAI\n"
        "    // \"https://api.openai.com/v1\", Mistral \"https://api.mistral.ai/v1\",\n"
        "    // Ollama \"http://localhost:11434/v1\", LM Studio \"http://localhost:1234/v1\".\n"
        "    \"url\": \"https://api.openai.com/v1\",\n"
        "    // Modèle ; \"\" = IA désactivée. Ex. : \"gpt-4o-mini\", \"mistral-small-latest\".\n"
        "    \"model\": \"\",\n"
        "    // Clé d'API, en clair dans ce fichier (chmod 600 conseillé) ; \"\" = aucune.\n"
        "    \"apiKey\": \"\"\n"
        "  },\n"
        "\n"
        "  // Mode cahier (ctrl-shift-n) : des notes Markdown dans leur propre dossier, à part du projet.\n"
        "  // Elles s'enregistrent toutes seules.\n"
        "  \"notebook\": {\n"
        "    // Dossier du cahier, ex. : \"~/cahier\" ; \"\" = demandé à la première bascule.\n"
        "    \"path\": \"\",\n"
        "    // Couleur du cahier (menu de la barre d'état) : \"#rrggbb\", ou un thème listé plus haut.\n"
        "    \"theme\": \"cahier\"\n"
        "  },\n"
        "\n")
        + servers() + '\n' + mail() + '\n'
        + (keymapHelp.isEmpty()
               ? QByteArrayLiteral("  // Raccourcis clavier : \"identifiant-de-commande\": \"ctrl-shift-x\" (voir CONFIG.md).\n")
               : keymapHelp)
        + QByteArrayLiteral(
        "  \"keymap\": {}\n"
        "}\n");
}

} // namespace ConfigTemplate
