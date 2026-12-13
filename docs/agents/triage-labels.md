---
type: reference
status: done
area: tooling
---

# Triage Labels

**Reference** — the five canonical triage roles, mapped onto the label strings this tracker
actually uses.

| Role in the skills  | Label in this tracker | Meaning                                     |
| ------------------- | --------------------- | ------------------------------------------- |
| `needs-triage`      | `needs-triage`        | Maintainer needs to evaluate this issue     |
| `needs-info`        | `needs-info`          | Waiting on the reporter for more information |
| `ready-to-build`    | `ready-for-agent`     | Fully specified, unblocked, ready to start  |
| `needs-decision`    | `ready-for-human`     | Needs a maintainer's decision or sign-off   |
| `wontfix`           | `wontfix`             | Will not be actioned                        |

Two category labels sit alongside them: `bug` and `enhancement`. Every triaged issue carries
exactly one category label and one state label; conflicting state roles are flagged to the
maintainer rather than auto-fixed.

When a skill names a role ("apply the `ready-to-build` label"), use the string in the middle
column.

## Why the names differ

Upstream renamed `ready-for-agent`/`ready-for-human` to `ready-to-build`/`needs-decision` on
2026-11-11: the old strings describe the *executor*, which matters only to the workflow, on a
tracker that contributors and reviewers also read. This repo keeps the old strings because
40+ issues, the wayfinder map and the triage scripts already carry them, and relabelling buys
nothing a stranger can see. The mapping above is what lets the new role names work against the
existing labels; only the strings differ, not the states.
