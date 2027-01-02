---
name: audit-securite
description: Audit de sécurité d'Inkwell (ik) — cherche les failles qu'un projet, un dépôt Git, un fichier ou une config piégés pourraient exploiter quand on les ouvre dans l'éditeur (exécution de commande via git, injection d'arguments, liens symboliques, écriture hors du projet, déni de service par regex ou gros fichier, séquences d'échappement du terminal, fuites dans les journaux), les prouve avec un dépôt ou fichier piège dans le bac à sable, et propose le correctif. À utiliser dès que l'utilisateur dit « faille », « sécurité », « audit de sécu », « est-ce dangereux d'ouvrir… », « /audit-securite », même sans cible précise. Pas pour les bugs ordinaires (voir chasse-bugs).
---

# Audit de sécurité — Inkwell

## Modèle de menace

Inkwell est une application locale, mono-utilisateur. L'attaquant n'a pas la main sur la
machine : il fournit **du contenu** que l'utilisateur ouvre — un dossier cloné, une archive,
un fichier joint, un `.git/` piégé, un cahier importé, un agent `.opencode/` livré avec un projet.

Deux sorties existent, seulement sur action de l'utilisateur : l'IA (`src/ai`, HTTP vers l'URL
de la config) et les agents (`src/opencode`, `opencode run` dans un terminal). La réponse du
modèle est elle aussi un contenu non fiable.
La question à chaque ligne : **« un contenu hostile peut-il faire exécuter quelque
chose, écrire hors de ce qu'on a choisi, lire ou envoyer ce qu'il ne devrait pas, ou
bloquer l'éditeur ? »**

Hors sujet : un attaquant qui a déjà le compte de l'utilisateur, la config
personnelle (`~/.config/…`) qu'il a écrite lui-même.

## 1. Cible

`$ARGUMENTS` : fichier, dossier, étape, ou rien → tout `src/`, en commençant par
`src/git`, `src/opencode`, `src/project`, `src/terminal`, `src/ai`, `src/config`, puis
`src/notebook` et `src/editor`.
Chercher dans `docs/ARCHITECTURE.md` les classes de la cible et dans `docs/CONFIG.md` d'où vient chaque
config : ne pas les lire en entier.

Sans cible, ou avec plusieurs surfaces : lancer un agent `auditeur` par surface dans le même message (git,
agents, fichiers et chemins, terminal, IA, cahier, config de projet…), chacune dans sa consigne. Prévenir
d'abord l'utilisateur si le quota est presque épuisé. Les auditeurs ne lancent rien : Claude prouve
ensuite **chaque** soupçon dans le bac à sable (section 3), un à la fois ; ce qu'il ne montre pas est
abandonné ou noté « plausible ».

## 2. Points de contrôle propres au projet

