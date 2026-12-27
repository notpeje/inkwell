# Versions d'Inkwell

Une section par version publiée, la plus récente en haut, sous la forme
`## vX.Y.Z — AAAA-MM-JJ`. Rédigée par le skill `/release` ; la section du tag devient
le texte de la Release GitHub (`.github/workflows/release.yml`).

## v0.12.0 — 2026-12-27

Lancer un agent opencode sans quitter son code.

**Nouveau**
- Page « Agent » à droite des éditeurs (`alt-shift-a`) : choisir un agent du projet, lire ses règles, lui donner une
  consigne et suivre son terminal. Entrée le lance à la racine du projet.
- C'est la même exécution que dans l'appli Agents : lancée d'un côté, elle se suit et s'arrête de l'autre. Fermer la page
  n'arrête rien ; un message annonce la fin.
- Les raccourcis des pages de droite et des applis marchent aussi depuis les terminaux.

**Changé**
- `ctrl-shift-a` ouvre les agents et, une deuxième fois, revient au code, comme `ctrl-shift-n` pour le cahier.
- Le terminal s'ouvre avec `ctrl-shift-t` seulement : `` ctrl-` `` et `ctrl-²` sont retirés, ainsi que `alt-shift-c` pour
  revenir au code (`ctrl-shift-i`). Ils peuvent être remis dans `config.json`.

**Correctifs**
- Un raccourci sans commande, avec ctrl ou alt, n'écrit plus son caractère dans le fichier.
- Un agent dont le fichier disparaît (autre branche Git) ou est désactivé pendant qu'il travaille reste visible et peut
  être arrêté.
- Un agent renommé puis relancé est annoncé sous son nouveau nom.

## v0.11.1 — 2026-12-27

**Correctif**
- Fermer l'onglet où l'on tape (`ctrl-w` ou la croix) rend le curseur à celui qui s'affiche : on continue d'écrire sans
  avoir à cliquer dedans.

## v0.11.0 — 2026-12-26

Deux fichiers côte à côte, et des couleurs plus reposantes.

**Nouveau**
- Deux colonnes : clic droit sur un fichier de l'arborescence, « Ouvrir à droite » l'affiche à côté de l'autre. S'il est
  déjà ouvert, il change de colonne avec ses modifications et son historique ; « Ouvrir à gauche » le ramène.
- `ctrl-k ctrl-left` et `ctrl-k ctrl-right` passent d'une colonne à l'autre. Enregistrer, chercher ou exécuter agit dans
  celle où se trouve le curseur. Les deux colonnes reviennent au lancement suivant.
- Trois thèmes sombres sans blanc pur, aux couleurs douces : Minuit (bleu nuit), Chocolat (brun) et Sous-bois (vert). Il y
  a maintenant 20 thèmes.

**Changé**
- Couleurs de départ : Minuit pour le code, Chocolat pour le cahier, Sous-bois pour les agents. Celles déjà écrites dans
  `config.json` ne changent pas. Pour passer aux nouvelles : clic sur le nom du thème ou de la couleur dans la barre d'état.
- La couleur « Chocolat » proposée pour le cahier et les agents devient ce nouveau thème. L'ancien brun, s'il est déjà
  choisi, est gardé sous son code, `#40291b`.

**Correctifs**
- La molette ne déplace plus le curseur d'un éditeur à l'autre.
- Quitter un onglet pendant son analyse n'empêche plus le linter de la refaire au retour.

## v0.10.0 — 2026-12-25

Inkwell parle maintenant cinq langues.

**Nouveau**
- Interface en français, anglais, espagnol, allemand et italien : menus, messages, `config.json` commenté, modèles du
  cahier et `ik --doctor`. Les traductions n'ont pas encore été relues par des personnes dont c'est la langue maternelle :
  signaler ce qui sonne faux.
- La langue est celle du système, ou l'anglais si Inkwell ne la connaît pas. Pour en choisir une autre : `"language"` dans
  `config.json` (`"fr"`, `"en"`, `"es"`, `"de"`, `"it"`), prise en compte au prochain lancement.
- Un cahier commencé dans une langue s'ouvre dans une autre. Les fichiers déjà créés ne sont jamais retraduits.
- Site : <https://notpeje.github.io/inkwell/>, la présentation et le guide d'utilisation, dans les cinq langues, avec des
  exemples d'agents opencode à copier.

