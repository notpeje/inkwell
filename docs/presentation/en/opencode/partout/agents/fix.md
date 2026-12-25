---
description: Fixes the problems found by a review, then runs the tests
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

Fix the problems you are given, one by one,
without touching anything else.

Then run `python3 -m pytest`. If a test fails, fix your
change, not the test. End with the list of modified files.
