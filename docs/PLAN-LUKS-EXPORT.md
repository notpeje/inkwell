# Plan — Cahier : abandon de gocryptfs (LUKS) et export chiffré

Préparé le 18 décembre 2026 pour une session Claude Code. À transformer en
`## Étape 42` dans `docs/ROADMAP.md` (proposition en fin de document), puis à
supprimer une fois l'étape faite.

## Décision

- Le chiffrement du cahier quitte Inkwell. Le disque entier est chiffré avec
  **LUKS** : les notes sont protégées au repos par le système, pas par l'éditeur.
- Inkwell garde seulement un **export et un import** du cahier dans **un seul
  fichier compressé et chiffré**, pour sauvegarder ou transférer le cahier.
- Ce qu'on perd, en connaissance de cause : le verrouillage du cahier au clavier
  et après inactivité. Une fois la session ouverte, le cahier est lisible. Le
  verrouillage de l'écran fait ce travail.

## 1. Avant tout : sortir le cahier actuel de gocryptfs

Si le cahier en service est un coffre gocryptfs, le passer en clair **avant**
de supprimer le code (le disque LUKS protège la copie) :

```
mkdir /tmp/cahier-ouvert
gocryptfs ~/cahier-coffre /tmp/cahier-ouvert
cp -a /tmp/cahier-ouvert/. ~/cahier/
fusermount -u /tmp/cahier-ouvert
```

Puis `notebook.path` vers le dossier en clair, et vérifier que tout est là avant
de supprimer l'ancien coffre. Le dire dans le CHANGELOG de la version.

## 2. Ce qu'on retire

Code (`src/notebook`) et liste `inkwell_core` du `CMakeLists.txt` :
- `Vault`, `VaultController`, `VaultPresence`, `VaultPrompts`, `Keyring`
- `VaultArchive` est remplacé par le nouvel export (voir 3)
- Branchements dans `MainWindow` (bascule, fermeture de la dernière fenêtre,
  détection du coffre resté ouvert après plantage), `NotebookLocator`

Réglages (`NotebookSettings`, `Config.cpp`, config par défaut, `docs/CONFIG.md`) :
- `notebook.lockAfterMinutes` et `notebook.keyring` supprimés
- Une ancienne config qui les contient doit continuer à se charger : clé ignorée
  sans erreur bloquante (vérifier ce que fait `Config` des clés inconnues ; au
  pire, un avertissement « réglage abandonné »)

Commandes (`docs/CONFIG.md`, palette, raccourcis) :
- `notebook:lock` (et son raccourci `ctrl-alt-v`, libéré), `notebook:change-password`,
  `notebook:encrypt` supprimées
- `notebook:export` / `notebook:import` gardées, avec le nouveau sens (voir 3)

Paquet et diagnostic :
- `CPACK_DEBIAN_PACKAGE_SUGGESTS` : retirer `gocryptfs` et `libsecret-tools`
- `HealthCheck` (`ik --doctor`) : retirer la ligne gocryptfs
- README : retirer la mention gocryptfs

Tests : `tst_vault.cpp` supprimé ; adapter `tst_config.cpp` et `tst_notebook.cpp`.

## 3. Nouvel export / import

### Format

Un fichier `cahier-AAAA-MM-JJ.tar.gpg` : archive tar du dossier du cahier,
chiffrée en symétrique par **gpg** (AES-256, passphrase).

Pourquoi gpg plutôt que age : `age -p` lit la passphrase uniquement sur un
terminal, il ne peut pas la recevoir d'une fenêtre Qt. gpg accepte
`--batch --pinentry-mode loopback --passphrase-fd 0`. Et `gnupg` est présent sur
presque toutes les Debian de bureau. gpg compresse déjà (zlib) : pas besoin de
zstd en plus.

Lisible sans Inkwell, à documenter dans `docs/CONFIG.md` :
```
gpg -d cahier-2026-12-18.tar.gpg | tar -x -C ~/cahier-restaure
```