**Git lancé dans un dépôt inconnu (le plus critique)**
`git status`, `log`, `show`, `diff`, `switch` lisent `.git/config` du dépôt ouvert,
qui peut déclencher l'exécution de commandes :
- `core.fsmonitor`, `core.hooksPath` + hooks (`post-checkout` lors d'un `switch`),
  `core.pager`, `core.editor`, `diff.external`, `diff.<x>.textconv`,
  `filter.<x>.smudge/clean/process` (déclenchés par `.gitattributes` lors d'un `switch`
  ou d'un `status`), `core.sshCommand`, `credential.helper`.
- Vérifier pour **chaque** appel : `--no-ext-diff`, `--no-textconv`,
  `-c core.fsmonitor=false`, `-c core.hooksPath=/dev/null` là où c'est pertinent,
  `GIT_TERMINAL_PROMPT=0`, pas de pager (`--no-pager` ou `GIT_PAGER=cat`).
- `safe.directory` : ne pas le contourner (pas de `-c safe.directory=*`).
- Changer de branche exécute des hooks et des filtres : l'utilisateur doit l'avoir
  demandé explicitement, et c'est à documenter.

**Injection d'arguments**
- Tout nom venu du dépôt ou de l'utilisateur (branche, chemin, hash) passé à git doit
  être séparé des options : `--end-of-options` ou `--`. Une branche nommée
  `--upload-pack=…` ou `-c…` ne doit jamais devenir une option.
- `QProcess` avec liste d'arguments (jamais une ligne passée à `sh -c`).
- Hash de commit : valider `^[0-9a-f]{4,64}$` avant de le passer.

**Fichiers et chemins**
- Liens symboliques dans l'arborescence : qui pointent hors du projet (`/etc`, `~/.ssh`),
  ou en boucle (indexation infinie). La recherche dans les fichiers les suit-elle ?
- Sauvegarde : écrire à travers un lien symbolique vers un fichier sensible ;
  fichier temporaire prévisible dans `/tmp` ; permissions élargies (un fichier `0600`
  qui redevient `0644`) ; `QSaveFile` plutôt qu'une écriture directe.
- Chemins venant de la ligne de commande ou de résultats git avec `..`, `\n`, octets
  non UTF-8.

**Déni de service par contenu**
- Fichier énorme, ligne unique de plusieurs Mo, fichier binaire, `/dev/zero`, FIFO
  (ouverture qui bloque), fichier spécial dans le projet.
- Expressions régulières de l'utilisateur (`SearchPattern`) sur gros fichiers :
  retour arrière catastrophique (`(a+)+$`) — y a-t-il une limite, une annulation, un fil
  séparé ? Idem pour les globs d'exclusion.
- Dépôt avec des centaines de milliers de commits ou de fichiers : le graphe et
  l'index se chargent-ils par morceaux, sans geler l'interface ?
- JSON de config ou de snippets profondément imbriqué ou gigantesque.

**Terminal (QTermWidget)**
- Séquences d'échappement d'un `cat fichier-piège` : titre de fenêtre réinjecté,
  OSC 52 (presse-papiers), liens OSC 8 cliquables vers `file://` ou commandes.
- Répertoire de départ, variables d'environnement transmises au shell.

**IA (`src/ai`)**
- Clé d'API : jamais dans un message, un journal ou une redirection suivie ; URL en `http` hors machine locale.
- Texte envoyé : seulement la sélection ou la note demandée. Réponse énorme ou piégée (HTML,
  liens, images distantes dans l'aperçu Markdown) ; jamais appliquée sans l'action de l'utilisateur prévue.

**Agents (`src/opencode`)**
- Un agent venu du projet ouvert ne se lance jamais seul ; ses permissions, son modèle et ses accès hors
  du dossier sont montrés avant. Peut-il en cacher (YAML ambigu, clé en double, caractères invisibles) ?
- Nom d'agent, dossier et consigne passés comme arguments, jamais interprétés par un shell ; `auth.json` jamais lu.

**Export et import du cahier (`NotebookArchive`, `NotebookTransfer`)**
- Archive piégée : `..`, chemin absolu, lien symbolique, fichier spécial, bombe de décompression.
- Phrase de passe : ni en argument de commande, ni dans un fichier, ni dans un journal.

**Affichage**
- Texte du dépôt (messages de commit, noms de branche) affiché dans un widget qui
  interprète le HTML (`QLabel` en `Qt::AutoText`, infobulles) : forcer `Qt::PlainText`
  ou échapper avec `toHtmlEscaped()`.

**Config de projet**
- Si une config ou des snippets peuvent venir **du projet ouvert** et non de
  `~/.config` : quelles clés peuvent lancer une commande, changer un chemin, un shell ?

**Journaux**
- Contenu de fichiers, variables d'environnement ou jetons écrits dans les traces
  (`qDebug`, fichier de trace de `valider.sh`).

## 3. Prouver dans le bac à sable

Construire le piège dans le dossier temporaire de la session (jamais dans le dépôt
`ik` lui-même), puis l'ouvrir hors écran :
```
piege=$(mktemp -d -p "<dossier temporaire de la session>")   # jamais /tmp nu
git -C "$piege" init -q
echo x > "$piege/a"; git -C "$piege" add a; git -C "$piege" commit -qm init
git -C "$piege" config core.fsmonitor "touch $piege/PWNED; false"   # après le commit
# Pas --quit-after-start : il quitte avant que git tourne. HOME isolé : ta config git intacte.
HOME="$piege.home" QT_QPA_PLATFORM=offscreen timeout 6 ./build/ik "$piege"
test -e "$piege/PWNED" && echo "FAILLE : commande exécutée"
```
La charge utile se limite toujours à **créer un fichier témoin** dans le piège — jamais
de réseau, jamais rien hors du dossier temporaire.

Quand c'est possible, transformer la preuve en test Qt Test (dépôt piège créé dans un
`QTemporaryDir`) pour qu'il serve de non-régression.

## 4. Rapport

L'utilisateur lit souvent sur téléphone : pas de tableau. Une fiche par faille, de la plus grave à la moins grave :

```
1. [gravité] Faille en une phrase
   src/…/Fichier.cpp:123
   Piège : le contenu hostile nécessaire.
   Effet : ce qu'il obtient.
   Preuve : fichier témoin créé, test tst_xxx::cas, ou « plausible » et pourquoi.
```

Gravité :
- **Critique** : exécution de commande à la simple ouverture d'un dossier.
- **Haute** : exécution ou écriture hors du projet après une action banale
  (changer de branche, sauvegarder, cliquer un lien).
- **Moyenne** : lecture hors du projet, gel durable de l'éditeur.
- **Basse** : défense en profondeur, fuite mineure.

Dire aussi ce qui a été vérifié **et trouvé sain**, pour que l'audit soit relisible.

## 5. Corriger (seulement sur demande)

- Correctif minimal, centralisé si possible (ex. une seule fonction qui construit
  les arguments communs de git, déjà amorcée par `common()` dans `GitBranches`).
- Test de non-régression avec le piège, `scripts/valider.sh` vert.
- Entrée datée dans `docs/JOURNAL.md`, et `docs/ARCHITECTURE.md` si une règle de
  sécurité devient une décision du projet (ex. « tout appel git passe par … »).
- Pas de commit sans demande.