**Changé**
- Encre est le thème du code au départ, à la place de Dracula. Un thème déjà choisi dans `config.json` ne change pas.
- Le paquet recommande `qt6-translations-l10n`, pour les boutons des dialogues de Qt dans la langue choisie.

**Sécurité**
- Le code source est public. Une faille se signale en privé, comme l'explique `SECURITY.md`.

## v0.9.2 — 2026-12-24

Mise à jour conseillée à qui lance des agents avec la 0.9.1.

**Correctifs**
- Agents : la réponse d'un agent disparaissait dès qu'il avait fini. Elle reste maintenant à l'écran, qu'il réussisse,
  échoue ou soit arrêté.
- Debian testing : arrêter un agent, ou perdre brutalement le shell du terminal, n'ouvre plus de boîte de dialogue.

## v0.9.1 — 2026-12-24

Le mail et les transferts de fichiers, arrivés en 0.8, sont retirés : ils sortaient du rôle d'un éditeur. Une appli pour
les agents [opencode](https://opencode.ai) prend leur place. Elle est neuve : l'essayer d'abord sur un petit dépôt Git.

**Nouveau**
- Agents (`ctrl-shift-a`) : les fichiers d'opencode à gauche, leur texte au milieu, leur exécution à droite. On y trouve
  les agents valables partout et ceux du projet ouvert.
- Un agent se lance dans un ou plusieurs dossiers, chacun dans son terminal : un seul agent par dossier, quatre en tout.
  « Ouvrir » montre ensuite les changements Git du dossier dans le code.
- Ses règles sont résumées avant de le lancer, et un avertissement dit s'il peut agir hors de son dossier.
- « Nouvel agent… » crée un agent qui ne peut ni sortir de son dossier, ni en appeler d'autres.
- `ctrl-shift-i` ramène au code, en plus d'`alt-shift-c`.

**Retiré**
- Mail et transferts, avec leurs thèmes et leurs raccourcis. `curl` n'est plus demandé.
- Les sections `servers` et `mail` de `config.json` sont ignorées, mais pas effacées : les supprimer à la main, elles
  peuvent contenir des mots de passe en clair.

**Correctifs**
- Un terminal dont le shell est tué brutalement se ferme, au lieu de rester affiché comme s'il marchait.

## v0.8.1 — 2026-12-23

Mise à jour conseillée à qui lit son mail dans Inkwell 0.8.0.

**Sécurité**
- Mail : un message piégé (HTML très imbriqué, objet ou en-têtes démesurés, ligne géante) ne fige plus la fenêtre. Un
  texte trop long est coupé, et c'est indiqué.
- Mail : un serveur qui répond sans fin ne remplit plus la mémoire, la connexion est fermée.
- Transferts : la réception s'arrête si le serveur envoie bien plus que la taille annoncée, au lieu de remplir le disque.
- Transferts : une liste de fichiers piégée ne fige plus la fenêtre.
- Noms de fichiers distants, noms d'expéditeurs et objets : les caractères invisibles qui inversent le sens de lecture
  (« exe.pdf » pour « fdp.exe ») sont refusés ou retirés.

## v0.8.0 — 2026-12-23

Deux applis rejoignent le code et le cahier : les transferts de fichiers et le mail. Toutes deux sont neuves :
les essayer d'abord sur des fichiers et une boîte sans enjeu.

**Nouveau**
- Une barre à gauche passe du code au cahier, aux transferts et au mail (`alt-shift-c`, `ctrl-shift-n`, `alt-shift-t`,
  `alt-shift-m`). `"appBar": false` la cache.
- Transferts en SFTP, FTPS ou FTP : deux volets, dossiers compris, file d'attente. Un fichier distant s'ouvre dans
  l'éditeur et repart au serveur à chaque enregistrement. Serveurs à décrire dans `servers` de `config.json`.
- Mail : une boîte, lue en IMAP, envoi en SMTP. Lire, filtrer, écrire, répondre, joindre, mettre à la corbeille.
  Compte à décrire dans `mail` de `config.json`.
- Une couleur par appli, à choisir d'un clic dans la barre d'état ; la couleur libre reste lisible.
- La version d'Inkwell est affichée en bas à droite.

**Correctifs**
- Disque plein : « Tout remplacer » dans un dossier ne tronque plus les fichiers, et une copie de secours incomplète
  ne remplace plus la bonne.
- Plantage possible en fermant la fenêtre pendant une réponse de l'IA.
- Recherche dans un fichier minifié : beaucoup moins de mémoire. Fichier plein d'erreurs soulignées et longues listes
  de tâches : plus de blocage.
- Une liste de tâches illisible est annoncée et montrée comme texte.
- Réécriture par l'IA lancée depuis les résultats de recherche : l'aperçu ne s'ouvre plus à côté.

**Sécurité**
- Les mots de passe des serveurs et du mail sont écrits en clair dans `config.json` : « Mes serveurs… » et « Mon
  compte… » le réservent à son propriétaire, et un avertissement s'affiche si d'autres peuvent le lire. Ne pas le publier.
- FTP simple : mot de passe et fichiers passent en clair sur le réseau. Préférer SFTP ou FTPS.

## v0.7.1 — 2026-12-19

**Correctifs**
- Cahier : la complétion des liens (`[[` et `![[`) ne propose plus la liste de tâches, qui ne s'insère pas
  dans une note.

## v0.7.0 — 2026-12-19

Le cahier a sa liste de tâches.

**Nouveau**
- Une liste de tâches dans le cahier, `Tâches.todo` à sa racine, toujours présente : `ctrl-alt-k` l'ouvre. Elle
  s'affiche comme une page et s'enregistre toute seule ; le fichier reste du JSON lisible ailleurs.
- Ajouter : un petit tag facultatif (6 caractères au plus) puis le texte, entrée pour valider ; tab passe de
  l'un à l'autre. Le tag s'affiche en pastille de couleur devant le texte.
- Chaque tâche montre sa date de création, et « début → fin » une fois faite (JJ/MM/AAAA).
- Cocher d'un clic sur le rond ou avec espace ; les tâches faites passent en bas, repliées.
- Modifier (crayon, `F2`, double-clic) ouvre le tag et le texte sur la ligne ; la corbeille ou suppr
  supprime ; glisser ou `ctrl-haut` / `ctrl-bas` réordonne ; `ctrl-z` annule ; coller plusieurs lignes ajoute
  une tâche par ligne.
- Rechercher (`ctrl-f`) dans le texte des tâches, sans casse ni accents.
- Filtrer par tag (une pastille à la fois) et par période : cette semaine, ce mois, cette année ou « du … au … »,
  qui montre les tâches en cours pendant la période. Recherche, tag et période se cumulent.

**Correctifs**
- Rédaction de fiche par l'IA : deux dates à la suite, ou une date et une heure à points, ne sont plus prises
  pour un numéro de téléphone perdu (fiche correcte qui était refusée).

## v0.6.2 — 2026-12-18

L'IA entre dans le cahier, toujours avec validation : rien n'est remplacé sans accord.

**Nouveau**
- Réécrire une note par l'IA (`ctrl-alt-r`, aussi au clic droit) : orthographe, grammaire, clarté et mise en
  forme. Une fiche suit son modèle (propriétés et sections dans son ordre) ; les autres notes sont mises en forme
  librement.
- Rédiger une fiche d'après un texte collé (`ctrl-alt-d`) : coller un mail, une signature ou des notes de réunion
  dans une fiche Contact ou Projet, et l'IA remplit l'en-tête (téléphone, mail, échéance…) et rédige les sections
  du modèle. Une note faite à la main dans `Contacts` ou `Projets` trouve son modèle par son dossier. Le tableau
  des fiches (`ctrl-alt-g`) se remplit ainsi tout seul.
- La proposition s'ouvre à droite, à la place de l'aperçu, changements surlignés des deux côtés : `ctrl-entrée`
  accepte (un seul `ctrl-z` revient en arrière), `échap` refuse, `n` / `p` vont au changement suivant / précédent.
- Garde-fou : une proposition qui perd une valeur de l'en-tête, un lien `[[…]]`, un tag, une adresse web, une
  case à cocher, une adresse mail ou un numéro de téléphone est refusée d'office, de même qu'une réécriture qui
  résume la note.
- Même IA que pour le code (section `ai`) ; les notes ne partent qu'au moment de la commande, vers `ai.url`.

## v0.6.1 — 2026-12-18

La 0.6.0 n'a pas été publiée : sa compilation sur GitHub a été interrompue. La 0.6.1 la remplace, avec toutes
ses nouveautés décrites plus bas (cahier sous LUKS, export chiffré par gpg) et les correctifs qui suivent.
**Cahier protégé par un mot de passe avec la 0.5 : lire « Migration » dans la section 0.6.0 avant de mettre à jour.**

**Sécurité**
- Export du cahier : la copie en clair qui précède le chiffrement passait par le dossier du fichier exporté,
  souvent une clé USB, où un fichier effacé reste lisible. Elle reste maintenant sur le disque du cahier.
- Import du cahier : un petit fichier piégé ne peut plus remplir le disque une fois déchiffré (gpg compresse).
  L'import s'arrête avec le message « Archive trop grande pour la place libre ».

**Correctif**
- Un cahier contenant un lien symbolique ne s'exporte plus en un fichier impossible à réimporter : l'export
  s'arrête tout de suite et nomme le fichier en cause.

## v0.6.0 — 2026-12-18

Le chiffrement du cahier change de place : c'est maintenant le rôle du disque (LUKS), plus d'Inkwell.
**À lire avant de mettre à jour si le cahier est protégé par un mot de passe** (voir « Migration »).

**Changé**
- Inkwell ne chiffre plus le cahier : les notes sont des fichiers Markdown ordinaires, à protéger par un
  disque chiffré (LUKS, proposé à l'installation de Debian et d'Ubuntu) et en verrouillant l'écran.
- Retirés : le coffre `gocryptfs`, le verrouillage (`ctrl-alt-v`, désormais libre, et après inactivité),
  le mot de passe dans le trousseau, les commandes « Chiffrer le cahier » et « Changer le mot de passe ».
- Les réglages `lockAfterMinutes` et `keyring` sont ignorés : une ancienne configuration se charge sans erreur.

**Nouveau**
- « Exporter le cahier (chiffré)… » : tout le cahier en un seul fichier `.tar.gpg` (AES-256), protégé par une
  phrase de passe demandée deux fois et gardée nulle part. Pratique pour une sauvegarde ou un autre ordinateur.
- « Importer un cahier exporté… » le remet en place, après avoir comparé les dates des dernières notes, et garde
  l'ancien cahier à côté (`….ancien-DATE`).
- Lisible sans Inkwell : `gpg -d cahier.tar.gpg | tar -x -C <dossier vide>`.
- Le paquet suggère `gnupg` à la place de `gocryptfs` et `libsecret-tools` ; `ik --doctor` le vérifie.

**Migration** (cahier chiffré avec la 0.5)
- Avant ou après la mise à jour, monter le coffre une dernière fois : `gocryptfs <coffre> <dossier vide>`,
  recopier les notes sur le disque chiffré (`cp -a`), puis régler `notebook.path` sur la copie.
- Supprimer l'ancien coffre seulement une fois les notes vérifiées.

## v0.5.1 — 2026-12-17

La 0.5.0 n'a pas été publiée : sa compilation sur GitHub a échoué. La 0.5.1 la remplace, avec
toutes ses nouveautés et ses correctifs de sécurité, décrits plus bas.

**Correctif**
- Tableaux de fiches : les nombres sont de nouveau triés par valeur (9 avant 10) sur un système
  réglé sans langue. Les autres langues n'étaient pas touchées.

## v0.5.0 — 2026-12-17

Mise à jour conseillée à tous : elle corrige des failles de sécurité présentes dans la 0.4.0.

**Sécurité**
- Ouvrir un dépôt Git piégé pouvait suffire à exécuter une commande. Trois pièges de ce genre sont
  désormais bloqués.
- Dans un clone partiel (`git clone --filter`), afficher un ancien commit ou changer de branche peut
  maintenant échouer s'il manque des objets : passer alors par le terminal.

**Nouveau : le cahier** (ctrl-shift-n)
- Des notes Markdown dans leur propre dossier, à part du code, enregistrées toutes seules, avec
  l'aperçu à droite. Le cahier suit d'une fenêtre à l'autre.
- Liens `[[…]]` entre les notes, avec complétion ; renommer une note dans Inkwell met les liens à jour.
  ctrl-alt-b liste les notes qui mènent à celle-ci.
- Dessins à main levée (ctrl-alt-n), au format Excalidraw, visibles dans l'aperçu des notes.
- Modèles de notes (ctrl-n) : Contact et Projet sont fournis, les autres sont à créer librement.
- Tableaux de fiches (ctrl-alt-g) : une ligne par note, une colonne par propriété, à modifier sur place.
- Chiffrement par mot de passe, en option, avec le paquet `gocryptfs`. Il est récent : garder une copie
  de ses notes ailleurs.

**Gros fichiers**
- Frappe nettement plus rapide dans un fichier d'une seule ligne géante (JSON minifié), défilement
  plus fluide dans les très gros journaux.
- La mémoire des onglets fermés est rendue au système.

**Correctif**
- Une expression régulière coûteuse ne fige plus l'éditeur et ne le fait plus planter. Une ligne trop
  longue à analyser est ignorée.

**Documentation**
- Présentation et guide d'utilisation : `docs/presentation.html`, dans le dépôt.

## v0.4.0 — 2026-12-16

**Nouveau : quatre thèmes propres à Inkwell**
- Encre : bleu nuit, calme, mots-clés bleu encre.
- Papier : sa version claire, sur fond ivoire.
- Braise : sombre et chaud, terracotta et ambre.
- Vice : nuit violette, rose néon et turquoise.

**Nouveau : changer de thème d'un clic**
- Le nom du thème est dans la barre d'état ; un clic ouvre la liste. Aussi dans le menu Affichage
  et la palette de commandes (« Choisir le thème… »).
- Le choix s'applique aussitôt, terminal compris, et s'écrit dans `config.json` sans toucher au
  reste du fichier ni à ses commentaires.
- Dracula reste le thème par défaut.

**Correctif**
- Les coins du terminal sont de nouveau arrondis.

## v0.3.0 — 2026-12-16

**Nouveau : exécuter le script** (ctrl-shift-r)
- Enregistre puis lance le script Python ou Bash de l'onglet dans le terminal, depuis son
  dossier. La ligne `#!` est respectée ; un `.venv` ou `venv` du script ou du projet est utilisé.
- Le terminal s'ouvre maintenant à droite des éditeurs, comme les autres pages.

**Nouveau : aperçu Markdown** (ctrl-shift-m)
- À droite du texte, mis à jour pendant la frappe : code coloré, tableaux, images du projet. Les
  commentaires HTML et les marques de Pandoc (`:::`, `{width=…}`) n'encombrent plus la lecture.
  Aucun accès au réseau.

**Nouveau : relire et commiter ses changements** (alt-shift-g)
- Lignes ajoutées, modifiées et supprimées dans la marge ; alt-g ↓ / ↑ d'un changement à l'autre,
  ctrl-alt-z annule un bloc.
- Page des fichiers modifiés : différences, choix des fichiers, message et commit. Les hooks Git
  du dépôt ne sont pas lancés.

**Nouveau : erreurs soulignées** en Python (`ruff`) et Bash (`shellcheck`), s'ils sont installés
- Message au survol, f8 / shift-f8 pour passer de l'une à l'autre.

**Nouveau : se déplacer et gérer ses fichiers**
- ctrl-r : fonctions et classes du fichier ; ctrl-g : aller à la ligne ; `ik fichier:42`.
- Arborescence : créer, renommer (f2), mettre à la corbeille (suppr).

**Ne rien perdre**
- Textes non enregistrés proposés après un plantage ; projet et onglets rouverts au lancement
  (`editor.restoreSession`).
- Fichiers Latin-1 et Windows-1252 lus et enregistrés dans leur encodage (ctrl-shift-u pour en
  changer).

**Aussi**
- `ik --doctor` vérifie l'installation et dit quoi installer.
- Snippets Python revus pour Python 3.13.

**Retiré** : la lecture des mails. La section `mail` de `config.json` est ignorée : la supprimer,
elle peut contenir un mot de passe.

**Correctifs**
- Un fichier qui n'est pas en UTF-8 perdait ses accents à l'enregistrement.
- Plantage quand la liste de complétion s'ouvrait avec le curseur hors de l'écran.
- Un fichier ouvert réécrit sans cesse faisait grossir la mémoire.

**Sécurité** (mise à jour conseillée)
- Un dépôt Git piégé pouvait faire exécuter une commande à l'affichage d'un commit ou des
  modifications en cours dans le graphe Git.
- Un dossier au nom piégé pouvait taper une commande dans le terminal déjà ouvert, en l'ouvrant
  comme projet.

## v0.2.0 — 2026-12-15

**Nouveau look**
- Panneaux arrondis et séparés, barres de défilement fines, menus et boutons plats, avec tous
  les thèmes.
- Plus de barre de menus : le bouton ☰ en haut de l'arborescence, ou la touche Alt. Les
  raccourcis ne changent pas.
- Arborescence plus calme : le fichier ouvert ressort, l'état Git est un point de couleur à
  droite du nom.
- Palette de commandes et fenêtres de recherche plus lisibles, une ligne par élément.
- Graphe Git : sujet et date courte sur chaque ligne ; commit, date et auteur au-dessus des
  modifications.
- Résultats de recherche avec le nombre d'occurrences par fichier ; mails sur deux lignes, un
  point pour les non lus ; code mis en valeur dans les réponses de l'IA.
- Terminal de la couleur de l'arborescence, avec des marges.
- Nouvelle icône : une goutte d'encre.

**Nouveau : connexion des mails dans la barre d'état**
- Un indicateur à côté de celui de l'IA ; un clic ouvre la page des mails. Il ne se connecte
  jamais de lui-même. Les mails restent à l'essai.

**Police du code**
- JetBrains Mono est prise par défaut si elle est installée (`fonts-jetbrains-mono`), sinon la
  police du système. `editor.fontFamily` garde la priorité.
- Taille par défaut : 10 au lieu de 11. Un `config.json` existant garde la sienne.

**Correctifs**
- Au démarrage, « Prêt » ne s'écrit plus par-dessus le chemin du fichier.

**Compilation** : Qt 6.6 au minimum.

## v0.1.4 — 2026-12-15

**Nouveau : réindenter** (ctrl-alt-i, ou Édition → Réindenter)
- Remet l'indentation d'aplomb sur les lignes sélectionnées, sinon sur tout le fichier, sans
  outil à installer ; ctrl-z annule d'un coup.
- D'après les blocs : C, C++, Java, JavaScript, JSON, CSS, Bash, CMake, HTML et XML.
- Python, YAML et Ansible : les niveaux existants deviennent réguliers. Si la structure
  risquait de changer, rien n'est modifié et un message le dit.
- Seuls les blancs de début de ligne changent : contenu des chaînes et des heredocs intact,
  alignements faits à la main gardés. Largeur réglée par `tabWidth` et `softTabs` (toujours
  2 espaces en YAML).

**Nouveau : lire ses mails (essai, lecture seule)** (ctrl-shift-m)
- Une boîte IMAP dans une page à droite des éditeurs : dossiers, 100 derniers messages,
  message choisi. Rien n'est modifié sur le serveur.
- Réglage dans la section `mail` de `config.json` (à ajouter à la main dans un fichier déjà
  créé, voir `docs/CONFIG.md`). Sans serveur, les mails restent désactivés ; la connexion ne
  se fait que page ouverte.
- Fonction encore à l'essai : testée avec un serveur simulé, pas avec une vraie boîte.

**Correctifs**
- JavaScript : les textes entre `` ` `` sont colorés comme des chaînes, aussi sur plusieurs
  lignes.

**Sécurité**
- `config.json` est créé lisible par vous seul ; avertissement si un fichier qui contient un
  mot de passe de messagerie est lisible par d'autres (il y est écrit en clair).
- Mails : certificat invalide refusé ; messages montrés en texte brut, sans image distante ni
  lien cliquable.

## v0.1.3 — 2026-12-14

**Nouveau : l'IA dans l'éditeur** (toute API compatible OpenAI : OpenAI, Mistral, Ollama,
LM Studio…)
- Réglage dans la section `ai` de `config.json` : `url`, `model`, `apiKey`. Sans modèle,
  l'IA reste désactivée et rien n'est envoyé ; rien ne part non plus sans action de votre
  part.
- Clic droit sur une sélection → **IA : commenter** : le code revient avec des commentaires
  en français, dans la syntaxe du langage de l'onglet ; ctrl-z annule d'un coup. Si le code
  change pendant la requête, la réponse est écartée.
- **IA : expliquer** : explication de la sélection dans une page à droite des éditeurs.
- **IA : vérifier** : bugs et risques de la sélection (logique, cas limites, erreurs à
  l'exécution, failles), avec la ligne, la gravité et une correction proposée.
- Le clic droit dans l'éditeur ne propose plus que ces commandes IA (couper, copier,
  coller… restent au clavier). Aussi dans la palette de commandes (ctrl-shift-p). Une
  requête à la fois.
- Barre d'état : état de l'IA (non configurée, prête, en cours, erreur avec son message) ;
  un clic teste la connexion et la présence du modèle.

**Sécurité**
- La clé d'API n'apparaît dans aucun message ; aucune redirection n'est suivie, pour
  qu'elle ne parte pas vers un autre serveur.
- Les réponses de l'IA s'affichent sans interpréter de HTML ni suivre de lien.

## v0.1.2 — 2026-12-13

**Correctifs**
- `config.json` modifié avec un autre éditeur ou un script est maintenant relu de lui-même :
  le thème et les réglages s'appliquent aussitôt, sans passer par Inkwell. Même chose pour
  `snippets.json` (y compris quand il vient d'être créé).
- Un enregistrement de ces fichiers dans Inkwell ne les relit plus qu'une seule fois.
- L'en-tête du `config.json` généré dit qu'un enregistrement fait ailleurs compte aussi.

**Sécurité**
- Analyse CodeQL du code C/C++ et OpenSSF Scorecard ajoutées à l'intégration continue
  (actives au passage du dépôt en public).

## v0.1.1 — 2026-12-13

**Nouveau**
- 11 thèmes intégrés : Dracula (nouveau thème par défaut), One Dark, One Light, Monokai,
  Nord, Gruvbox (sombre et clair), Solarized (sombre et clair), Tokyo Night, GitHub Light.
  Se choisit par `"theme"` dans config.json ; la liste figure dans le fichier généré et
  dans la documentation de la configuration.
- Le terminal intégré prend les couleurs du thème et suit son changement
  (`terminal.colorScheme` reste prioritaire).
- Les thèmes clairs teintent aussi toute la fenêtre, pas seulement l'éditeur.
- Un nom de thème inconnu donne un avertissement qui le nomme, puis le thème par défaut.

**Correctifs**
- Plus de gel de l'interface pendant les commandes git (statut, historique, branches)
  sur un disque lent : elles ne bloquent plus jamais la fenêtre.
- Plus de message « QProcess: Destroyed while process is still running » en quittant
  pendant un rafraîchissement git.

## v0.1.0 — 2026-12-13

Première version publiée.

**Nouveau**
- Éditeur léger en Qt 6 et QScintilla, sans moteur web : onglets, arborescence du projet
  avec icônes, thème sombre ou clair, fonctionne en déport d'écran.
- Coloration de Python, Java, C/C++, Bash, JavaScript, JSON, YAML (et Ansible), Markdown,
  SQL, HTML, CSS, XML, TOML, INI, CMake, Makefile ; choix du langage avec ctrl-shift-l.
- Multi-curseur, opérations de ligne, commentaires, raccourcis de Pulsar modifiables.
- Rechercher / remplacer (regex), recherche dans les fichiers du projet avec aperçu.
- Recherche floue de fichiers (ctrl-p), d'onglets (ctrl-b), palette de commandes
  (ctrl-shift-p).
- Snippets de Pulsar et complétion pendant la frappe, snippets personnels.
- Terminal intégré (ctrl-shift-t).
- Fichiers surveillés : rechargés s'ils changent sur le disque, bandeau en cas de conflit.
- Barre d'état : curseur, fins de ligne, encodage, langage, mémoire, branche Git (changement
  de branche d'un clic).
- Git : statut des fichiers dans l'arborescence, graphe des commits et des modifications
  en cours (ctrl-shift-g).
- `ik` sans argument ouvre le dossier courant comme projet.

**Sécurité**
- Ouvrir un dossier ou un dépôt piégé ne lance aucune commande : filtres et réglages git
  du dépôt neutralisés (sous-modules compris), liens symboliques et fichiers spéciaux
  écartés, infobulles affichées en texte brut.
