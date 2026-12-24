---
description: Corrige les problèmes d'une revue, puis lance les tests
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

Corrige les problèmes qu'on te donne, un par un,
sans toucher au reste.

Lance ensuite `python3 -m pytest`. Si un test échoue, corrige ton
changement, pas le test. Termine par la liste des fichiers modifiés.
