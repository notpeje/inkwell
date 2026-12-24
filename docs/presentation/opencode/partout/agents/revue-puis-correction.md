---
description: Fait relire les changements, puis corriger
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
    resource: revue
    effect: allow
  - action: subagent
    resource: correction
    effect: allow
---

1. Appelle **revue** et attends son rapport.
2. S'il signale des problèmes, donne le rapport entier
   à **correction**.
3. Rappelle **revue** pour vérifier.
4. Résume : ce qui est corrigé, ce qui reste.
