# Configuration d'Inkwell

Fichier : `~/.config/inkwell/config.json` (ou `$XDG_CONFIG_HOME/inkwell/config.json`).

Inkwell n'a **aucun écran de configuration** : tout se règle dans ce fichier (plus léger).

- Au premier lancement, le fichier est créé avec **toutes les options**, chacune précédée
  d'un commentaire qui donne ses valeurs possibles et son défaut.
- Pour l'éditer : `ik ~/.config/inkwell/config.json`. Chaque enregistrement dans Inkwell
  recharge la configuration aussitôt ; modifié avec un autre éditeur ou un script, le fichier
  est surveillé et relu de lui-même (une fraction de seconde après).
- JSON avec commentaires `//` et `/* */` (hors chaînes). Pas de virgule finale.
- JSON invalide : le fichier est ignoré, les réglages en place sont gardés (les défauts au
  démarrage) et l'erreur s'affiche dans la barre d'état.
- Clé de mauvais type ou hors bornes : valeur par défaut pour cette clé, avertissement dans
  la barre d'état. Les clés inconnues sont ignorées.
- Un fichier déjà créé n'est jamais réécrit : une option ajoutée par une version ultérieure
  n'y apparaît pas d'elle-même (la supprimer pour la régénérer).
- Ajouter une option = `EditorSettings` (ou `TerminalSettings`), `Config::apply`, `Config::defaultJson` (avec son
  commentaire), ce tableau, et la liste du test `fichierParDefautCompletEtCommente`.

## Format (sans les commentaires du fichier généré)

```json
{
  "theme": "minuit",
  "editor": {
    "fontFamily": "",
    "fontSize": 10,
    "tabWidth": 4,
    "softTabs": true,
    "showLineNumbers": true,
    "highlightCurrentLine": true,
    "matchBraces": true,
    "folding": true,
    "indentGuides": true,
    "showWhitespace": false,
    "wordWrap": false,
    "autocomplete": true,
    "autocompleteMinLength": 3,
    "lint": true,
    "restoreSession": true
  },
  "terminal": {
    "shell": "",
    "fontFamily": "",
    "fontSize": 0,
    "colorScheme": ""
  },
  "ai": {
    "url": "https://api.openai.com/v1",
    "model": "",
    "apiKey": ""
  },
  "notebook": {
    "path": "",
    "theme": "chocolat"
  },
  "keymap": {}
}
```

| Clé | Type | Défaut | Effet |
|---|---|---|---|
| `theme` | identifiant (voir « Thèmes ») | `"minuit"` | thème de l'éditeur, de la fenêtre et du terminal |
| `editor.fontFamily` | texte | `""` | police ; vide = JetBrains Mono si elle est installée, sinon police à chasse fixe du système |
| `editor.fontSize` | entier 6–72 | `10` | taille en points |
| `editor.tabWidth` | entier 1–16 | `4` | largeur d'une tabulation et d'un niveau d'indentation |
| `editor.softTabs` | booléen | `true` | la touche Tab insère des espaces |
| `editor.showLineNumbers` | booléen | `true` | marge des numéros de ligne |
| `editor.highlightCurrentLine` | booléen | `true` | fond de la ligne du curseur |
| `editor.matchBraces` | booléen | `true` | surligne l'accolade/parenthèse appariée |
| `editor.folding` | booléen | `true` | marge de pliage (fichiers avec coloration) |
| `editor.indentGuides` | booléen | `true` | guides verticaux d'indentation |
| `editor.showWhitespace` | booléen | `false` | affiche espaces et tabulations |
| `editor.wordWrap` | booléen | `false` | retour à la ligne automatique |
| `editor.autocomplete` | booléen | `true` | liste de complétion pendant la frappe (ctrl-space l'ouvre dans tous les cas) |
| `editor.autocompleteMinLength` | entier 1–10 | `3` | lettres tapées avant que la liste s'ouvre (sauf préfixe exact d'un snippet, comme `if`) |
| `editor.lint` | booléen | `true` | souligne les erreurs pendant la frappe : `ruff` pour Python, `shellcheck` pour Bash, s'ils sont installés |
| `editor.restoreSession` | booléen | `true` | au lancement sans fichier, rouvre le dernier projet et ses onglets |
| `terminal.shell` | texte | `""` | programme du terminal ; vide = `$SHELL`, sinon `/bin/bash` (vaut au prochain lancement) |
| `terminal.fontFamily` | texte | `""` | police du terminal ; vide = celle de l'éditeur (JetBrains Mono : variante NL, sans ligatures) |
| `terminal.fontSize` | entier 0 ou 6–72 | `0` | taille en points ; 0 = celle de l'éditeur |
| `terminal.colorScheme` | texte | `""` | vide = couleurs du thème ; sinon un schéma de QTermWidget (`/usr/share/qtermwidget6/color-schemes/`) |
| `ai.url` | texte | `"https://api.openai.com/v1"` | adresse de base d'une API compatible OpenAI, sans `/chat/completions` (voir « IA ») |
| `ai.model` | texte | `""` | modèle ; vide = IA désactivée |
| `ai.apiKey` | texte | `""` | clé d'API (en-tête `Authorization: Bearer`) ; vide = aucune (serveur local) |
| `notebook.path` | texte | `""` | dossier du cahier, `~/` accepté ; vide = demandé à la première bascule (`~/cahier` proposé) puis écrit ici (voir « Cahier ») |
| `notebook.theme` | couleur `"#rrggbb"` ou identifiant | `"chocolat"` | couleur de la fenêtre en mode cahier (voir « Applis ») |
| `opencode.program` | texte | `""` | programme `opencode`, `~/` accepté ; vide = celui du `PATH`, sinon `~/.opencode/bin/opencode` (voir « Agents ») |
| `opencode.folders` | objet | `{}` | dossiers où lancer chaque agent, écrits par Inkwell : `{ "audit": ["~/git/site"] }` |
| `opencode.theme` | couleur `"#rrggbb"` ou identifiant | `"sous-bois"` | couleur de l'appli « Agents » (voir « Applis ») |
| `keymap` | objet | `{}` | surcharges de raccourcis (voir plus bas) |

