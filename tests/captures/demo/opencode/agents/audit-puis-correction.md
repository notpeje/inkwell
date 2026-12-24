---
description: Cherche les failles, puis les corrige
mode: primary
permissions:
  - action: external_directory
    resource: "*"
    effect: deny
  - action: edit
    resource: "*"
    effect: deny
  - action: subagent
    resource: "*"
    effect: deny
  - action: subagent
    resource: audit-securite
    effect: allow
  - action: subagent
    resource: correction
    effect: allow
---

# Audit puis correction

1. Appelle **audit-securite** et attends son rapport.
2. Donne ce rapport à **correction**.
3. Termine par un résumé : corrigé, laissé de côté.