### Export (`notebook:export`, mode cahier)

1. Enregistrer les onglets du cahier.
2. Demander le fichier de sortie (nom proposé : `cahier-<date>.tar.gpg`).
3. Demander la passphrase **deux fois** (confirmation), jamais stockée, jamais
   en argument de ligne de commande ni dans l'environnement.
4. `tar` du dossier du cahier vers un fichier temporaire **à côté du fichier de
   sortie** (le disque est chiffré, la copie en clair temporaire est acceptable),
   en excluant ce qui se reconstruit : index du cahier, session, copies de secours.
5. `gpg --symmetric --cipher-algo AES256 --batch --pinentry-mode loopback
   --passphrase-fd 0 -o <sortie>.tmp <archive temporaire>` ; passphrase écrite
   sur l'entrée standard de QProcess, qui est ensuite fermée.
6. Renommer `<sortie>.tmp` en `<sortie>` seulement si tout a réussi ; supprimer
   l'archive temporaire dans tous les cas.
7. Garder la règle actuelle : date du fichier = date de la note la plus récente.
8. Jauge de progression et message d'erreur clair (gpg absent, mauvaise
   passphrase, disque plein).

### Import (`notebook:import`)

1. Choisir le fichier, demander la passphrase.
2. `gpg -d` vers une archive temporaire, puis `tar -x` dans un **nouveau dossier
   à côté du cahier**. Refuser les chemins absolus, les `..` et les liens qui
   sortent de l'archive (comme l'actuel `VaultArchive::extract`).
3. Garder l'avertissement actuel avant d'écraser un cahier plus récent.
4. Échanger les dossiers seulement si tout a réussi ; l'ancien cahier est renommé
   (`<cahier>-avant-import-<date>`), jamais supprimé automatiquement.

### Où ranger le code

Une classe `NotebookArchive` (`src/notebook/NotebookArchive.h/.cpp`) qui remplace
`VaultArchive` : `write(dir, file, passphrase, newest, parent, error)` et
`extract(file, passphrase, dir, parent, error)`. Les dialogues de passphrase
restent hors de cette classe pour qu'elle soit testable sans fenêtre.

### Paquet et diagnostic

- `CPACK_DEBIAN_PACKAGE_SUGGESTS` : ajouter `gnupg`
- `ik --doctor` : ligne `gpg` (« export chiffré du cahier », `sudo apt install gnupg`)

### Tests (`tst_notebookarchive.cpp`)

- Aller-retour export puis import : mêmes fichiers, mêmes contenus
- Mauvaise passphrase : erreur, aucun dossier créé, cahier intact
- Fichier qui n'est pas un export : refusé
- Archive piégée (`../`, chemin absolu, lien vers l'extérieur) : refusée
- Échec au milieu : pas de fichier de sortie partiel
- gpg absent : message clair (sauter le test si gpg manque sur la machine)
- Index, session et copies de secours absents de l'archive

## 4. Docs à mettre à jour

`docs/ROADMAP.md`, `docs/JOURNAL.md`, `docs/ARCHITECTURE.md` (retrait du
coffre, nouvelle classe), `docs/CONFIG.md` (réglages, commandes, lecture de
l'export sans Inkwell), README, `docs/CHANGELOG.md` à la release (migration).
Passer `/audit-securite` sur l'export et l'import une fois faits.

## Proposition pour la ROADMAP

```
## Étape 42 — Cahier sous LUKS, export chiffré
- [ ] Cahier gocryptfs passé en clair sur le disque LUKS (manuel, avant tout)
- [ ] Coffre, trousseau et verrouillage retirés ; anciens réglages ignorés sans erreur
- [ ] Export et import en un seul fichier tar chiffré par gpg, passphrase jamais stockée
- [ ] `.deb` et `ik --doctor` : gnupg suggéré, gocryptfs et libsecret-tools retirés
- [ ] Tests, puis audit de sécurité
```