## IA

Toute API compatible OpenAI. Rien n'est envoyé tant qu'on ne lance pas une commande IA.

| Service | `ai.url` | `ai.model` (exemple) | `ai.apiKey` |
|---|---|---|---|
| OpenAI | `https://api.openai.com/v1` | `gpt-4o-mini` | obligatoire |
| Mistral | `https://api.mistral.ai/v1` | `codestral-latest` | obligatoire |
| Ollama (local) | `http://localhost:11434/v1` | `qwen2.5-coder` | `""` |
| LM Studio (local) | `http://localhost:1234/v1` | nom du modèle chargé | `""` |

- **IA : commenter** (`ai:comment-selection`, clic droit sur une sélection ou palette
  ctrl-shift-p) : la sélection est renvoyée avec des commentaires en français, dans la
  syntaxe du langage de l'onglet (celle de ctrl-/), puis remplace la sélection. ctrl-z annule.
  Si le code sélectionné change pendant la requête, la réponse est écartée.
- **IA : expliquer** (`ai:explain-selection`) et **IA : vérifier** (`ai:check-selection`),
  au même endroit : la réponse s'affiche dans une page à droite des éditeurs (à la place
  des résultats de recherche ou du graphe Git), en Markdown, sélectionnable ; échap ferme.
  Vérifier cherche les bugs et les risques (logique, cas limites, erreurs à l'exécution,
  failles), pas le style, et cite les numéros de ligne de l'éditeur. Le code n'est pas
  modifié.
- Une requête à la fois : les commandes IA sont grisées pendant qu'elle court.
- Barre d'état : `IA ○` non configurée, `IA ● modèle` prête, `IA …` en cours, `IA ✕` dernière
  requête en échec (message dans l'infobulle). Clic : test de connexion (liste des modèles du
  serveur, le modèle doit y figurer). Aucun test au démarrage.
- Délai : 2 minutes sans réponse. Pas de redirection suivie (la clé ne part pas vers un
  autre serveur).
- La clé est **en clair** dans `config.json` : `chmod 600 ~/.config/inkwell/config.json`, et
  ne pas publier ce fichier (dotfiles). Avec une adresse `http://` distante, la clé circule
  en clair : `https://` pour tout serveur qui n'est pas local.

## Cahier

`ctrl-shift-n` passe du code au cahier et inversement. Le cahier a son propre dossier, sans lien avec le
projet : ses onglets, son arborescence, `ctrl-p` et `ctrl-shift-f` n'y voient que ses notes.

- Les notes s'enregistrent toutes seules, une seconde après la frappe, sauf si le fichier a changé
  ou disparu entre-temps : le bandeau laisse alors choisir.
- `ctrl-n` demande un nom et un modèle (haut et bas depuis le nom), puis crée la note (`.md` ajouté
  s'il manque). Entrée seule : note vide.
- Les modèles sont les notes du dossier `Modèles` du cahier, à modifier, ajouter ou supprimer comme les
  autres ; Contact et Projet y sont déposés une seule fois. `{{titre}}`, `{{date}}` et `{{heure}}` y sont
  remplacés, `{{curseur}}` donne la place du curseur. La ligne `dossier: Contacts` de l'en-tête dit où
  ranger la note et n'est pas recopiée ; un clic droit sur un autre dossier l'emporte.
- Le cahier n'est ouvert que dans une fenêtre : basculer dans une autre l'y amène, avec ses onglets
  et ses curseurs ; la première enregistre et repasse en mode code. Elle le garde si une note y est
  en conflit ou si une question attend une réponse. Si elle est figée, Inkwell propose de le reprendre.
- `ctrl-alt-n` crée un dessin (aussi au clic droit dans l'arborescence) : fichier `.excalidraw`,
  lisible par Excalidraw. Outils : `V` sélection, `R` rectangle, `E` ellipse, `A` flèche, `L` ligne,
  `P` crayon, `T` texte ; `ctrl-d` duplique, `ctrl-1` montre tout. La recherche et le remplacement
  laissent les dessins de côté. En mode code, un `.excalidraw` reste du texte (JSON).
- Le cahier a une liste de tâches, une seule : `Tâches.todo` à sa racine (JSON), créée à l'ouverture du
  cahier si elle manque, montrée comme une page ; `ctrl-alt-k` l'ouvre. Devant le champ d'ajout, un petit
  champ « tag » (6 caractères au plus, sans espaces, facultatif) : le tag s'affiche en pastille de couleur
  devant le texte (même tag, même couleur). Modifier une tâche (crayon, `F2`, double-clic) ouvre son tag et
  son texte côte à côte : tab passe de l'un à l'autre, entrée valide, échap annule, cliquer ailleurs valide ;
  le clic sur la pastille ou le clic droit « Changer le tag… » ne change que le tag. Entrée ajoute la tâche tapée ; flèche
  bas descend dans la liste. Chaque ligne montre une date seule, sans heure (JJ/MM/AAAA : « 12/12/2026 » de création ; « 02/12/2026 → 12/12/2026 », début et
  fin, une fois faite ; détail au
  survol) et, au survol, un crayon (modifier) et une corbeille (supprimer). Clic sur le rond ou espace coche ;
  entrée, `F2` ou double-clic modifie, suppr supprime, glisser ou `ctrl-haut`/`ctrl-bas` réordonne, `ctrl-z`
  annule. Les tâches faites passent en bas, repliées sous « Faites (n) » ; leur clic droit les supprime
  toutes. Coller plusieurs lignes ajoute une tâche par ligne (`- [ ]` retiré). `ctrl-f` (ou le champ
  « Rechercher » en haut) filtre sur le texte des tâches seulement (pas le tag) : chaque mot doit s'y trouver, sans casse
  ni accents ; les faites trouvées sont montrées même repliées ; échap efface. La recherche du cahier laisse
  Sous le champ d'ajout, une rangée de filtres : une pastille par tag (et « sans tag »), une seule allumée à
  la fois, un deuxième clic l'éteint ; « Dates : toutes ▾ » ouvre « Du … au … » (calendrier, raccourcis
  Cette semaine (lundi à dimanche), Ce mois, Cette année, Toutes ; une borne peut rester vide). La période montre les tâches
  en cours pendant celle-ci : de leur création à leur fin, ou à aujourd'hui si elles ne sont pas faites.
  Recherche, tag et période se cumulent ; « Effacer les filtres » remet tout. Filtrer n'écrit rien.
  les listes de côté ; en mode code, un `.todo` reste du texte.
- `[[Paul]]` est un lien vers la note `Paul`, où qu'elle soit ; complétion après `[[`. Deux notes du même
  nom : `[[Contacts/Paul]]`. `[[Paul#Titre]]` va au titre, `[[Paul|lui]]` change le texte de l'aperçu.
  `ctrl-clic` ou `alt-enter` suit le lien ; une note absente (autre couleur) est créée à côté de celle-ci.
- Renommer une note ou un dossier depuis l'arborescence met à jour les liens `[[…]]`. `ctrl-alt-b` liste les
  notes qui mènent à la note ou au dessin ouvert.
- L'aperçu est toujours ouvert à droite d'une note Markdown, jamais d'un dessin et ne se ferme pas.
- `![[plan.excalidraw]]` montre le dessin dans l'aperçu (`|300` : largeur) ; `ctrl-alt-e` en crée un et
  l'insère. Les modèles ne sont jamais la cible d'un lien.
- `ctrl-alt-g` montre les notes d'un même `type:` (contact, projet…) en tableau, une colonne par propriété, dans
  l'ordre du modèle. Entrée ou double-clic modifie la case, ou ouvre la note depuis son nom ; `ctrl-f` filtre ;
  clic sur un titre : trier ; glisser un titre : déplacer ; clic droit : cacher des colonnes ; échap revient aux notes.
  Seule la ligne de la propriété change dans le fichier. Textes sur plusieurs lignes, commentaires et objets YAML se
  changent dans la note.
- Chiffrement : Inkwell ne chiffre pas le cahier sur le disque, c'est le rôle du système (disque chiffré
  par LUKS). Les notes sont en clair pour qui a ouvert la session ; verrouiller l'écran en partant.
