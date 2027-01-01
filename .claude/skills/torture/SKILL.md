---
name: torture
description: Torture Inkwell (ik) — un robot martèle de vraies fenêtres (3 projets de 30 000 fichiers, cahier de 10 000 notes, fichiers énormes, 200 onglets) pour vérifier que l'éditeur tient une longue journée, reste réactif, et ne gaspille ni mémoire ni processeur ; compare aux mesures de référence, cherche la cause des lenteurs et des fuites. À utiliser dès que l'utilisateur dit « torture », « test d'endurance », « stress test », « est-ce que ça tient », « ça rame », « ça consomme trop », « fuite de mémoire », « /torture [rapide|complet|travail|repos|extremes|fuites] ». Pas pour un plantage ou un comportement faux (voir chasse-bugs).
---

# Torture — Inkwell

But : dire si Inkwell tient une journée de travail intense, chiffres à l'appui, et trouver la
cause de ce qui rame.

## 1. Lancer

```
scripts/torture.sh [partie] [minutes] [fenêtres]
```

| Partie | Ce qu'elle fait | Durée |
|---|---|---|
| `rapide` (défaut) | tout, dont 2 min de travail à 3 fenêtres | environ 7 min |
| `complet` | tout, dont 40 min de travail à 3 fenêtres | environ 45 min |
| `travail` | fenêtres en parallèle, un projet chacune, cahier disputé | minutes choisies + 1 |
| `repos` | 25 onglets et un terminal, sans rien faire, puis frappe à rythme humain | 3 min |
| `extremes` | 100 000 lignes, journal de 90 Mo, lignes géantes, 200 onglets | 1 min |
| `fuites` | chaque action répétée, le tas doit se stabiliser | 2 min |

- Toujours en arrière-plan (`run_in_background`), et ne rien lancer de lourd à côté : les mesures
  en souffrent. `complet` seulement si l'utilisateur le demande ou avant une version.
- Si l'utilisateur vise une chose (« ça consomme au repos »), lancer seulement sa partie.
- Le robot travaille hors écran, dans `build/torture` (environ 1 Go, effacé à la fin), avec sa propre
  configuration. Ne jamais lancer `ik_torture` à la main avec celle de l'utilisateur.

## 2. Lire

Journaux : `build/torture-journaux/<partie>.txt`.
- `VERDICT bon` ou `à voir`, `PROBLÈME …` : seuil dépassé, délai, question inattendue. Les seuils sont dans
  `tests/torture/Robot.cpp` ; ne pas les relever pour faire passer un résultat.
- `début`, `fin` : médianes du premier et du dernier quart. Un écart net = ralentissement avec le temps.
- `Blocages` : ce que l'utilisateur voit se figer, avec l'objet responsable.
- `MES` : `rss` est la mémoire vue par le système, `tas` ce qui est vraiment utilisé. `rss` seul qui monte
  n'est pas une fuite.

Référence (2026-12-17, 12 cœurs). Elle ne vaut que pour une machine comparable : sur une machine plus
modeste (deux cœurs), comparer deux passages faits sur cette même machine, avant et après un changement, et
ne pas conclure à une régression parce que les chiffres dépassent ceux-ci. Les seuils de `Robot.cpp` restent
les mêmes partout ; un `à voir` sur petite machine est à refaire sur le PC avant d'en chercher la cause.

| Mesure | Médiane | 99 % |
|---|---|---|
| frappe (3 fenêtres à fond) | 2 ms | 11 ms |
| défiler | 3 ms | 12 ms |
| changer d'onglet | 5 ms | 15 ms |
| ouvrir un fichier | 11 ms | 22 ms |
| `ctrl-p` (30 000 fichiers) | 13 ms | 30 ms |
| cahier repris à une autre fenêtre | 70 à 175 ms | 260 ms |
| frappe, 100 000 lignes | 20 ms | 33 ms |
| frappe, une ligne de 1 Mo | 50 ms | 67 ms |
| frappe, journal de 90 Mo | 127 ms | 241 ms |

Mémoire : 75 Mo avec 25 onglets, 217 Mo au pire sous torture, 71 Mo après 200 onglets fermés.
Processeur : 0 % au repos, 5 % d'un cœur à rythme humain. Fuites : moins de 1 Ko par fois.

## 3. Trouver la cause

1. Se méfier du robot d'abord : une lenteur qui grandit peut venir de ce qu'il accumule (onglets jamais
   fermés, notes qui s'allongent). Refaire l'action seule, dans un petit programme hors du dépôt.
2. Comparer à un `QsciScintilla` nu : lenteur d'Inkwell ou de la bibliothèque ? Même dans ce second cas, un
   réglage peut l'éviter (cache de mesures, accessibilité en veille : voir `EditorTab`, `EditorAccessibility`).
3. Faire varier une seule chose à la fois : taille, place du curseur, langage, réglage.
4. Fuite : répéter longtemps. Un cache borné plafonne (QPixmapCache : 10 Mo), une fuite jamais.
5. Une hypothèse n'est rapportée comme cause que si la retirer fait disparaître la lenteur.

## 4. Rapport

Court, pour l'utilisateur qui lit souvent sur téléphone : le verdict d'abord, puis trois lignes (réactivité,
mémoire, processeur) plutôt qu'un tableau, la machine de la mesure, ce qui a changé
depuis la référence, ce qui rame vraiment et dans quel cas concret. Dire aussi ce qui n'est pas couvert :
temps réel de 8 h, écran réel et xrdp, coffre chiffré, IA.

## 5. Corriger (seulement si l'utilisateur le demande)

- Mesure avant, correctif minimal, mesure après avec la même partie.
- Test Qt Test sur le comportement (jamais sur une durée : trop fragile), `scripts/valider.sh` vert.
- `docs/JOURNAL.md`, et la référence ci-dessus si elle a changé. Pas de commit sans demande.
- Nouvelle fonction d'Inkwell : lui ajouter un geste dans `Robot`, et une ligne dans `leaks()` si elle ouvre
  et ferme quelque chose.
