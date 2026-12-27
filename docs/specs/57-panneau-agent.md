# Étape 57 — Lancer un agent depuis l'espace code

État : à valider (demande brute, à cadrer avec `/methode cadrer` ; rien n'est codé)

Ce fichier dépasse exprès la page : c'est la matière du cadrage. La spec courte, au format de
`.claude/skills/methode/modele-spec.md`, doit le remplacer avant de coder.

## Gêne
Passer du code à l'appli Agents est pénible quand on veut seulement lancer un agent sur le projet ouvert.

## Ce que le code fait déjà (lu à la version 0.11.1, à revérifier)
- `SidePages` : terminal, Git, recherche, aperçu et IA sont déjà des pages à droite, une seule visible. Manquent les
  onglets et la page Agent, pas le panneau.
- `terminal:toggle` : `ctrl-shift-t`, `` ctrl-` ``, `ctrl-²`. `git:changes` : `alt-shift-g`. `git:graph` : `ctrl-shift-g`.
  Git a donc deux pages. `app:agents` : `ctrl-shift-a`. `alt-shift-a` n'est pris par aucun raccourci par défaut.
- `AgentRuns` porte déjà l'exécution, à part de l'affichage : un terminal par couple agent et dossier, un seul agent par
  dossier, quatre en tout. Il appartient à `AgentPanel`, dans `AgentSpace`, créé au premier affichage.
- Agents globaux (`~/.config/opencode/agents`) et du projet (`.opencode/agents`) existent déjà, au format d'opencode.
- Règles de l'agent montrées avant de lancer ; rien ne part à l'ouverture d'un projet.

## Ce qui contredit la demande
1. **Validation en cours de route** : `opencode run` tourne dans un terminal sans dialogue ; une règle `ask` est refusée.
   « Autoriser / Refuser » et l'état « attend » supposeraient de piloter opencode, ce qu'écarte `docs/ARCHITECTURE.md`.
2. **Déroulé compact et diffs cliquables** : la sortie est celle d'un terminal. La page des changements Git montre déjà
   les modifications.
3. **Même déroulé aux deux endroits** : un widget n'a qu'un parent. Déplacer le terminal d'une vue à l'autre, ou n'en
   montrer qu'un à la fois, est à décider.
4. **Priorité au projet à nom égal** : aujourd'hui, un agent global est refusé dans un dossier qui a un agent du même nom.
5. **Workflows** : tranché, ils remplacent les chefs. Voir « Décision : des workflows, plus de chefs ».
6. **IA coupée** : la section `ai` concerne l'IA de l'éditeur, pas opencode. Dire ce que « couper » veut dire ici.
7. **Étape 54 ouverte** : aucune fonction nouvelle d'ici la 1.0, sauf agacement noté à l'usage. À trancher au cadrage.

## Version la plus petite qui supprime la gêne (proposition)
- Onglets Terminal, Git et Agent en tête des pages de droite, raccourcis actuels gardés.
- Page Agent : choix de l'agent, ses règles, consigne, Lancer / Arrêter, son terminal. Dossier = projet ouvert.
- Pastille quand l'agent est fini, état dans la barre d'état.
- Le reste (validation pendant l'exécution, définitions propres à ik) dans `docs/IDEES.md`.

## Décision : des workflows, plus de chefs (27 décembre 2026)
Un chef laisse l'IA choisir la suite ; un workflow suit un ordre fixé d'avance. L'utilisateur veut le second et
abandonne le premier. Proposition : une étape 58 à part, après les onglets, car elle touche d'autres classes.

### Workflow, version la plus petite
- Une liste d'étapes dans l'ordre : un agent, sa consigne, et « attendre mon accord avant de continuer » ou non.
- Chaque étape est un `opencode run` ordinaire, lancé par `AgentRuns` dans le dossier du projet, une à la fois.
- Étape en échec ou arrêtée : le workflow s'arrête et dit où. Pas de reprise automatique.
- Pause : « Continuer » ou « Arrêter ». Elle est entre deux exécutions, donc possible sans piloter opencode.
- Se règle dans l'espace agent, se lance depuis la page Agent comme un agent seul.
- Toutes les étapes, leurs agents et leurs règles sont montrés avant de lancer, surtout si le workflow vient du projet.
- Pas de branches, de boucles, de conditions ni d'étapes en parallèle.

### Chefs, à retirer
- `AgentFile::isChief`, icône, tri en tête de liste, « Exécution : chef », vérification des agents appelés, tests.
- `docs/CONFIG.md`, `docs/ARCHITECTURE.md`, traductions, présentation et ses exemples dans les cinq langues.
- Case « Essai d'un chef et de ses sous-agents » de l'étape 54 : sans objet, à remplacer par l'essai d'un workflow.
- À garder : signaler qu'un agent a le droit d'en appeler d'autres. C'est un avertissement de sécurité, et opencode le
  permet sans règle contraire. Les fichiers d'agents de l'utilisateur ne sont ni modifiés ni supprimés.

### À trancher au cadrage
- Passage de relais : chaque `opencode run` repart de zéro et ne voit que les fichiers. Comment le correcteur reçoit-il
  le rapport du relecteur : fichier écrit par l'agent, sortie captée, ou rien ?
- Échec : vérifier qu'`opencode run` rend un code de sortie fiable, et que `TerminalPanel` peut le donner.
  `AgentRuns::finished` ne dit aujourd'hui ni réussite ni échec.
- Fichier du workflow : format et emplacement (global, projet), distincts de ceux d'opencode.
- Fermer ik pendant une pause : workflow oublié ou repris ?

## Demande complète
Un panneau à droite de l'espace code regroupe Terminal, Git et Agent en onglets. L'espace agent reste l'endroit où
se règlent les agents et les workflows.

### Panneau de droite
- Un seul panneau à droite de l'espace code, avec trois onglets : Terminal, Git, Agent. Pas de panneau en bas. Les
  notes n'y vont pas.
- Y placer les vues Terminal et Git existantes sans changer leur comportement.
- Changer d'onglet ou fermer le panneau n'arrête aucun processus, agent compris.
- Largeur réglable, mémorisée avec le dernier onglet actif, et bouton pour agrandir temporairement le panneau.

### Raccourcis
- Terminal et Git gardent leurs raccourcis actuels. En proposer un libre pour Agent.
- Panneau fermé : le raccourci l'ouvre sur son onglet. Autre onglet affiché : il bascule dessus. Onglet déjà actif : il
  referme le panneau et rend le focus à l'éditeur.
- Les trois fonctionnent aussi quand le focus est dans le terminal. Celui d'Agent n'entre en conflit ni avec ik, ni
  avec les raccourcis courants du shell.

### Onglet Agent
- En haut : sélecteur d'agent ou de workflow, celui par défaut du projet présélectionné, et un lien vers sa fiche dans
  l'espace agent.
- Au milieu : le déroulé en direct, en mode compact (sorties longues repliées, diffs ouverts dans l'éditeur).
- En bas : saisie de la consigne, focus à l'ouverture, Entrée pour lancer.
- Validation des actions depuis l'onglet, avec les mêmes règles que dans l'espace agent. Bouton Stop.
- Pastille sur l'onglet quand l'agent a terminé ou attend une validation.
- État dans la barre d'état (en cours, attend, terminé) ; un clic ouvre l'onglet Agent.

### Architecture
- Logique d'exécution hors de la vue, dans une `AgentSession` rattachée au projet.
- Déroulé : composant unique, réutilisé dans l'espace agent et dans l'onglet Agent. Lié à l'espace agent aujourd'hui,
  il en est d'abord extrait sans changer son comportement.
- Les deux vues affichent la même session. Une vue ouverte en cours d'exécution récupère tout l'historique.
- Un seul agent actif par projet pour l'instant.

### Contexte et fichiers
- Répertoire de travail = racine du projet ouvert.
- Fichier actif et sélection transmis en contexte.
- Fichiers modifiés par l'agent rechargés dans l'éditeur. Tampon non enregistré : demander avant de l'écraser.

### Espace agent
- On y définit les agents (nom, consigne, modèle, outils autorisés, niveau de validation) et les workflows (étapes,
  agent de chaque étape, points de validation).
- On y consulte l'historique et les sessions en cours.
- Conserver ce qui existe déjà ; n'ajouter que ce qui manque.

### Définitions
- Globales, et par projet dans un dossier à sa racine, versionnable avec Git. À nom égal, celle du projet gagne.
- Un agent par défaut par projet.
- Les agents et workflows fournis par un projet demandent l'accord de l'utilisateur avant leur première activation, et
  de nouveau si leur définition change.
- Aucune clé API dans les fichiers du projet.

### IA coupée
- L'onglet Agent, son raccourci et l'indicateur d'état disparaissent ; aucun agent ne peut être lancé. Terminal et Git
  restent disponibles.

### Hors périmètre
- Rechercher et remplacer : garde son fonctionnement, son emplacement et ses raccourcis actuels.

### Découpage souhaité
1. Panneau de droite à onglets, avec Terminal, Git et leurs raccourcis.
2. `AgentSession` et composant de déroulé extraits, à comportement identique.
3. Onglet Agent : raccourci, consigne, lancement à la racine du projet, déroulé, validation, Stop, masquage si IA coupée.
4. Contexte transmis et fichiers modifiés rechargés.
5. Pastille et indicateur dans la barre d'état.
6. Définitions par projet, agent par défaut et demande d'accord.
7. Édition des agents et des workflows dans l'espace agent.
