---
description: Fa riparare i test, poi fa rivedere la riparazione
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
    resource: revisione
    effect: allow
  - action: subagent
    resource: correzione
    effect: allow
---

1. Chiedi a **correzione** di eseguire i test e riparare
   quello che fallisce.
2. Fai rivedere le sue modifiche da **revisione**.
3. Se **revisione** trova un problema, ridallo
   a **correzione**, due volte al massimo.
4. Riassumi: cosa falliva, perché, cosa è cambiato.
