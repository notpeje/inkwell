---
description: Hace reparar los tests y luego revisar la reparación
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
    resource: revision
    effect: allow
  - action: subagent
    resource: correccion
    effect: allow
---

1. Pide a **correccion** que ejecute los tests y repare
   lo que falle.
2. Haz que **revision** revise sus cambios.
3. Si **revision** encuentra un problema, devuélvelo
   a **correccion**, dos veces como máximo.
4. Resume: qué fallaba, por qué, qué ha cambiado.
