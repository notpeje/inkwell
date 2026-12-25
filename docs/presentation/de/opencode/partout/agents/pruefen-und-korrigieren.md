---
description: Lässt die Änderungen prüfen, dann korrigieren
mode: primary
permissions:
  - action: external_directory
    resource: "*"
    effect: deny
  - action: edit
    resource: "*"
    effect: deny
  - action: shell
    resource: "*"
    effect: deny
  - action: subagent
    resource: "*"
    effect: deny
  - action: subagent
    resource: pruefung
    effect: allow
  - action: subagent
    resource: korrektur
    effect: allow
---

1. Rufe **pruefung** auf und warte auf den Bericht.
2. Meldet er Probleme, gib den ganzen Bericht
   an **korrektur**.
3. Rufe **pruefung** zur Kontrolle noch einmal auf.
4. Fasse zusammen: was behoben ist, was bleibt.
