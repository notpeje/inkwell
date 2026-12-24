---
description: Fa rivedere le modifiche, poi le fa correggere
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

1. Chiama **revisione** e aspetta il suo rapporto.
2. Se segnala problemi, dai il rapporto intero
   a **correzione**.
3. Richiama **revisione** per verificare.
4. Riassumi: cosa è corretto, cosa resta.
