# Sécurité

## Signaler une faille

Ne pas ouvrir d'issue publique : utiliser le
[signalement privé](https://github.com/notpeje/inkwell/security/advisories/new) de GitHub.

Indiquer la version (`ik --version`), la distribution, ce qu'il faut ouvrir ou faire, et l'effet obtenu.
Un dépôt ou un fichier d'exemple aide beaucoup.

## Ce qui compte comme une faille

Ouvrir un projet, un dépôt Git, un fichier ou un cahier venu d'ailleurs ne doit jamais, à soi seul, exécuter
une commande, écrire hors du projet ou envoyer des données. Tout contournement est une faille.

Lancer soi-même un script, un agent ou une commande du terminal exécute du code : c'est leur rôle.

## Versions suivies

Seule la [dernière version](https://github.com/notpeje/inkwell/releases/latest) reçoit des correctifs.
