---
name: methode
description: Guide pas à pas de la façon de travailler sur Inkwell (ik) — dit où on en est et quoi faire ensuite, note une idée, cadre une étape en une page de spec, la code sur sa branche, la fait relire par un regard neuf, puis fusionne ou jette. À utiliser dès que l'utilisateur dit « /methode », « on fait quoi maintenant », « j'ai une idée », « je voudrais ajouter… », « nouvelle étape », « on cadre », « on relit ». Pas pour publier (voir release) ni pour chercher des bugs (voir chasse-bugs).
argument-hint: "[idee <texte> | cadrer <sujet> | coder | relire | correctif <symptôme> | menage]"
---

# Méthode de travail — Inkwell

L'utilisateur apprend cette méthode en la pratiquant. À chaque phase : dire où on en est,
**pourquoi** cette phase existe (une phrase), et finir par **la prochaine commande exacte à taper**.
Il décide toujours : s'il veut passer outre, dire le risque une fois, puis faire ce qu'il demande.

Une étape = une spec, une branche, deux sessions : **cadrer**, puis **coder → relire** enchaînés.
Claude ne peut pas vider sa propre conversation : c'est à l'utilisateur de taper `/clear`, une seule fois,
après le cadrage. Coder et relire passent par des agents (`.claude/agents/`) qui partent d'un regard neuf.

## Sans argument : le point

Lire la première étape ouverte de `docs/ROADMAP.md`, `docs/IDEES.md`, `docs/specs/`, puis
`git branch --show-current` et `git status --short`. Répondre en cinq lignes au plus, avec une seule
proposition :

| Situation | Prochaine commande |
|---|---|
| `main`, changements non commités | demander s'il faut les commiter ou les mettre sur une branche |
| `main` propre, rien de cadré | essayer Inkwell pour de vrai, `/methode idee …` à chaque agacement |
| Branche `etape/…`, spec « à valider » | relire la spec avec l'utilisateur |
| Branche `etape/…`, spec « validée », cases ouvertes | `/clear` puis `/methode coder` |
| Branche `etape/…`, tout est coché | `/methode relire` |
| Étape de la 1.0 toute cochée | `/release major` |

## `idee` : noter, sans rien coder

Ajouter une ligne datée dans `docs/IDEES.md` : « Agacements » si quelque chose gêne à l'usage,
« Idées » si c'est une envie. Si elle y est déjà, ajouter la date à sa ligne : c'est le compteur.
Dépôt public : aucun nom, adresse ou chemin personnel.

## `cadrer` : décider avant de coder

Pourquoi : supprimer une ligne de spec coûte une seconde, supprimer une fonction codée coûte une journée
(mail et transferts, étapes 47 à 51).

1. **Filtre.** Tant que l'étape « Vers la 1.0 » est ouverte, seuls ses essais et les agacements passent.
   Une idée doit avoir 48 h et répondre oui aux trois questions, à poser franchement :
   - A-t-elle manqué au moins trois fois ?
   - Est-ce le rôle d'un éditeur de code et de notes ?
   - Fait-elle mieux que l'outil qui existe déjà ?

   Un seul non : recommander de la laisser dans `docs/IDEES.md`.
2. **Entretien.** Poser les questions qui changent le résultat, pas celles dont le code donne la réponse.
   Proposer la version la plus petite qui rend service.
3. **Spec.** Depuis `main` propre (`docs/IDEES.md` peut être modifié), `git fetch`, puis créer la branche
   `etape/N-nom` depuis `origin/main` : l'utilisateur travaille aussi depuis une autre machine. Toujours
   `git switch --no-track -c <branche> origin/main` : une branche qui suit `origin/main` refuserait
   `git branch -d` tant que la fusion n'est pas poussée. Écrire `docs/specs/N-nom.md` d'après
   [modele-spec.md](modele-spec.md), une page au plus. « Ce qu'on ne fait pas » n'est jamais vide.
