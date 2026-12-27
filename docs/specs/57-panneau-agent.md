# Étape 57 — Lancer un agent depuis le code

État : validée le 2026-12-27

## But
Lancer un agent sur le projet ouvert et suivre son travail sans quitter le code. Aujourd'hui, il faut passer
par l'appli Agents, ce qui est pénible quand on veut seulement lancer.

## Ce qu'on fait
- Page « Agent » à droite des éditeurs, à la place de la page ouverte, comme le terminal ou Git.
- `alt-shift-a` (`agent:toggle`, menu Affichage) l'ouvre, curseur dans la consigne ; si elle est visible, il la
  ferme et rend le curseur à l'éditeur.
- Raccourcis des applis : `ctrl-shift-i` code, `ctrl-shift-n` cahier, `ctrl-shift-a` agents. `alt-shift-c` est retiré.
  `ctrl-shift-a` revient au code si les agents sont affichés, comme `ctrl-shift-n` (ajouté après l'essai en main).
- Raccourcis des pages de droite : `alt-shift-a` agent (nouveau) ; `alt-shift-g` changements Git, `ctrl-shift-g`
  graphe Git et `ctrl-shift-m` aperçu Markdown ne changent pas.
- Terminal : `ctrl-shift-t` seulement ; `` ctrl-` `` et `ctrl-²` sont retirés. `terminal:focus` (`` alt-` ``, `alt-²`)
  ne change pas.
- Les raccourcis de ces cinq pages marchent aussi depuis le terminal du code et celui de l'agent.
- De haut en bas : choix de l'agent, ses règles, consigne, « Lancer » ou « Arrêter », terminal de l'agent.
- Agents proposés, chefs d'abord : ceux du projet, et ceux valables partout dont la liste de dossiers contient
  le projet. Le dernier lancé dans ce projet est présélectionné, le temps de la session.
- Entrée dans la consigne lance l'agent à la racine du projet, avec cette seule consigne.
- C'est la même exécution que dans l'appli Agents : lancée d'un côté, elle se voit et s'arrête de l'autre, avec
  toute sa sortie. Mêmes limites : un agent par dossier, quatre en tout.
- Fermer la page ou en ouvrir une autre n'arrête rien. À la fin, un message dans la barre d'état.
- Un lien ouvre le fichier de l'agent dans l'appli Agents.

## Ce qu'on ne fait pas
- Onglets Terminal / Git / Agent, bouton d'agrandissement, pastille et état permanent dans la barre d'état.
- Autoriser ou refuser une action en cours de route : `ask` reste refusé, les règles sont montrées avant.
- Fichier actif ou sélection transmis, déroulé compact, différences cliquables (la page Git les montre).
- Ajouter le projet à la liste d'un agent depuis cette page : cela reste dans l'appli Agents.
- Toucher à l'appli Agents : elle garde `ctrl-shift-a`, ses réglages et ses lancements, plusieurs dossiers compris.
- Workflows, agent par défaut écrit dans le projet, accord à la première activation, coupure par le réglage `ai`.

## Cas limites
- Aucun projet ouvert → la page le dit, rien à lancer.
- Aucun agent pour ce projet → la page le dit, avec un lien vers l'appli Agents.
- Sous-agent, agent désactivé, ou agent global dont le projet a un homonyme → pas proposé.
- opencode introuvable, dossier refusé, dossier occupé, quatre agents en cours → message, rien n'est lancé.
- Fichier de l'agent modifié et non enregistré dans l'appli Agents → enregistré avant de lancer, comme là-bas.
- Autre projet ouvert pendant l'exécution → l'agent continue, la page passe au nouveau projet, l'ancien reste
  visible dans l'appli Agents.
- Fichier ouvert que l'agent modifie → rechargé ; avec des modifications non enregistrées, ik demande, comme
  pour tout changement sur le disque.
- Page jamais ouverte → rien n'est créé ni lu au démarrage.

## C'est fini quand
- `tst_agentpage` (nouveau) : agents proposés, présélection, lancement à la racine, arrêt, cas sans projet ni agent.
- `tst_agents` : une exécution lancée d'un côté est visible et arrêtable de l'autre, sortie conservée.
- Fenêtre : `alt-shift-a` ouvre, ferme et rend le curseur ; fermer la page n'arrête pas l'agent ; les
  raccourcis des pages marchent depuis les deux terminaux ; `alt-shift-c`, `` ctrl-` `` et `ctrl-²` ne font plus rien.
- `docs/CONFIG.md`, `docs/ARCHITECTURE.md` et traductions à jour.
- `scripts/valider.sh` est vert.

## À essayer en main (opencode installé)
- `alt-shift-a`, une consigne, Entrée : l'agent part sans quitter le fichier.
- `alt-shift-a`, `ctrl-shift-t`, `alt-shift-g` à la suite, sans souris, depuis un terminal.
- Fermer la page pendant qu'il tourne, la rouvrir : la sortie est complète.
- Passer dans l'appli Agents en cours de route, l'y arrêter, revenir au code.
- Laisser l'agent modifier un fichier ouvert, puis relire dans la page Git.
