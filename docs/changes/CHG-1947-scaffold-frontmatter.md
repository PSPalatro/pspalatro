---
type: doc
status: done
area: project
tags: [template]
---

# CHG-1947-scaffold-frontmatter

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

`scripts/workflow/chg-new.sh` substituted **line 1** of `docs/changes/TEMPLATE.md`
with the title. Line 1 is the opening `---` of the frontmatter fence, so every
record the project's own scaffold produced had:

- no opening fence — `type`/`status`/`area`/`tags` were body text, not metadata;
- two H1s — the real title, plus the the unfilled kebab-name placeholder, which was
  never the substitution target;
- a stray `-e` line above `## See Also`, inherited from `TEMPLATE.md`.

`scripts/check-chg-record.sh` reads the first `^# ` as the record's H1, so it read
the placeholder and rejected the project's own output. Every record needed
hand-repair before the gate went green — which is what #1937's record did tonight —
and the repair was unchecked: `git status` is silent about a malformed record, the
same failure mode #1933 hit.

## Approach

Substitute the H1 placeholder by content rather than by line number, so the fence
is never a substitution target. `TEMPLATE.md` loses the stray `-e`, drops its
placeholder task checkboxes (the gate rejects unfilled ones, so a scaffold could
never pass it), and its id hint no longer carries the literal placeholder id.

Then the check the issue asks for: `tests/unit/check_chg_scaffold_selftest.sh`
scaffolds into throwaway repos carrying the **real** scaffold and the **real** gate,
and asserts the output opens its own frontmatter, carries exactly one H1 with the
real id, holds no stray characters, and passes `check-chg-record.sh` unedited. Its
teeth are proved by driving the pre-fix sed back into a copy of the script and
asserting that output both loses the fence and fails the gate. Wired into
`tests/unit/Makefile` `run:` and mirrored at the root as `make check-chg-scaffold`.

## Tasks

- Substitute the template's kebab-name H1 in `chg-new.sh` instead of line 1
- Remove the stray `-e` and the placeholder task checkboxes from `TEMPLATE.md`
- Add `tests/unit/check_chg_scaffold_selftest.sh` with a pre-fix teeth case
- Wire it into `tests/unit/Makefile` `run:` and add `make check-chg-scaffold`

## Verification

- [x] `bash tests/unit/check_chg_scaffold_selftest.sh` — OK (scaffold → gate, plus
      the pre-fix case failing)
- [x] `bash scripts/check-chg-record.sh` — ok on this branch's own scaffolded record
- [x] `make pre-merge-check`

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md`
  - [ ] `docs/project/REFERENCES.md`
  - [ ] `docs/project/WORKFLOWS.md`
  - [ ] `docs/ARCHITECTURE.md`
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

The selftest asserts structure on the scaffold's output *and* through the gate, so
neither half can pass while the other fails. It reproduces the pre-fix sed in a
copy rather than checking in a second script: a second script would drift from the
one it is meant to stand for, which is the same class of defect this issue is about.

### Does this fix remove the `-e` class? Not entirely — and here is the rest of it

The stray `-e` is gone from `TEMPLATE.md`, so no record scaffolded from it carries
one. But the artifact is **not** confined to this generator, and leaving that
unstated would hand the next person the same search:

- **Source.** `scripts/add-see-also.sh:51` writes its section with
  `echo -e "\n## See Also\n\n$see_also"` inside a `find … -exec sh -c` block. `/bin/sh`
  on macOS is bash-in-posix-mode, where `echo` does **not** expand `-e`, so it prints
  the flag literally: `sh -c 'echo -e "hello"'` → `-e hello`. That script ran over 279
  documents in 945154d7 and put the line in **264** of them — 197 under
  `docs/changes/`, including `CHG-1495-screen-shake-default.md:72`. `TEMPLATE.md` was
  one of the 279, which is how `chg-new.sh` inherited it.

So the `-e` was never *this* generator's; `TEMPLATE.md` was a carrier. Fixing the
carrier stops new records inheriting it, and fixing the carrier is one line in
`add-see-also.sh` (`printf` instead of `echo -e`). That is deliberately **not** in
this change: it is a second thing in a PR, and the 263 already-written documents
need their own sweep with its own review. Filed as the obvious follow-up.

### Merge note

This branch merged `github/main` (30eb41f3, 4bba4258) to clear an INDEX.md
conflict; four records landed on main in the meantime and all four rows are kept.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]