- Export chiffré (paquet `gnupg`) : « Exporter le cahier (chiffré)… » en fait un seul fichier `.tar.gpg`
  (AES-256), protégé par une phrase de passe de 8 caractères au moins, demandée deux fois et gardée nulle part.
  - L'état d'Inkwell (`.inkwell` : index, onglets, copies de secours) n'est pas exporté.
  - L'archive en clair ne vit qu'un instant dans `<cahier>/.inkwell` (disque du cahier), jamais à côté du
    fichier exporté (une clé USB garde la trace d'un fichier effacé), puis est effacée.
  - Un cahier qui contient un lien symbolique ou un fichier spécial ne s'exporte pas (l'import le refuserait) :
    le message nomme le fichier en cause.
  - À l'import, l'archive déchiffrée est plafonnée à la place libre du disque du cahier (gpg compresse :
    un petit fichier piégé pourrait remplir le disque).
  - « Importer un cahier exporté… » le remet en place et garde l'ancien cahier à côté (`….ancien-DATE`),
    après avoir comparé les dates des dernières notes.
  - Sans Inkwell : `gpg -d cahier-AAAA-MM-JJ.tar.gpg | tar -x -C <dossier vide>`.
  - Anciens réglages `lockAfterMinutes` et `keyring` : ignorés, à retirer de `config.json` à l'occasion.
  - Cahier gocryptfs d'une version précédente : le monter une dernière fois et recopier les notes en clair
    (`gocryptfs <coffre> <dossier vide>`, puis `cp -a`), puis régler `notebook.path` sur la copie.
- Un cahier dont le dossier `.inkwell` contient autre chose que des fichiers et des dossiers (lien
  symbolique, tube nommé) est refusé.
- `ctrl-alt-r` (ou clic droit) fait réécrire la note par l'IA de la section `ai` : orthographe, grammaire, clarté
  et mise en forme. Une note qui a un `type:` suit son modèle (propriétés dans son ordre, celles qui manquent ajoutées
  vides, sections `##` dans son ordre) ; les autres sont mises en forme librement. Rien n'est inventé ni retiré.
  - La proposition s'ouvre à droite, à la place de l'aperçu : lignes retirées ou changées en rouge dans la note,
    ajoutées ou changées en vert dans la proposition, mots corrigés surlignés ; les deux défilent ensemble.
  - `ctrl-entrée` (Accepter) remplace la note, et un seul `ctrl-z` la rend ; `échap` (Refuser) la garde ;
    `n` / `p` vont au changement suivant / précédent. Changer d'onglet abandonne la proposition.
  - Refusée d'office si l'IA a perdu une valeur de l'en-tête, un lien `[[…]]`, un tag, une adresse web ou une
    case à cocher, ou si la note a fondu de plus de moitié ; écartée si la note a changé entre-temps.
  - Note de 64 Kio au plus. Les notes partent vers `ai.url` : un serveur local les garde sur la machine.
