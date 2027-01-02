---
name: chasse-bugs
description: Chasse aux bugs dans Inkwell (ik) — relit le code C++/Qt d'un fichier, d'un dossier, d'une étape ou du diff en cours pour trouver de vrais défauts (plantages, fuites, signaux mal branchés, cas limites, courses avec QProcess/QFileSystemWatcher, régressions), les prouve par un test Qt Test qui échoue, puis propose ou applique le correctif. À utiliser dès que l'utilisateur dit « cherche les bugs », « chasse aux bugs », « il y a un bug dans… », « ça plante quand… », « relis ce code », « /chasse-bugs », même sans cible précise. Pas pour la sécurité (voir audit-securite) ni pour le style ou la simplification.
---

# Chasse aux bugs — Inkwell

But : trouver des **défauts réels et démontrables**, pas des remarques de style.
Chaque bug signalé doit avoir un scénario concret (entrée, état → mauvais résultat).

## 1. Cible

Selon ce que l'utilisateur donne (`$ARGUMENTS`) :
- un fichier, une classe ou un dossier (`src/git`, `EditorTab`…) → ce périmètre ;
- « étape N » → les sources citées pour cette étape dans `docs/ROADMAP.md` et `docs/JOURNAL.md` ;
- un symptôme (« ça plante quand je ferme un onglet ») → partir du symptôme, reproduire d'abord ;
- « diff » → le diff non commité (`git diff HEAD`), sinon le dernier commit (`git show HEAD`) ;
- rien, « tout », ou un domaine trop gros pour une seule lecture : voir « En parallèle » ci-dessous.

Chercher dans `docs/ARCHITECTURE.md` les classes de la cible, pour savoir qui possède quoi et comment elles se
parlent : ne pas le lire en entier.

### En parallèle

Sans cible, ou pour plusieurs domaines (« étape N » qui en touche plusieurs) : lancer un agent `chasseur` par
domaine de `src/` (`git`, `editor`, `opencode`, `terminal`…) dans le même message, chacun avec son domaine
dans la consigne. Prévenir d'abord l'utilisateur si le quota est presque épuisé : plusieurs agents coûtent
plus qu'une lecture seule. Les chasseurs ne compilent pas : Claude prouve ensuite **chaque** soupçon lui-même,
un test à la fois (étape 4), puisqu'une seule compilation tourne à la fois.

## 2. Reproduire (si un symptôme est donné)

```
cmake --build build && QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
QT_QPA_PLATFORM=offscreen ./build/ik --quit-after-start .
```
Pour un plantage : build Debug à part avec sanitizers, sans toucher au build principal :
```
cmake -S . -B build-asan -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"
cmake --build build-asan
QT_QPA_PLATFORM=offscreen ctest --test-dir build-asan --output-on-failure
```
(`gdb -batch -ex run -ex bt --args ./build-asan/ik …` pour une pile.)

Machine modeste possible (deux cœurs, 4 Go) : une seule compilation à la fois, jamais `build` et
`build-asan` ensemble. Garder `build-asan` d'une chasse à l'autre : seule la première compilation est longue.

## 3. Liste de contrôle propre au projet

Passer le code au crible, dans cet ordre :

**Durée de vie Qt**
- Objet utilisé après `deleteLater()` ou après destruction du parent ; lambda connectée
  qui capture `this` ou un pointeur sans objet contexte (`connect(src, sig, ctx, lambda)`).
- `QProcess` (GitRepository, GitLog, GitShow, GitBranches) : signal `finished` d'une
  commande **périmée** traité comme la courante (vérifier `process == m_process`) ;
  commande relancée alors qu'une autre tourne ; `errorOccurred` + `finished` qui
  appellent tous deux la suite (double traitement) ; processus jamais détruit.
- Pointeur brut propriétaire ou `new` sans parent (interdit par CLAUDE.md).

**Éditeur (QScintilla)**
- Positions en octets UTF-8 (Scintilla) mélangées avec des index `QString` (UTF-16) :
  tester avec é, emoji, CJK, tabulations.
- Multi-curseur, snippets, opérations de ligne : document vide, dernière ligne sans
  `\n`, sélection inversée, fin de fichier, CRLF.
