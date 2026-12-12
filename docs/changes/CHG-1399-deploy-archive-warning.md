---
type: change
status: archived
area: project
tags: [chg, deploy,archive,warning]
created: |
---

# CHG-1399-deploy-archive-warning

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

`make deploy-ppsspp` is the documented way to provision the golden harness's runtime (the
five-screen set from CHG-1359), and the one step that ships the game archive was silenced:

```make
Makefile:384 (before)
	-cp "$(LOVE_ARCHIVE)" "$(PSP_DIR)/$(ARCHIVE_NAME)" 2>/dev/null || true
```

`LOVE_ARCHIVE = Balatro V0.11/game.love` (Makefile:363) is **gitignored** (`.gitignore:37`)
and absent from every checkout, because it is licensed game data. On a fresh worktree the copy
therefore did nothing, `deploy` still exited 0, and the runtime it had just "provisioned" could
not boot — the game fails init at `archive_open`.

The failure surfaced later, in the one place that could not explain it:

```
$ make golden-test
GOLDEN FAIL: no --runtime dir provided (the game needs its .love archive + flat assets)
             --require-runtime is set, so an unrunnable golden check is an error rather than a pass.
             See tests/integration/golden/README.md for how to provision the runtime ...
```

— while that README said, in its own words,
`make deploy-ppsspp      # once: provisions the runtime (flat assets + archive)`.

Found while verifying main's tip (`096a51d0`): of ~30 deployed game dirs under
`~/.config/ppsspp/PSP/GAME/`, only **2** contained `Balatro.exe`. The verification only
proceeded after copying the 54,536,299-byte archive from a good dir into the new one.

Why it earns a change: deploy is the *only* provisioning step, so the gap makes the visual
gate unrunnable for anyone on a fresh worktree — and it fails with a message that reads as a
broken gate rather than a missing prerequisite. The harness itself holds the opposite standard
(`--require-runtime` exists precisely so "could not run" is never read as "passed"); the
provisioning step should not be the one place that stays silent.

## Approach

- **Makefile** — the archive step now reports what it did, in the same shape as the guard that
  sits immediately below it (the `anim_frames.bin` block): copy when the source exists,
  otherwise print a WARNING naming the missing path, the consequence, both remedies, and the
  README section that documents them.
- Deliberately **non-fatal** (exit 0). CI deploys with `|| true` (`.github/workflows/ci.yml:208`)
  and contributors legitimately deploy for EBOOT/asset work without owning the licensed file, so
  failing here would break paths that never boot the game. The hard signal stays where it
  belongs: `golden-test`'s exit 2.
- **`tests/integration/golden/README.md`** — the "Running it locally" block no longer claims
  deploy provisions the archive. It states the condition, and gives the fallback
  (`GOLDEN_RUNTIME` pointing at a deploy dir that has one) with the `ls` recipe to find such a dir.
- **`psp-latro-tests` skill** — corrected to match; it repeated the same false claim, which is
  how the gap was found in the first place.

## Tasks

- [x] Makefile guard
- [x] golden README correction
- [x] skill corrected
- [x] both cases verified against the real `deploy` rule

## Verification

- **case 1 — archive absent** (the fresh-worktree case): `make deploy-ppsspp` → exit **0**,
  exactly one WARNING group naming `Balatro V0.11/game.love`, the `archive_open` consequence and
  both remedies; `Balatro.exe` **absent** from the deploy dir.
- **case 2 — archive staged** at `Balatro V0.11/game.love` (54,536,299 bytes): `make deploy-ppsspp`
  → exit **0**, **no** WARNING, `Balatro.exe` present in the deploy dir at the same byte size.
- the staged archive and the deploy dir were removed afterwards; the worktree then held only
  this change (Makefile, golden README, CHG record, INDEX row).
- `bash scripts/check-chg-record.sh` rc=0; `bash scripts/check-context.sh` rc=0.
- gate behaviour unchanged: `make golden-test` still exits 2 when the runtime has no archive —
  that is the behaviour that sent me here, and it is the correct one.

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [ ] `.opencode/agents/context/<role>.md` (if file ownership changed)
  - [ ] `.opencode/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `.opencode/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [x] `tests/integration/golden/README.md` — the claim this change corrects
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- `deploy` still exits 0 without the archive, by design. The guard's job is to remove the
  silence, not to police who holds a licensed copy; the failure belongs to the gate that needs
  a runnable runtime, and it already fails closed.
- The README's "known-good deploy dir" recipe is the durable path for a fresh worktree, and it
  is now written where the harness's error message points.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