- `ctrl-alt-d` (ou clic droit) fait **rédiger une fiche** par l'IA d'après un texte en vrac collé dedans (mail,
  signature, notes de réunion) : créer la note au bon endroit (`ctrl-n` avec le modèle, ou un simple `.md` dans
  `Contacts`), coller, puis `ctrl-alt-d`. Le modèle vient du `type:` de la note, sinon de son dossier (ligne
  `dossier:` d'un modèle) ; sans l'un ni l'autre, rien n'est envoyé.
  - L'en-tête est rempli d'après le texte (téléphone, mail, adresse, échéance… ; dates en `AAAA-MM-JJ`, « vendredi
    prochain » calculé d'après la date du jour) ; ce que le texte ne dit pas reste vide. Les valeurs déjà remplies
    ne changent pas. Le corps est rédigé dans les sections du modèle ; les actions deviennent des cases `- [ ]`.
  - Formules de politesse, signature, mentions légales et historique du mail peuvent partir ; aucune adresse mail
    ni aucun numéro de téléphone du texte ne doit se perdre (sinon la proposition est refusée d'office).
  - Même validation que la réécriture : proposition à droite, `ctrl-entrée` / `échap`, un seul `ctrl-z`. Le tableau
    des fiches (`ctrl-alt-g`) montre ensuite les propriétés remplies.
- Terminal, Git, analyse du code et les autres commandes IA y sont absents.
- Les onglets ouverts et les copies de secours sont dans `<cahier>/.inkwell`.
- Le dossier personnel et `/` sont refusés : le cahier doit avoir son propre dossier.
- Sans disque chiffré, le contenu est **en clair** sur le disque.
- `ctrl-shift-n` marche aussi depuis le terminal intégré.

## Langue
- `"language"` : `""` (celle du système, l'anglais si Inkwell ne la connaît pas), ou un code (`"fr"`…) ; la liste est dans le
  commentaire de l'option. Prise en compte au prochain lancement ; une valeur inconnue est signalée et ignorée.
- Les fichiers créés (`config.json`, `snippets.json`, modèles du cahier, liste de tâches) le sont dans cette langue et ne sont
  jamais retraduits. Un cahier commencé dans une langue s'ouvre dans une autre : son dossier de modèles, sa liste de tâches,
  la propriété `dossier:` et les champs `{{titre}}`, `{{date}}`, `{{heure}}`, `{{curseur}}` sont reconnus dans toutes.
- L'IA répond dans la langue de l'interface ; une note garde la sienne.

## Applis
- Barre à gauche : code, cahier, agents. `"appBar": false` la cache ; les raccourcis et le menu restent.
- Chaque appli a sa couleur, à part du thème du code : clic sur son nom dans la barre d'état (ou « Couleur de l'appli… ») pour une
  couleur proposée, une couleur libre ou celle d'origine. Le choix est écrit dans `config.json` : `notebook.theme`
  (`"chocolat"`), `opencode.theme` (`"sous-bois"`), une couleur `"#rrggbb"` ou un thème de la liste.
- Toutes les nuances sont tirées de la couleur ; trop proche du texte, elle est foncée ou éclaircie pour rester lisible.
  Une couleur claire donne une appli claire.
- Les sections `servers` et `mail` et la clé `transferTheme` des versions 0.8 ne servent plus : elles sont ignorées et peuvent
  être effacées (elles contenaient des mots de passe en clair).

### Agents (`opencode`)
Il faut [opencode](https://opencode.ai) 2. L'appli montre ses fichiers et lance ses agents ; elle ne lit ni n'écrit
aucune clé d'API.
- À gauche : les agents valables partout (`~/.config/opencode/agents`), ceux du projet ouvert dans le code
  (`.opencode/agents`), puis les réglages (`opencode.json`, `AGENTS.md`, commandes, skills). Un chef, avec son icône
  d'organigramme, a au moins une règle qui l'autorise à appeler un agent par son nom.
- Au milieu : le fichier, sans enregistrement automatique (`ctrl-s`). F2 renomme, Suppr met à la corbeille.
- À droite : les règles écrites dans le fichier, une consigne facultative et les dossiers. « Lancer » enregistre le fichier,
  puis exécute `opencode run --standalone --agent=<nom> -- <consigne>` dans un terminal, dans ce dossier.
- Un agent valable partout a sa liste de dossiers ; un agent de projet ne se lance que dans son projet. Le dossier personnel et
  `/` sont refusés, comme un dossier qui a son propre agent du même nom (opencode lancerait celui-là). Un seul agent à la fois par dossier, quatre en tout.
- **Sans règle contraire, opencode permet tout**, y compris d'agir hors du dossier : Inkwell le signale en orange. Un agent
  créé par « Nouvel agent… » interdit d'emblée les autres dossiers et l'appel d'autres agents. Une règle `ask` est refusée,
  personne n'étant là pour répondre. `opencode.json` peut ajouter des règles, non montrées.
- « Ouvrir » remplace le projet du code par ce dossier et montre ses changements Git.
- Le terminal suit la section `terminal`, comme celui du code, dans la couleur de l'appli.
- Fermer la fenêtre arrête les agents, après confirmation.

Sans quitter le code, `alt-shift-a` ouvre la page « Agent » à droite des éditeurs :
- Elle propose les agents du projet, et ceux valables partout dont la liste de dossiers contient le projet ; chefs d'abord,
  dernier lancé présélectionné. Ni sous-agent, ni agent désactivé, ni agent dont le projet a un homonyme.
- Entrée dans la consigne lance l'agent à la racine du projet. Consigne vide : « Fais ton travail dans ce dossier. »
- C'est la même exécution que dans l'appli : lancée d'un côté, elle se voit et s'arrête de l'autre. Fermer la page n'arrête rien.
- Le lien ouvre le fichier de l'agent dans l'appli, où se règle aussi sa liste de dossiers.

## Thèmes

Le fichier généré liste ces thèmes en commentaire au-dessus de `"theme"` (texte produit par
`ThemeCatalog::configHelp`). Défaut, et repli d'un nom inconnu : `minuit`. Enregistrer `config.json` (dans Inkwell ou ailleurs) applique le thème aussitôt.

Plus rapide : cliquer sur le nom du thème dans la barre d'état (ou « Choisir le thème… »). Le choix
est écrit dans `config.json` : seule la valeur de `theme` change, les commentaires restent.

| `theme` | Nom | Genre | Exemple |
|---|---|---|---|
| `dark` | One Dark | sombre | https://github.com/atom/one-dark-syntax |
| `light` | One Light | clair | https://github.com/atom/one-light-syntax |
| `encre` | Encre | sombre | propre à Inkwell |
| `papier` | Papier | clair | propre à Inkwell |
| `braise` | Braise | sombre | propre à Inkwell |
| `vice` | Vice | sombre | propre à Inkwell |
| `cahier` | Cahier | sombre | propre à Inkwell, bleu d'encre |
| `agents` | Agents | sombre | propre à Inkwell, vert sapin |
| `minuit` | Minuit | sombre | propre à Inkwell, celui du code |
| `chocolat` | Chocolat | sombre | propre à Inkwell, celui du mode cahier |
| `sous-bois` | Sous-bois | sombre | propre à Inkwell, celui des agents |
| `dracula` | Dracula | sombre | https://draculatheme.com |
| `monokai` | Monokai | sombre | https://github.com/ku1ik/vim-monokai |
| `nord` | Nord | sombre | https://www.nordtheme.com |
| `gruvbox-dark` | Gruvbox Dark | sombre | https://github.com/morhetz/gruvbox |
| `solarized-dark` | Solarized Dark | sombre | https://ethanschoonover.com/solarized/ |
| `tokyo-night` | Tokyo Night | sombre | https://github.com/tokyo-night/tokyo-night-vscode-theme |
| `github-light` | GitHub Light | clair | https://github.com/primer/github-vscode-theme |
| `gruvbox-light` | Gruvbox Light | clair | https://github.com/morhetz/gruvbox |
| `solarized-light` | Solarized Light | clair | https://ethanschoonover.com/solarized/ |

Le terminal prend les couleurs du thème (fond, texte, 16 couleurs ANSI) : Inkwell écrit le
schéma dans `~/.cache/inkwell/terminal/<thème>.colorscheme` à l'ouverture du terminal.
Un fichier `config.json` créé par une version antérieure n'a pas cette liste : supprimer le
fichier pour le régénérer, ou la reprendre ici.

## Langages reconnus

| Langage | Fichiers |
|---|---|
| Python | `.py .pyw .pyi`, `#!…python` |
| Java | `.java` |
| C / C++ | `.c` / `.cpp .cc .cxx .h .hh .hpp .hxx .ino` |
| Bash | `.sh .bash .zsh .ksh`, `.bashrc .profile .zshrc…`, `#!…sh/bash/zsh` |
| JavaScript | `.js .mjs .cjs`, `#!…node` |
| JSON | `.json .jsonc .geojson` |
| YAML | `.yml .yaml` |
| Ansible | YAML sous `roles/*/{tasks,handlers,defaults,vars,meta}/`, `group_vars/`, `host_vars/`, un dossier `ansible/` ou `playbooks/`, et `playbook*.yml`, `site.yml` (coloration YAML, snippets Ansible) |
| Markdown | `.md .markdown .mkd` |
| SQL | `.sql` |
| HTML / CSS / XML | `.html .htm .xhtml` / `.css` / `.xml .svg .xsd .xsl .ui .qrc` |
| TOML / INI | `.toml` / `.ini .cfg .conf .desktop .properties .service`, `.editorconfig .gitconfig` |
| CMake / Makefile | `CMakeLists.txt .cmake` / `Makefile makefile GNUmakefile` |

Autres fichiers : texte brut, sans coloration.

## Snippets (`snippets.json`)

Fichier : `snippets.json` à côté de `config.json` (`~/.config/inkwell/snippets.json`).
La commande `application:open-your-snippets` (Édition › Mes snippets) le crée avec un
exemple commenté et l'ouvre ; chaque enregistrement, dans Inkwell ou ailleurs, le relit.

```json
{
  "python": {
    "Fonction principale": {
      "prefix": "main",
      "body": "def main():\n\t${1:pass}\n\n\nif __name__ == \"__main__\":\n\tmain()\n"
    }
  },
  "*": {
    "Signature": { "prefix": "sig", "body": ["-- ", "${1:Moi}"] }
  }
}
```

- Clés : identifiant du langage (colonne « Langage » ci-dessus, en minuscules : `python`,
  `ansible`, `bash`, `c`, `cpp`, `java`, `javascript`, `html`, `css`, `markdown`, `json`, `yaml`, `sql`,
  `xml`, `toml`, `ini`, `cmake`, `makefile`), `text` pour le texte brut, `*` pour tous.
- `prefix` (sans espace) et `body` (texte, ou liste de lignes comme VS Code) ;
  `description` facultative. Un snippet perso remplace un snippet fourni de même préfixe.
- Syntaxe du corps (celle de Pulsar / TextMate) : `$1`, `$2`… champs parcourus avec tab
  (shift-tab : retour) ; `${1:défaut}` champ avec texte par défaut, qui peut en contenir
  d'autres ; `$0` position finale ; `$1` répété = miroir (modifié en même temps) ; `\t`
  = un niveau d'indentation (espaces si `softTabs`), `\n` = saut de ligne avec
  l'indentation de la ligne ; dans une chaîne JSON, `\\$`, `\\}`, `\\\\` donnent `$`, `}`,
  `\` littéraux.
  Pas de transformations `${1/regex/format/}` (traitées comme un simple miroir) ni de
  variables (`$TM_FILENAME`… : remplacées par leur défaut).
- JSON invalide : les snippets perso précédents restent en place, erreur dans la barre
  d'état. Snippet incomplet : ignoré ; langage inconnu : gardé ; avertissement dans les deux cas.
- Snippets fournis : ceux des paquets de langage de Pulsar (Python, Bash, C, C++, Java,
  JavaScript, HTML, CSS, Markdown, XML, et `lorem` / `legal` pour le texte brut et Markdown),
  modernisés : `env` donne `#!/usr/bin/env python3`, `bp` pour `breakpoint()`,
  JUnit 5 en Java… En Python (3.13, celui de Debian 13) : `class` sans héritage, `classh` avec
  une classe parente, et en plus `adef` (`async def`), `match` et `witho` (`with open`).
  Style des PEP 8 et 257 : docstrings, exception précise, guillemets doubles.
- Snippets Ansible (écrits pour Inkwell, Pulsar n'en a pas) : modules en nom complet
  `ansible.builtin.*`, indentation de 2 espaces, à taper en début de ligne de tâche :
  `play`, `playroles`, `task`, `handler`, `block`, `apt`, `copy`, `copyc`, `template`, `file`,
  `link`, `systemd`, `service`, `user`, `group`, `lineinfile`, `blockinfile`, `command`,
  `shell`, `debug`, `git`, `pip`, `uri`, `get_url`, `unarchive`, `stat`, `set_fact`,
  `assert`, `import`, `include_role`, `cron` ; et dans une tâche `when`, `loop`,
  `register`, `notify`, `become`, `{{`.

Utilisation : taper le préfixe puis tab, ou le choisir dans la liste de complétion
(tab ou entrée). Dans la liste, les snippets (pastille `{}`) précèdent les mots des onglets
ouverts. Pendant un snippet, tab / shift-tab passent d'un champ à l'autre ; échap ou un
clic hors du snippet y met fin.

## Raccourcis (`keymap`)

Chaque commande a un identifiant stable et les raccourcis par défaut de Pulsar (keymap
Linux). La section `keymap` change ses raccourcis :

```json
"keymap": {
  "core:save": "f2",                          // remplace ctrl-s
  "core:redo": ["ctrl-shift-z", "alt-r"],     // plusieurs raccourcis
  "tree-view:toggle": "",                     // "" ou [] : aucun raccourci
  "pane:show-next-item": "ctrl-k ctrl-n"      // enchaînement de deux frappes
}
```

- Notation : modificateurs `ctrl`, `shift`, `alt` (`super`/`meta`), reliés par `-` à la
  touche : lettre, chiffre, ponctuation (`ctrl-/`, `ctrl-\`, `ctrl-]`), `f1`…`f35`, `up`,
  `down`, `left`, `right`, `home`, `end`, `pageup`, `pagedown`, `enter`, `escape`, `tab`,
  `space`, `backspace`, `delete`, `insert`. Touche moins : `ctrl--`. Majuscules indifférentes.
  Jusqu'à 4 frappes séparées par une espace.
- Une touche donnée à une commande est retirée des commandes qui l'avaient **par défaut**.
  Deux surcharges sur la même touche : la première dans l'ordre alphabétique des
  identifiants la garde, avertissement pour l'autre.
- Commande inconnue, touche illisible, valeur qui n'est ni texte ni liste de textes :
  surcharge ignorée (la commande garde ses défauts), avertissement dans la barre d'état.
- Retirer une surcharge du fichier et l'enregistrer rend le raccourci par défaut.
- Le fichier généré au premier lancement contient cette notation et la liste ci-dessous,
  en commentaires au-dessus de `keymap`.

### Commandes

| Identifiant | Défaut | Menu | Effet |
|---|---|---|---|
| `application:new-file` | `ctrl-n` | Fichier | nouvel onglet sans titre |
| `application:open-file` | `ctrl-o` | Fichier | ouvrir des fichiers |
| `application:open-folder` | `ctrl-shift-o` | Fichier | ouvrir un dossier comme projet |
| `core:save` | `ctrl-s` | Fichier | enregistrer |
| `core:save-as` | `ctrl-shift-s` | Fichier | enregistrer sous |
| `core:close` | `ctrl-w`, `ctrl-f4` | Fichier | fermer l'onglet |
| `application:quit` | `ctrl-q` | Fichier | quitter |
| `fuzzy-finder:toggle-file-finder` | `ctrl-p`, `ctrl-t` | Fichier | trouver un fichier du projet (recherche floue) ; `nom:42` ouvre à la ligne 42 |
| `fuzzy-finder:toggle-buffer-finder` | `ctrl-b` | Fichier | trouver un onglet ouvert (le précédent en tête) |
| `command-palette:toggle` | `ctrl-shift-p` | Affichage | palette de commandes : titre, identifiant et raccourci de chaque commande |
| `grammar-selector:show` | `ctrl-shift-l` | Affichage | choisir le langage de l'onglet (forcé jusqu'à sa fermeture ; « Détection automatique » pour revenir) |
| `theme-selector:show` | — | Affichage | menu des thèmes, écrit dans config.json |
| `encoding-selector:show` | `ctrl-shift-u` | Affichage | encodage d'enregistrement (UTF-8, Latin-1, Windows-1252) |
| `symbols-view:toggle-file-symbols` | `ctrl-r` | Fichier | fonctions et classes du fichier (Python, Bash) |
| `go-to-line:toggle` | `ctrl-g` | Fichier | aller à la ligne : `42` ou `42:7` |
| `linter:next-problem` | `f8` | Sélection | problème suivant signalé par ruff ou shellcheck |
| `linter:previous-problem` | `shift-f8` | Sélection | problème précédent |
| `core:undo` | `ctrl-z` | Édition | annuler |
| `core:redo` | `ctrl-y`, `ctrl-shift-z` | Édition | rétablir |
| `core:cut` | `ctrl-x` | Édition | couper |
| `core:copy` | `ctrl-c` | Édition | copier |
| `core:paste` | `ctrl-v` | Édition | coller |
| `core:select-all` | `ctrl-a` | Édition | tout sélectionner |
| `editor:toggle-line-comments` | `ctrl-/` | Édition | commenter / décommenter les lignes (commentaire de bloc pour HTML, CSS, Markdown, XML) |
| `editor:auto-indent` | `ctrl-alt-i` | Édition | réindenter les lignes sélectionnées, sinon tout le fichier (`tabWidth`, `softTabs` ; toujours 2 espaces en YAML) ; sans effet en Makefile, Markdown, INI, TOML, SQL et texte brut |
| `editor:move-line-up` | `ctrl-up`, `alt-up` | Édition | monter les lignes |
| `editor:move-line-down` | `ctrl-down`, `alt-down` | Édition | descendre les lignes |
| `editor:duplicate-lines` | `ctrl-shift-d` | Édition | dupliquer les lignes en dessous |
| `editor:delete-line` | `ctrl-shift-k` | Édition | supprimer les lignes |
| `editor:join-lines` | `ctrl-j` | Édition | joindre à la ligne suivante |
| `autocomplete-plus:activate` | `ctrl-space` | Édition | ouvrir la liste de complétion (snippets et mots des onglets ouverts) |
| `snippets:available` | `alt-shift-s` | Édition | liste des snippets du langage, insérés au curseur |
| `application:open-your-snippets` | — | Édition | ouvrir `snippets.json` (créé avec un exemple s'il manque) |
| `find-and-replace:select-next` | `ctrl-d` | Sélection | mot sous le curseur, puis occurrence suivante en plus |
| `find-and-replace:select-all` | `alt-f3` | Sélection | toutes les occurrences |
| `find-and-replace:select-skip` | `ctrl-k ctrl-d` | Sélection | passer l'occurrence (remplacée par la suivante) |
| `find-and-replace:select-undo` | `ctrl-u` | Sélection | retirer la dernière sélection ajoutée |
| `editor:add-selection-above` | `alt-shift-up`, `ctrl-alt-up` | Sélection | curseur en plus sur la ligne au-dessus |
| `editor:add-selection-below` | `alt-shift-down`, `ctrl-alt-down` | Sélection | curseur en plus sur la ligne en dessous |
| `editor:select-line` | `ctrl-l` | Sélection | sélectionner la ligne ; répété, descend |
| `editor:consolidate-selections` | `escape` | Sélection | ferme la barre de recherche si elle est ouverte, sinon une seule sélection (la première) |
| `find-and-replace:show` | `ctrl-f` | Rechercher | ouvrir la barre de recherche (la sélection sur une ligne devient le motif) |
| `find-and-replace:show-replace` | `ctrl-alt-f`, `ctrl-h` | Rechercher | idem, curseur dans le champ de remplacement |
| `project-find:show` | `ctrl-shift-f` | Rechercher | rechercher dans les fichiers du projet (sinon du dossier du fichier courant) ; aussi par clic droit sur un dossier de l'arborescence |
| `find-and-replace:find-next` | `f3` | Rechercher | occurrence suivante (reprise au début) |
| `find-and-replace:find-previous` | `shift-f3` | Rechercher | occurrence précédente (reprise à la fin) |
| `find-and-replace:find-next-selected` | `ctrl-f3` | Rechercher | la sélection (ou le mot sous le curseur) devient le motif, puis suivante |
| `find-and-replace:find-previous-selected` | `ctrl-shift-f3` | Rechercher | idem, vers le haut |
| `find-and-replace:use-selection-as-find-pattern` | `ctrl-e` | Rechercher | la sélection devient le motif |
| `find-and-replace:use-selection-as-replace-pattern` | `ctrl-shift-e` | Rechercher | la sélection devient le texte de remplacement |
| `find-and-replace:replace-next` | — | Rechercher | remplacer l'occurrence sélectionnée, passer à la suivante |
| `find-and-replace:replace-all` | — | Rechercher | tout remplacer (une seule annulation) |
| `find-and-replace:find-all` | — | Rechercher | une sélection par occurrence trouvée |
| `find-and-replace:toggle-case-option` | `ctrl-alt-c` | Rechercher | option : respecter la casse |
| `find-and-replace:toggle-whole-word-option` | `ctrl-alt-w` | Rechercher | option : mot entier |
| `find-and-replace:toggle-regex-option` | `ctrl-alt-/` | Rechercher | option : expression régulière |
| `tree-view:toggle` | `ctrl-\`, `ctrl-k ctrl-b` | Affichage | afficher/masquer l'arborescence |
| `terminal:toggle` | `ctrl-shift-t` | Affichage | montrer le terminal à droite des éditeurs (à la place de la page ouverte) et y aller ; s'il est visible, le cacher |
| `terminal:focus` | `alt-\``, `alt-²` | Affichage | passer de l'éditeur au terminal (montré au besoin) et retour |
| `agent:toggle` | `alt-shift-a` | Affichage | agent du projet à droite des éditeurs (à la place de la page ouverte), curseur dans la consigne ; s'il est visible, le cacher sans l'arrêter (voir « Agents ») |
| `app:code` | `ctrl-shift-i` | Affichage | revenir au code |
| `app:agents` | `ctrl-shift-a` | Affichage | passer du code aux agents opencode et inversement |
| `app:color` | | Affichage | couleur de l'appli affichée (cahier, agents) |
| `app-bar:toggle` | | Affichage | afficher ou cacher la barre des applis |
| `notebook:toggle` | `ctrl-shift-n` | Affichage | passer du code au cahier et inversement |
| `notebook:new-drawing` | `ctrl-alt-n` | Affichage | nouveau dessin (mode cahier) |
| `notebook:insert-drawing` | `ctrl-alt-e` | Affichage | nouveau dessin, inséré dans la note (mode cahier) |
| `notebook:todo` | `ctrl-alt-k` | Affichage | liste de tâches du cahier (mode cahier) |
| `notebook:follow-link` | `alt-enter` | Affichage | suivre le lien `[[…]]` sous le curseur (mode cahier) |
| `notebook:backlinks` | `ctrl-alt-b` | Affichage | notes qui mènent ici (mode cahier) |
| `notebook:table` | `ctrl-alt-g` | Affichage | tableau des fiches, ou retour aux notes (mode cahier) |
| `notebook:ai-rewrite` | `ctrl-alt-r` | Affichage | IA : réécrire la note (mode cahier, aussi au clic droit) : orthographe, clarté et mise en forme, d'après son modèle si elle a un `type:`. Proposition à droite, changements surlignés ; ctrl-entrée accepte (une seule annulation), échap refuse, `n` / `p` vont au changement suivant / précédent |
| `notebook:ai-draft` | `ctrl-alt-d` | Affichage | IA : rédiger la fiche (mode cahier, aussi au clic droit) d'après le texte collé dedans : en-tête rempli et sections du modèle (`type:` ou dossier) rédigées. Même validation que `notebook:ai-rewrite` |
| `notebook:export` | | Affichage | cahier en un seul fichier chiffré `.tar.gpg` (mode cahier) |
| `notebook:import` | | Affichage | remplacer le cahier par un export `.tar.gpg` |
| `ai:comment-selection` | — | — | IA : commenter la sélection (clic droit) ; voir « IA » |
| `ai:explain-selection` | — | — | IA : expliquer la sélection (clic droit) |
| `ai:check-selection` | — | — | IA : vérifier la sélection (clic droit) |
| `script:run` | `ctrl-shift-r` | Affichage | exécuter le script Python ou Bash de l'onglet dans le terminal, depuis son dossier ; enregistré d'abord s'il le faut. Interpréteur : ligne `#!` (options gardées), sinon `python3` ou `bash` ; un `.venv` ou `venv` à côté du script ou dans le projet remplace `python3`. Rien n'est lancé si le terminal est occupé |
| `git:graph` | `ctrl-shift-g` | Affichage | graphe Git du dépôt à droite des éditeurs (à la place des résultats de recherche) ; s'il est visible, le cacher. Dans la page : clic ou ↑↓ montre les modifications du commit (ligne « Modifications en cours » en tête), ctrl-c copie le commit, échap ferme |
| `git:switch-branch` | — | Affichage | changer de branche ou en créer une (aussi d'un clic sur la branche, dans la barre d'état) |
| `markdown-preview:toggle` | `ctrl-shift-m` | Affichage | aperçu de l'onglet Markdown à droite des éditeurs, mis à jour pendant la frappe ; s'il est visible, le cacher. Clic sur un lien : fichier du projet, titre ou adresse web ; échap ferme. Images du projet seulement (pas de SVG ni d'image distante). Pandoc : blocs `:::` signalés par un filet, `{width=…}` des images respecté. Code coloré selon le langage du bloc (```` ```python ````) ; sessions `>>>` reconnues sans langage |
| `git:changes` | `alt-shift-g` | Affichage | page des changements : fichiers modifiés et nouveaux (case : indexé), différences, message, commit (ctrl-entrée ; les hooks Git ne sont pas lancés). Clic dans les différences ou double-clic sur un fichier : l'ouvrir à la bonne ligne |
| `git-diff:move-to-next-diff` | `alt-g down` | Affichage | changement suivant dans le fichier |
| `git-diff:move-to-previous-diff` | `alt-g up` | Affichage | changement précédent |
| `git-diff:revert-hunk` | `ctrl-alt-z` | Affichage | rendre au bloc sous le curseur son texte de l'index (ctrl-z annule) |
| `pane:show-next-item` | `ctrl-pagedown` | Affichage | onglet suivant (ordre des onglets) |
| `pane:show-previous-item` | `ctrl-pageup` | Affichage | onglet précédent (ordre des onglets) |
| `pane:show-next-recently-used-item` | `ctrl-tab` | Affichage | onglet utilisé juste avant ; ctrl tenu, chaque tab remonte plus loin |
| `pane:show-previous-recently-used-item` | `ctrl-shift-tab` | Affichage | même parcours, en partant du plus ancien |
| `window:focus-pane-on-left` | `ctrl-k ctrl-left` | Affichage | aller à la colonne de gauche (deux fichiers côte à côte : clic droit dans l'arborescence, « Ouvrir à droite ») |
| `window:focus-pane-on-right` | `ctrl-k ctrl-right` | Affichage | aller à la colonne de droite |

Les touches de la colonne « Défaut » sont celles de Pulsar sous Linux ; s'y ajoutent
`ctrl-alt-up/down` (Sublime, VS Code), `alt-up/down` et `ctrl-h` (VS Code),
libres dans Inkwell.

Dans les champs de la barre de recherche (touches fixes, hors config) : entrée = suivant
(dans le champ de remplacement : remplacer puis suivant), maj-entrée = précédent,
alt-entrée = sélectionner toutes les occurrences, ctrl-entrée = tout remplacer.
En portée dossier : entrée = chercher dans les fichiers, ctrl-entrée = tout remplacer
(après confirmation). Dès qu'un remplacement est saisi, la page de résultats montre
l'aperçu (ancien texte barré, nouveau en vert).
Regex : syntaxe PCRE (celle de Perl, très proche de Pulsar), ligne par ligne dans l'onglet ; dans le remplacement, `$1`…`$9`, `$&`, `$$`,
et `\n`, `\t`, `\\`. ctrl-clic (hors config) ajoute un curseur, ou retire celui qui est sous la souris.
Une touche donnée à une commande est retirée des raccourcis internes de l'éditeur
(QScintilla) : ctrl-d ne duplique plus la ligne, ctrl-u ne met plus en minuscules, etc.

Dans l'éditeur (touches fixes, hors config) : tab déploie le snippet dont le préfixe
précède le curseur, puis passe au champ suivant ; shift-tab revient au précédent ; échap
ferme la liste de complétion ou termine le snippet avant de réduire les sélections.
Dans la liste de complétion : haut / bas, tab ou entrée = choisir, échap = fermer.

Dans l'arborescence : `f2` renomme, `suppr` met à la corbeille (touches fixes ; aussi au clic
droit, avec nouveau fichier et nouveau dossier).

Deux colonnes (code seulement) : clic droit sur un fichier, « Ouvrir à droite » l'ouvre dans la
colonne de droite, ou l'y déplace avec ses modifications s'il est déjà ouvert ; « Ouvrir à gauche »
le ramène. Un fichier n'est ouvert que d'un côté. Les commandes (enregistrer, chercher, exécuter,
ctrl-tab, ouvrir un fichier…) agissent dans la colonne du dernier curseur ; l'onglet courant de
l'autre est atténué. Une colonne vide disparaît. Les colonnes reviennent au lancement suivant.

Dans les popups de recherche floue (ctrl-p, ctrl-b, ctrl-shift-p ; touches fixes) :
haut / bas (en boucle), page haut / bas, entrée ou clic = choisir, échap = fermer. Le motif
ignore casse, accents et espaces ; les lettres n'ont pas à se suivre (`edtab` trouve
`EditorTabs.cpp`). Le projet est indexé au premier ctrl-p (sans `.git`, `build`,
`node_modules`…), puis réindexé en fond à chaque ouverture.

Dans le terminal (touches fixes, hors config) : toute frappe sans ctrl+shift va au shell
(ctrl-c, ctrl-d, ctrl-w, ctrl-p, échap, tab…), sauf les touches des pages de droite
(`terminal:toggle`, `terminal:focus`, `agent:toggle`, `git:changes`, `git:graph`, `markdown-preview:toggle`) et des
applis ; les combinaisons ctrl-shift restent à Inkwell (ctrl-shift-p, ctrl-shift-f…).
ctrl-shift-c / ctrl-shift-v : copier / coller. Ouvrir un autre dossier y emmène le shell (`cd`), s'il attend à l'invite.
`exit` ou ctrl-d ferme le panneau ; le
ctrl-shift-t suivant lance un nouveau shell. alt-² est la touche de alt-` en AZERTY.

Ajouter une commande = `MainWindow::registerCommands`, son raccourci dans
`KeymapManager::defaultBindings`, sa place dans `MainWindow::menuLayout`, et ce tableau.
