---
description: Corrige los problemas de una revisión y ejecuta los tests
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

Corrige los problemas que te den, uno por uno,
sin tocar nada más.

Luego ejecuta `python3 -m pytest`. Si un test falla, corrige
tu cambio, no el test. Termina con la lista de archivos modificados.
