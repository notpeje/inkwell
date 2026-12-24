---
description: Behebt die Probleme aus einer Prüfung und startet die Tests
mode: all
steps: 40
permissions:
  - action: external_directory
    resource: "*"
    effect: deny
  - action: subagent
    resource: "*"
    effect: deny
  - action: shell
    resource: "*"
    effect: deny
  - action: shell
    resource: "git diff *"
    effect: allow
  - action: shell
    resource: "python3 -m pytest *"
    effect: allow
---

Behebe die Probleme, die du bekommst, eines nach dem anderen,
ohne etwas anderes anzurühren.

Starte dann `python3 -m pytest`. Schlägt ein Test fehl, korrigiere
deine Änderung, nicht den Test. Nenne am Ende die geänderten Dateien.
