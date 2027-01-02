---
name: release
description: Publie une version d'Inkwell (ik) — vérifie l'arbre, monte la version dans CMakeLists.txt, rédige les notes dans docs/CHANGELOG.md, valide (scripts/valider.sh + essai du .deb), puis après accord commit, crée le tag annoté vX.Y.Z et le pousse sur GitHub, ce qui déclenche le workflow qui compile, teste, construit le .deb et crée la Release. À utiliser dès que l'utilisateur dit « release », « publie une version », « sors la 0.2 », « tag une version », « /release [X.Y.Z|patch|minor|major] ».
---

# Release — Inkwell

But : un tag `vX.Y.Z` poussé sur `origin` (GitHub) **qui correspond exactement** à la
version de `CMakeLists.txt` et à une section de `docs/CHANGELOG.md`. Le reste (build,
tests, `.deb`, Release GitHub) est fait par `.github/workflows/release.yml`.

Rien n'est commité ni poussé sans l'accord explicite de l'utilisateur à l'étape 6.

## 1. Préconditions (s'arrêter et expliquer si l'une échoue)

```
git rev-parse --abbrev-ref HEAD          # doit être main
git status --porcelain                   # doit être vide
git fetch origin --tags
git rev-list --left-right --count main...origin/main   # doit être « 0	0 » ou « N	0 »
```
Si `origin/main` a des commits absents en local : demander de tirer d'abord, ne rien forcer.

## 2. Version

- Version actuelle : `sed -n '/^project(Inkwell/,/)/s/^ *VERSION \([0-9.]*\)$/\1/p' CMakeLists.txt`.
- `$ARGUMENTS` : `X.Y.Z` explicite, ou `patch` (défaut) / `minor` / `major` appliqué à la
  version actuelle. Si aucun tag n'existe encore (`git tag -l 'v*'` vide) et qu'aucun
  argument n'est donné : proposer de publier la version actuelle telle quelle.
- Refuser si `vX.Y.Z` existe déjà (`git tag -l vX.Y.Z`, `git ls-remote --tags origin vX.Y.Z`)
  ou si la nouvelle version n'est pas supérieure au dernier tag (`git tag -l 'v*' --sort=-v:refname | head -1`).

## 3. Préparer les fichiers

