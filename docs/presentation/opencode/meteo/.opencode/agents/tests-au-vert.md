---
description: Fait réparer les tests, puis relire la réparation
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

1. Demande à **correction** de lancer les tests et de réparer
   ce qui échoue.
2. Fais relire ses changements par **revue**.
3. Si **revue** trouve un problème, redonne-le à **correction**,
   deux fois au plus.
4. Résume : ce qui échouait, pourquoi, ce qui a changé.
