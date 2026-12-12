# CHG-1907-dotfile-path-blind-spot

## A dead path no gate could see

| Field | Value |
|-------|-------|
| Created | 2026-09-28 |
| Last updated | 2026-09-28 |
| Owner | build agent |

## Context

`AGENTS.md:112` cited `.opencode/agent/classifier_instructions.md`, which does
not exist. The repo-health plan (#1895) recorded F4 as "`AGENTS.md` is not listed
in `docs/README.md`, so the one file every agent reads first is the one no gate
checks its paths against."

**That diagnosis was wrong**, and the way it was wrong is why this record exists.

## Approach

### Test the plan's claim before acting on it

The plan said the gate did not read `AGENTS.md`. Appended a deliberate dead path
(`docs/does-not-exist-probe.md`) to the file and ran the checker:

```
· dead path: AGENTS.md names `docs/does-not-exist-probe.md`, which does not exist
```

The gate **already** reads it — `link_targets` is
`[d for d in docs if not is_exempt(d)] + root_md`. Indexing `AGENTS.md` in
`docs/README.md` would have bought nothing, so that plan checkbox is dropped
rather than done.

### The real cause: a prefix allowlist

`REPO_PATH` matched seven prefixes — `docs src scripts tests tools assets specs` —
so `.opencode/…` was **structurally unread**. Not exempted; the rule never matched
the token at all. A stale tool-instruction path is exactly what lives in a
repository-level dotfile directory, which is why the set was too narrow to be
noticed.

`REPO_PATH` now also matches `\.[A-Za-z0-9_-]+/`.

### Fixes

- `AGENTS.md:112` — dead pointer repointed to `docs/jev-integration.md`
- `AGENTS.md` — new **Documentation Is Canonical** section, so the #1897 class (an
  unindexed corpus contradicting `docs/`) has a written rule
- `SECURITY.md:18` — the policy claimed to cover `.github/workflows/`, which does
  not exist. Not a stale path but a **claim a reporter would act on**; allow-listing
  alone would have left the misleading sentence standing, so the text now scopes
  workflows as "if any are added" and names why there are none
- `ABSENT_CUE` — learned `disabled` and `off`

## Tasks

- [x] Test the plan's F4 claim rather than implementing it
- [x] Repoint the dead `.opencode/` citation
- [x] Widen `REPO_PATH` to dotfile directories
- [x] Allow-list the three paths widening revealed, each with why it is absent
- [x] Correct `SECURITY.md`'s scope claim
- [x] Teach `ABSENT_CUE` that a retired *capability* reads as absent
- [x] Add the canonical-corpus rule to `AGENTS.md`
- [x] Two selftest cases, and a control run proving the new rule bites

## Verification

- [x] `python3 scripts/check-doc-index.py` — exit 0, 125 documents
- [x] `make -C tests/unit check-doc-index-selftest` — 25 cases (was 23)
- [x] **Control:** with the `REPO_PATH` dotfile branch removed, exactly case 24
      fails and nothing else. A green selftest would not have shown this.
- [ ] `make pre-merge-check` — run before merge

## Context sync

- [x] Yes — `AGENTS.md` now carries the canonical-corpus constraint that #1897
      established by example

## Notes

**Widening the rule found three more dead paths the blind spot had been hiding**,
which is the argument for doing it rather than only fixing the one line:

- `docs/project/REFERENCES.md:25` — `.opencode/skills/`, retired with the opencode
  platform (#1384). The line was already correct, including a `git show` recovery
  command
- `docs/archive/ORIENTATION-v1.6.md:165` — `.github/workflows/ci.yml`, "CI disabled
  per CHG-1025", already correct as written
- `SECURITY.md:18` — the one that was actively misleading

**A retired capability did not count as absent, only a retired file.** Allow-listing
`ci.yml` produced `unmarked dead path` against a line reading "CI disabled per
CHG-1025" — plainly stating the workflow is gone. `ABSENT_CUE` listed `retired`,
`removed`, `no longer`, and never `disabled`. Both are now in the cue. The rule was
right, the document was right, and the gate was still wrong about the vocabulary
of absence.

**The first control run was ambiguous and was redone.** A `sed` and a Python
replace were both issued against the same file; the Python reported no change
while the selftest reported 2 failures, so which edit caused them was unknowable
from the output. Re-ran with a single verified substitution and read the failing
case names. One variable at a time.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