4. **Accord.** Montrer la spec et attendre un oui clair. Passer alors son état à « validée », puis ajouter
   l'étape et ses cases dans `docs/ROADMAP.md`, avant « Vers la 1.0 » si celle-ci est encore ouverte.
5. Finir par : « Tape `/clear`, puis `/methode coder`. »

## `coder` : codeur puis relecteur, sans `/clear`

Pourquoi deux agents : le `codeur` part de la spec seule, sans les hésitations du cadrage ; le `relecteur`
n'a pas vu le code s'écrire. Claude coordonne, et n'écrit pas le code lui-même.

1. Lire la spec de la branche. Pas « validée » : revenir à `cadrer`.
2. Lancer l'agent `codeur` avec le chemin de la spec. S'il s'arrête sur une contradiction de la spec,
   la montrer à l'utilisateur et attendre.
3. Vérifier sa preuve : relancer `scripts/valider.sh` (c'est lui qui fait foi, pas le hook `Stop`).
4. Préparer le diff, fichiers nouveaux compris :
   `mkdir -p build && git add -N . && git diff main > build/relecture.diff`
5. Lancer l'agent `relecteur` avec le chemin de la spec et celui du diff. Vérifier chaque écart signalé
   dans le code avant de le croire ; un écart faux est écarté, en disant pourquoi.
6. Écarts confirmés : relancer le `codeur` avec la spec et ces écarts, puis reprendre au point 3.
   **Deux allers-retours au plus** : au-delà, s'arrêter et demander à l'utilisateur.
7. Montrer la preuve : la fin de la sortie de `valider.sh`, et ce que le relecteur a dit. Ne pas commiter.
8. Enchaîner sur `relire` dans la même session.

## `relire` : l'essai en main et la fusion

1. Si l'étape n'est pas passée par `coder` (reprise d'une autre session) : faire d'abord ses points 3 à 6.
2. Donner à l'utilisateur la liste « À essayer en main » de la spec : dix minutes avec le vrai `./build/ik`.
   Attendre son verdict, ne pas le supposer.
3. Selon sa réponse :
   - **Ça va** : demander « Je commite, je fusionne `etape/N-nom` dans `main` et je supprime la branche ? »
     Après un oui : commit, `git fetch`, `git switch main`, `git merge --ff-only origin/main`, `git merge --no-ff`,
     `git branch -d`. C'est Claude qui fusionne, toujours après le verdict de l'utilisateur ; le push se demande à part.
   - **À retoucher** : corriger ici si c'est petit, sinon revoir la spec.
   - **À jeter** : le dire sans regret, et noter dans `docs/IDEES.md` pourquoi. Supprimer le travail
     seulement après un oui explicite à la suppression.

## `correctif` : le raccourci

Pour un bug ou un agacement qui tient en une session : pas de spec. `git fetch`, branche `correctif/nom` depuis
`origin/main` (`git switch --no-track -c`, comme pour une étape), un test qui échoue, le correctif,
`scripts/valider.sh`, une ligne au journal, puis accord pour commiter et fusionner.
Si le correctif change ce que fait l'éditeur, ou s'étend à plusieurs classes : passer par `cadrer`.

## `menage` : une fois par mois

Proposer, sans rien supprimer avant accord : code et réglages inutilisés, cases de la feuille de route sans
objet, idées de plus de deux mois, skills et `CLAUDE.md` qui ne décrivent plus le projet. Comparer surtout
le modèle de menace de `/audit-securite` à ce que fait vraiment le code.

## Repères à rappeler quand ils servent

- Une seule étape ouverte à la fois. Une version par semaine au plus, sauf correctif grave.
- Avant une version : `/chasse-bugs`. Avant une grosse : `/torture` et `/audit-securite`.
- Deux corrections ratées de suite : proposer `/clear` et rédiger la nouvelle demande avec ce qu'on a appris.
- Bug retors : conseiller `/effort high`.