- Annuler/refaire : une action composée doit tenir en un seul `beginUndoAction/endUndoAction`.

**Fichiers et projet**
- Fichier supprimé, renommé, devenu dossier, illisible, binaire, très gros, sans
  droit d'écriture ; lien symbolique (y compris en boucle) ; nom avec espace ou `\n`.
- `QFileSystemWatcher` : chemin perdu après une sauvegarde atomique (renommage) ;
  rechargement qui écrase des modifications non enregistrées.
- Sauvegarde : encodage, fin de ligne et permissions conservés ; échec d'écriture signalé.

**Modèles et vues**
- `beginInsertRows/endInsertRows`, `beginResetModel` manquants ou déséquilibrés ;
  index de proxy utilisé comme index source (GitStatusProxy).
- Recherche, recherche floue, graphe Git : liste vide, un seul élément, débordement
  d'indice, comparaison signée/non signée.

**Terminal et agents (`src/terminal`, `src/opencode`)**
- QTermWidget ne signale pas tout : shell tué par un signal, fin d'affichage quand le programme se termine,
  différences entre versions (2.5 de Debian testing). Vérifier l'état affiché face à l'état réel du processus.
- Agent en cours quand son fichier disparaît (autre branche Git), est renommé, ou quand la fenêtre se ferme :
  il reste visible et arrêtable, avec son nom actuel.
- Lien symbolique : renommer ou supprimer agit sur le lien, jamais sur sa cible.
- Fichier relu quand il change sur le disque ; même nom à deux endroits (projet et global).

**Cahier et dessin (`src/notebook`, `src/draw`)**
- Fermeture annulée, ou enregistrement pendant une copie de secours : rien de perdu, rien de coupé.
- Note très longue, vide, renommée pendant l'édition ; import ou export interrompu.
- Dessin : annuler/refaire après ajout, déplacement ou suppression d'un élément ; image énorme ou illisible ;
  page vide, zoom extrême, texte en cours d'édition quand l'onglet se ferme.

**Lint et IA (`src/lint`, `src/ai`)**
- Outil de lint absent, qui plante, qui ne répond pas, ou dont la sortie est tronquée ou inattendue.
- Réponse qui arrive après la fermeture de l'onglet ou de la fenêtre (signaux coupés dans le destructeur ?).
- Résultat appliqué à un document qui a changé entre la demande et la réponse.

**Config**
- JSON invalide, clé absente, mauvais type, valeur hors bornes : valeur par défaut
  et message, jamais de plantage ni de config perdue.

**Démarrage**
- Rien de chargé au démarrage qui puisse l'être à la demande (règle de légèreté).

## 4. Prouver avant de signaler

Pour chaque soupçon :
1. Écrire un test Qt Test minimal qui échoue (dans le `tests/tst_*.cpp` de la classe,
   ou un nouveau fichier déclaré dans `tests/CMakeLists.txt`).
2. Le lancer : s'il passe, le soupçon tombe — l'abandonner (ou le noter « plausible »
   si seul un test d'interface le montrerait).
3. Ne garder que ce qui est confirmé ou très plausible avec un scénario précis.

## 5. Rapport

L'utilisateur lit souvent sur téléphone : pas de tableau. Une fiche par bug, du plus grave au moins grave :

```
1. [gravité] Bug en une phrase
   src/…/Fichier.cpp:123
   Scénario : entrée, état → mauvais résultat.
   Preuve : tst_xxx::cas, ou « plausible » et pourquoi.
```

Gravité : **plantage / perte de données** > **comportement faux** > **cas limite**.
Preuve : nom du test qui échoue, ou « plausible » avec la raison.

## 6. Corriger (seulement si l'utilisateur le demande, ou s'il a dit « et corrige »)

- Correctif minimal, dans le style du projet (commentaires en français, `Q_EMIT`…).
- Le test de l'étape 4 devient le test de non-régression : il doit passer.
- `scripts/valider.sh` vert (ne jamais écrire `tests/local.valide` à la main).
- Une ligne datée dans `docs/JOURNAL.md` (« Correctif : … »).
- Pas de commit sans demande.
