#include "config/ConfigTemplate.h"

#include "config/Language.h"
#include "editor/ThemeCatalog.h"

#include <QCoreApplication>

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("ConfigTemplate", text);
}

} // namespace

namespace ConfigTemplate {

QByteArray full(const QByteArray &keymapHelp)
{
    // Écrit à la main pour l'ordre et les commentaires ; un test vérifie qu'il redonne
    // exactement les défauts d'EditorSettings. Toute nouvelle option s'ajoute ici.
    QByteArray out;
    const auto comment = [&out](int indent, const QString &text) {
        for (const QString &line : text.split(QLatin1Char('\n')))
            out += QByteArray(indent, ' ') + "// " + line.toUtf8() + '\n';
    };
    comment(0, tr("Configuration d'Inkwell : seul endroit où régler l'éditeur.\n"
                  "Enregistrer ce fichier (dans Inkwell ou ailleurs) applique les changements aussitôt.\n"
                  "Une clé absente ou invalide reprend sa valeur par défaut (celles écrites ici).\n"
                  "JSON avec commentaires // et /* */ ; pas de virgule après le dernier élément."));
    out += "{\n";
    comment(2, tr("Thème de l'éditeur, de la fenêtre et du terminal. Enregistrer ce fichier\n"
                  "l'applique aussitôt : essaie-les ! Chaque lien montre le thème d'origine."));
    out += ThemeCatalog::configHelp();
    out += "  \"theme\": \"" + ThemeCatalog::defaultId().toLatin1() + "\",\n";
    out += "\n";
    comment(2, tr("Barre des applis à gauche : code, cahier, agents (true / false)."));
    out += "  \"appBar\": true,\n"
           "\n";
    comment(2, tr("Langue de l'interface (%1) ; \"\" = celle du système. Prise en compte au prochain lancement.")
                   .arg(Language::codes().join(QStringLiteral(", "))));
    out += "  \"language\": \"\",\n"
           "\n"
           "  \"editor\": {\n";
    comment(4, tr("Police ; \"\" = police à chasse fixe du système. Ex. : \"DejaVu Sans Mono\"."));
    out += "    \"fontFamily\": \"\",\n";
    comment(4, tr("Taille de la police en points, de 6 à 72."));
    out += "    \"fontSize\": 10,\n";
    comment(4, tr("Largeur d'une tabulation et d'un niveau d'indentation, de 1 à 16."));
    out += "    \"tabWidth\": 4,\n";
    comment(4, tr("true : la touche Tab insère des espaces ; false : un caractère tabulation."));
    out += "    \"softTabs\": true,\n";
    comment(4, tr("Marge des numéros de ligne (true / false)."));
    out += "    \"showLineNumbers\": true,\n";
    comment(4, tr("Fond distinct pour la ligne du curseur (true / false)."));
    out += "    \"highlightCurrentLine\": true,\n";
    comment(4, tr("Surligne la parenthèse, l'accolade ou le crochet apparié (true / false)."));
    out += "    \"matchBraces\": true,\n";
    comment(4, tr("Marge de pliage des blocs, pour les fichiers colorés (true / false)."));
    out += "    \"folding\": true,\n";
    comment(4, tr("Guides verticaux d'indentation (true / false)."));
    out += "    \"indentGuides\": true,\n";
    comment(4, tr("Affiche espaces (·) et tabulations (→) (true / false)."));
    out += "    \"showWhitespace\": false,\n";
    comment(4, tr("Retour à la ligne automatique des lignes longues (true / false)."));
    out += "    \"wordWrap\": false,\n";
    comment(4, tr("Liste de complétion pendant la frappe : snippets et mots des onglets ouverts\n"
                  "(true / false). ctrl-space l'ouvre à la demande dans tous les cas."));
    out += "    \"autocomplete\": true,\n";
    comment(4, tr("Nombre de lettres tapées avant que la liste s'ouvre, de 1 à 10."));
    out += "    \"autocompleteMinLength\": 3,\n";
    comment(4, tr("Souligne les erreurs pendant la frappe : ruff pour Python, shellcheck pour Bash,\n"
                  "s'ils sont installés (true / false)."));
    out += "    \"lint\": true,\n";
    comment(4, tr("Au lancement, rouvre les onglets du projet ; lancé sans dossier depuis le menu du\n"
                  "bureau, rouvre le dernier projet (true / false)."));
    out += "    \"restoreSession\": true\n"
           "  },\n"
           "\n";
    comment(2, tr("Terminal intégré (ctrl-shift-t)."));
    out += "  \"terminal\": {\n";
    comment(4, tr("Programme lancé ; \"\" = $SHELL, sinon /bin/bash. Ex. : \"/usr/bin/zsh\"."));
    out += "    \"shell\": \"\",\n";
    comment(4, tr("Police ; \"\" = celle de l'éditeur."));
    out += "    \"fontFamily\": \"\",\n";
    comment(4, tr("Taille en points, de 6 à 72 ; 0 = celle de l'éditeur."));
    out += "    \"fontSize\": 0,\n";
    comment(4, tr("Couleurs : \"\" = celles du thème. Sinon un schéma de QTermWidget : Linux,\n"
                  "Solarized, SolarizedLight, Tango, Ubuntu, WhiteOnBlack, DarkPastels,\n"
                  "BlackOnWhite, BreezeModified, Falcon, GreenOnBlack…"));
    out += "    \"colorScheme\": \"\"\n"
           "  },\n"
           "\n";
    comment(2, tr("IA, toute API compatible OpenAI (clic droit sur une sélection : « IA : commenter »).\n"
                  "Rien n'est envoyé tant qu'on ne lance pas une commande IA."));
    out += "  \"ai\": {\n";
    comment(4, tr("Adresse de base de l'API, sans /chat/completions. Ex. : OpenAI\n"
                  "\"https://api.openai.com/v1\", Mistral \"https://api.mistral.ai/v1\",\n"
                  "Ollama \"http://localhost:11434/v1\", LM Studio \"http://localhost:1234/v1\"."));
    out += "    \"url\": \"https://api.openai.com/v1\",\n";
    comment(4, tr("Modèle ; \"\" = IA désactivée. Ex. : \"gpt-4o-mini\", \"mistral-small-latest\"."));
    out += "    \"model\": \"\",\n";
    comment(4, tr("Clé d'API, en clair dans ce fichier (chmod 600 conseillé) ; \"\" = aucune."));
    out += "    \"apiKey\": \"\"\n"
           "  },\n"
           "\n";
    comment(2, tr("Mode cahier (ctrl-shift-n) : des notes Markdown dans leur propre dossier, à part du projet.\n"
                  "Elles s'enregistrent toutes seules."));
    out += "  \"notebook\": {\n";
    comment(4, tr("Dossier du cahier, ex. : \"~/cahier\" ; \"\" = demandé à la première bascule."));
    out += "    \"path\": \"\",\n";
    comment(4, tr("Couleur du cahier (menu de la barre d'état) : \"#rrggbb\", ou un thème listé plus haut."));
    out += "    \"theme\": \"chocolat\"\n";
    out += "  },\n"
           "\n";
    comment(2, tr("Agents opencode (ctrl-shift-a) : leurs fichiers restent dans ~/.config/opencode et dans .opencode."));
    out += "  \"opencode\": {\n";
    comment(4, tr("Programme ; \"\" = « opencode » du PATH, sinon ~/.opencode/bin/opencode."));
    out += "    \"program\": \"\",\n";
    comment(4, tr("Couleur de l'appli (menu de la barre d'état) : \"#rrggbb\", ou un thème listé plus haut."));
    out += "    \"theme\": \"sous-bois\",\n";
    comment(4, tr("Dossiers où lancer chaque agent, remplis par Inkwell : \"relecteur\": [\"~/git/meteo\"]."));
    out += "    \"folders\": {}\n"
           "  },\n"
           "\n";
    if (keymapHelp.isEmpty())
        comment(2, tr("Raccourcis clavier : \"identifiant-de-commande\": \"ctrl-shift-x\" (voir CONFIG.md)."));
    else
        out += keymapHelp;
    out += "  \"keymap\": {}\n"
           "}\n";
    return out;
}

} // namespace ConfigTemplate
