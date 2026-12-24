---
description: Has the changes reviewed, then fixed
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

1. Call **review** and wait for its report.
2. If it reports problems, give the whole report
   to **fix**.
3. Call **review** again to check.
4. Sum up: what is fixed, what is left.