1. `CMakeLists.txt` : remplacer la ligne `    VERSION a.b.c` du bloc `project(Inkwell …)`
   (s'il y a bump).
2. `docs/CHANGELOG.md` : insérer, juste sous l'en-tête, une section
   ```
   ## vX.Y.Z — AAAA-MM-JJ

   - …
   ```
   Rédigée en français pour un utilisateur de l'éditeur (fonctions, correctifs visibles,
   sécurité), pas un copier-coller des commits. Sources : `git log <dernier-tag>..HEAD
   --oneline` (tout l'historique s'il n'y a pas de tag) et les entrées de `docs/JOURNAL.md`
   depuis la dernière version. 5 à 15 puces, regroupées si besoin (**Nouveau**,
   **Correctifs**, **Sécurité**). Le titre doit commencer exactement par `## vX.Y.Z ` :
   le workflow s'en sert pour le texte de la Release.
3. `docs/JOURNAL.md` : entrée datée en bas, « Publication de la version X.Y.Z ».
4. Page de présentation :
   - relire `docs/presentation/modele.html` face à la section CHANGELOG : ajouter ce qui est
     nouveau pour l'utilisateur, corriger ce qui a changé ;
   - `scripts/captures.sh` (environ une minute) refait les captures et nomme celles dont l'écran
     a changé. Regarder chacune : changement voulu, ou défaut d'affichage à signaler ? Si elles
     changent toutes sans raison visible, c'est la machine (polices, Qt) : le dire ;
   - nouvelle fonction à montrer : ajouter une scène dans `tests/captures/Scene.cpp` ;
   - puis `scripts/presentation.py` réassemble `docs/presentation.html` (raccourcis, thèmes). S'il
     signale une commande absente de `docs/CONFIG.md`, l'y ajouter puis le relancer.
5. Traductions (anglais, espagnol, allemand, italien) :
   - `scripts/traductions.sh` dit combien de textes de l'appli restent à traduire par langue ;
     `scripts/presentation.py --manquants <langue>` donne les phrases de la page à ajouter à
     `docs/presentation/<langue>/textes.json` ;
   - l'arbre contient déjà le travail de la release : avant de lancer les traducteurs, en garder une copie
     (`git ls-files -m -o --exclude-standard -z | tar --null -T - -cf build/avant-traduction.tar`) et
     l'empreinte de chaque fichier (`git ls-files -z -c -o --exclude-standard | xargs -0 sha256sum > build/avant-traduction.sha`) ;
   - prévenir l'utilisateur si le quota est presque épuisé, puis lancer dans le même message un agent
     `traducteur` par langue qui a quelque chose à traduire, avec dans sa consigne la langue, les phrases de
     la page et ce qui a changé dans `README.md` ;
   - ensuite, `sha256sum --quiet -c build/avant-traduction.sha` nomme les fichiers changés, et
     `git ls-files -o --exclude-standard` ceux qui sont nouveaux (absents de `build/avant-traduction.sha`) : chacun doit être un fichier de traducteur
     (`translations/ik_xx.ts`, `docs/presentation/xx/textes.json`, `README.xx.md`) et figurer dans le compte
     rendu de l'agent de cette langue. Sinon, son travail est refusé, puis il est relancé : un fichier qui
     est dans `build/avant-traduction.tar` en est remis (jamais `git restore`, qui effacerait la release) ;
     un fichier absent du tar était intact, `git restore` suffit ; un fichier nouveau est supprimé.
     Relire les doutes qu'il signale ;
     `tst_language` échoue s'il manque une traduction ;
   - captures changées en français : les refaire avec `scripts/captures.sh --langue <langue> <scène…>` ;

   Sans `bubblewrap`, les captures ne se refont pas : le signaler, la publication continue.

Règles du dépôt (voir `docs/ARCHITECTURE.md`, « Dépôt et publication ») : aucun secret,
adresse e-mail ou chemin personnel dans ces textes.

## 4. Valider

```
scripts/valider.sh
rm -rf build/paquet && cpack --config build/CPackConfig.cmake -B build/paquet
dpkg-deb -I build/paquet/inkwell_X.Y.Z_amd64.deb
```
`valider.sh` réécrit `tests/local.valide` (l'empreinte change avec le bump) : il fait
partie du commit. En cas d'échec : s'arrêter, montrer l'erreur, ne pas tagger.

## 5. Récapitulatif

Montrer : ancienne → nouvelle version, la section CHANGELOG, `git diff --stat`, nom du
`.deb` et ses `Depends`, ce qui a changé dans la page de présentation et les captures refaites.

## 6. Accord

Demander en une phrase seule : « Je commite « Version X.Y.Z », je crée le tag vX.Y.Z et
je pousse main puis le tag sur GitHub ? ». Sans « oui » clair : s'arrêter là (les fichiers
modifiés restent, rien n'est commité).

## 7. Commit, tag, push

```
git add CMakeLists.txt docs/CHANGELOG.md docs/JOURNAL.md tests/local.valide \
        docs/CONFIG.md docs/presentation docs/presentation.html tests/captures \
        translations README*.md
git commit -m "Version X.Y.Z" -m "<ligne Co-Authored-By de la session>"
git tag -a vX.Y.Z -m "Inkwell X.Y.Z"
git push origin main
git push origin vX.Y.Z
```
Pousser `main` d'abord : le tag doit pointer sur un commit déjà présent sur la branche.

## 8. Après

- Donner les liens : `https://github.com/notpeje/inkwell/actions/workflows/release.yml`
  et `https://github.com/notpeje/inkwell/releases/tag/vX.Y.Z`.
- Si le workflow échoue : **ne jamais déplacer ni supprimer un tag poussé**. Corriger,
  puis publier `X.Y.(Z+1)`. Seule exception, si l'échec vient de l'environnement GitHub
  et pas du code : relancer le workflow à la main (onglet Actions, « Run workflow »,
  champ `tag` = `vX.Y.Z`).
