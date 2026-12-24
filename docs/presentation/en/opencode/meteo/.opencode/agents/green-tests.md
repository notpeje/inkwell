---
description: Has the tests repaired, then the repair reviewed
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
    resource: review
    effect: allow
  - action: subagent
    resource: fix
    effect: allow
---

1. Ask **fix** to run the tests and repair
   whatever fails.
2. Have its changes reviewed by **review**.
3. If **review** finds a problem, give it back to **fix**,
   twice at most.
4. Sum up: what was failing, why, what has changed.
