# Étape 58 — Agents pour coder, relire, chercher et traduire

État : validée le 2027-01-01

## But
Une étape cadrée va jusqu'à l'essai sans que l'utilisateur ait à taper `/clear` entre les phases, et les
recherches longues (bugs, failles, traductions) se font en parallèle. Sur une petite machine (deux cœurs),
seule une compilation tourne à la fois.

Touche seulement `.claude/`, `scripts/` et `docs/` : rien ne change dans `ik`. Elle passe avant la fin de
l'étape 54 parce qu'elle sert à la mener (chasse aux bugs, audit, traductions).

## Ce qu'on fait
- `.claude/agents/`, un fichier par rôle, lancé avec sa cible dans la consigne :
  - `codeur` (Opus) : code une spec validée, tests compris, jusqu'à `scripts/valider.sh` vert ; seul à compiler ;
  - `relecteur` (Opus) : en plus de la spec, les règles de `CLAUDE.md` (`tr()`, `new` sans parent,
    `inkwell_core`, traductions, journal, feuille de route) ;
  - `chasseur` (Opus) : lit un domaine et rend des soupçons de bugs avec scénario ;
  - `auditeur` (Opus, effort élevé) : lit une surface d'attaque et rend des soupçons de failles ;
  - `traducteur` (Sonnet) : traduit les textes manquants d'une langue, seulement dans ses fichiers.
- `chasseur`, `auditeur` et `relecteur` : lecture seule (ni Bash, ni écriture). `traducteur` : écriture sans Bash.
- `/methode coder` enchaîne `codeur` puis `relecteur` ; un écart confirmé renvoie au `codeur`. Deux
  allers-retours au plus, puis on s'arrête et on demande. `/methode relire` ne garde que l'essai en main
  et la fusion. Les deux `/clear` disparaissent.
- `/chasse-bugs` et `/audit-securite` sans cible : un agent par domaine ou surface en parallèle, puis Claude
  prouve chaque soupçon lui-même, un test à la fois.
- `/release` : un `traducteur` par langue en parallèle, d'après la liste de `scripts/traductions.sh`.
- `scripts/regles.sh` vérifie chaque agent : en-tête complet (`name`, `description`, `model`, `tools`), et
  aucun outil d'écriture ni Bash pour les rôles en lecture seule.

## Ce qu'on ne fait pas
- Pas d'agent pour `/torture` (il lui faut toute la machine), pour cadrer ni pour publier.
- Pas deux agents qui compilent en même temps ; pas d'agent qui commite, fusionne ou pousse.
- Pas un fichier d'agent par domaine ou par langue : la cible va dans la consigne.
- Pas de nouveau skill.

## Cas limites
- Le `codeur` trouve la spec contradictoire → il s'arrête et le dit, sans inventer.
- Le `relecteur` signale un écart faux → Claude le vérifie dans le code avant de renvoyer au `codeur`.
- Un soupçon de `chasseur` ou d'`auditeur` que le test ne montre pas → abandonné ou noté « plausible ».
- Un `traducteur` touche un autre fichier que les siens → Claude refuse son travail et le relance.
- Quota presque épuisé → Claude le dit avant de lancer plusieurs agents en parallèle.
- Le hook `Stop` ne se déclenche pas à la fin d'un agent → c'est `valider.sh`, lancé par le `codeur`, qui fait foi.

## C'est fini quand
- `scripts/regles.sh` refuse un agent sans `model` et un `chasseur` qui aurait `Bash` (essai à la main, noté au journal).
- Essai réel : un `chasseur` sur un domaine, un `traducteur` sur une langue, chacun revu par Claude.
- `scripts/valider.sh` est vert.

## À essayer en main
- `/methode` sur une petite étape de test : aller de la spec validée à l'essai sans `/clear`.
- `/chasse-bugs src/opencode` : les soupçons arrivent, seuls ceux prouvés restent.
- `/release` jusqu'aux traductions, sans publier : les quatre langues avancent ensemble.
