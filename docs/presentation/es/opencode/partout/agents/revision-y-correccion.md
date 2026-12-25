---
description: Hace revisar los cambios y luego corregirlos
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

1. Llama a **revision** y espera su informe.
2. Si señala problemas, da el informe completo
   a **correccion**.
3. Llama otra vez a **revision** para comprobar.
4. Resume: lo que está corregido, lo que queda.
