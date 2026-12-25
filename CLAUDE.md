# Inkwell (`ik`) — consignes pour Claude

Éditeur de code graphique léger inspiré de Pulsar/Atom. C++20, Qt 6 Widgets,
QScintilla (Qt 6), CMake. Linux (Debian 13 / Xubuntu). GPL-3.0.

## Avant de commencer une session
1. Lire `docs/ROADMAP.md` : l'étape en cours est la première avec une case vide.
2. Lire la dernière entrée de `docs/JOURNAL.md` (ce qui a été fait, ce qui reste).
3. `docs/ARCHITECTURE.md` est long : y chercher la classe ou la décision concernée, ne pas le lire en entier.

## Méthode
Le skill `/methode` guide le travail : cadrer, coder, relire, une branche par étape.
- Fonction nouvelle demandée sans spec validée dans `docs/specs/` : proposer `/methode cadrer` avant de coder.
- Idée qui sort du sujet en cours : la noter dans `docs/IDEES.md`, ne pas la coder.

## Fin de chaque étape (obligatoire)
- Tests de l'étape ajoutés dans `tests/` (Qt Test, `tst_*.cpp`, déclarés dans `tests/CMakeLists.txt`).
- `scripts/valider.sh` vert (il écrit `tests/local.valide`, à ne jamais écrire à la main).
- Cases cochées dans `docs/ROADMAP.md`, entrée datée dans `docs/JOURNAL.md`,
  `docs/ARCHITECTURE.md` et `docs/CONFIG.md` mis à jour si besoin.
- Pas de commit sans demande de l'utilisateur.

Le hook `Stop` (`.claude/hooks/validation.sh`) relance Claude une fois par tour si les sources ne sont pas validées.

## Règles de code
- Une classe par responsabilité, un couple `.h/.cpp` par classe, rangé par domaine
  (`src/ai`, `src/app`, `src/config`, `src/draw`, `src/editor`, `src/git`, `src/lint`, `src/notebook`, `src/opencode`, `src/project`, `src/terminal`, `src/ui`).
- Aucun pointeur brut propriétaire : parent Qt, sinon `std::unique_ptr`. Pas de `new` sans parent.
- Textes montrés à l'utilisateur en français dans `tr()`, puis `scripts/traductions.sh` et les traductions dans
  `translations/ik_*.ts` (`docs/ARCHITECTURE.md`, « Langues ») : `tst_language` échoue s'il en manque une.
- Commentaires en français. Identifiants en anglais (style Qt : `camelCase`, membres `m_`).
- `Q_SIGNALS` / `Q_SLOTS` / `Q_EMIT` plutôt que `signals` / `slots` / `emit`.
- Aucune dépendance hors Qt 6 (Widgets, Network, Test), QScintilla et QTermWidget (terminal, `libqtermwidget-dev`). Pas de QML, WebEngine, ni rendu GPU obligatoire.
- Toute nouvelle source va dans la liste de `inkwell_core` du `CMakeLists.txt` racine
  (seul `src/main.cpp` est propre à l'exécutable, pour que les tests lient tout le reste).
- Compiler sans avertissement (`-Wall -Wextra -Wpedantic`).
- Légèreté : rien de chargé au démarrage qui puisse l'être à la demande.

## Commandes
```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
scripts/valider.sh                 # tout ce qui précède + démarrage à blanc + trace
scripts/torture.sh [rapide|complet|…]   # endurance et réactivité (skill /torture), long
scripts/presentation.py            # réassemble docs/presentation.html (modèle : docs/presentation/)
scripts/captures.sh [scène…]       # refait ses captures avec le vrai ik ; dit lesquelles ont changé
./build/ik [dossier | fichiers…]
cpack --config build/CPackConfig.cmake -B build/paquet   # paquet .deb
```
Publier une version : `/release [X.Y.Z|patch|minor|major]` (skill `.claude/skills/release`) ;
le tag `vX.Y.Z` poussé déclenche `.github/workflows/release.yml` (build, tests, `.deb`, Release).

## Panneau d'état
Le mod `.claude/skills/etat-inkwell` affiche l'avancement à côté de la conversation
(`/etat`). Ses mesures reposent sur le format de `docs/ROADMAP.md` (titres
`## Étape N — …`, cases `- [ ]`) : ne pas changer ce format sans adapter le mod.
