# Étape 55 — Deux colonnes

État : validée le 2026-12-26, modifiée le même jour (terminal en bas abandonné : il reste à droite)

## But
Voir et modifier deux fichiers différents côte à côte, comme avec « Split Right » dans Pulsar, ce qui manque
à l'usage.

## Ce qu'on fait
Colonnes (espace du code) :
- Clic droit sur un fichier de l'arborescence, « Ouvrir à droite » : il s'ouvre dans la colonne de droite,
  créée au besoin, à largeur égale. Deux colonnes au plus, chacune avec ses onglets.
- Un fichier n'est ouvert que dans une colonne. Déjà ouvert à gauche, « Ouvrir à droite » l'y déplace avec ses
  modifications, son curseur et son historique ; s'il est à droite, le menu propose « Ouvrir à gauche ».
- La colonne active est celle du dernier curseur : enregistrer, chercher, aller à la ligne, exécuter, barre
  d'état, ctrl-tab et ouverture d'un fichier s'y appliquent. L'onglet courant de l'autre est atténué.
- `ctrl-k ctrl-left` et `ctrl-k ctrl-right` passent d'une colonne à l'autre.
- Le dernier onglet d'une colonne fermé, l'autre reprend toute la largeur.
- Les colonnes et leurs onglets reviennent au redémarrage.
- Git, linter, sauvegardes de secours et surveillance du disque valent pour les deux colonnes.

## Ce qu'on ne fait pas
- Troisième colonne, division vers le bas, colonnes dans le cahier ou les agents.
- Même fichier affiché deux fois, défilement synchronisé, comparaison des deux fichiers.
- Glisser un onglet d'une colonne à l'autre, « Ouvrir à droite » au clic droit sur un onglet.
- Déplacer le terminal : il reste une page de droite, une seule visible à la fois.

## Cas limites
- Clic ordinaire sur un fichier ouvert dans l'autre colonne → cette colonne devient active, sans doublon.
- « Ouvrir à droite » sur le seul fichier ouvert → il reste seul, pas de colonne vide.
- « Ouvrir à droite » sans aucun onglet ouvert → ouverture ordinaire, une colonne.
- Clic droit sur un dossier → l'entrée n'est pas proposée.
- Fermer la fenêtre avec des fichiers modifiés des deux côtés → la question est posée pour chacun.
- `sessions.json` d'une version précédente → tous les onglets à gauche.
- Remplacer dans le projet, renommer, supprimer → fichiers ouverts mis à jour des deux côtés.
- Fenêtre petite → chaque colonne garde une taille minimale, rien ne déborde.

## C'est fini quand
- `tst_editorcolumns` (nouveau) : ouvrir, déplacer sans perte, colonne active, fermeture, pas de doublon.
- `tst_filetree` : « Ouvrir à droite » ou « à gauche » selon le fichier, absent sur un dossier.
- Session : colonnes gardées, ancien format relu.
- Fenêtre : commandes sur la colonne active, terminal à droite des deux colonnes.
- `docs/CONFIG.md` et traductions à jour, captures de la présentation refaites.
- `scripts/valider.sh` est vert.

## À essayer en main
- Clic droit, « Ouvrir à droite », taper et enregistrer des deux côtés.
- Déplacer un fichier modifié à droite, puis ctrl-z.
- Ouvrir le terminal, puis une recherche, avec deux colonnes : assez de place pour travailler.
- Exécuter un script depuis la colonne de droite.
- Quitter avec deux colonnes, relancer.
