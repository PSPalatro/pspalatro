# CHG-2139-sfo-prerequisites

**PARAM.SFO had no prerequisites, so the XMB title and DISC_ID stayed frozen
while the ELF's build number moved.**

**Issue:** #2139
**Branch:** `fix/2139-sfo-prerequisites`

## The defect

PSPSDK's `build.mak:195` declares:

```make
$(PSP_EBOOT_SFO):
	$(MKSFO) $(SFOFLAGS) '$(PSP_EBOOT_TITLE)' $@
```

No prerequisites. Once `PARAM.SFO` exists, make never regenerates it:

```
$ make -n PARAM.SFO PSP_EBOOT_TITLE='PSPalatro v99999'
make: `PARAM.SFO' is up to date.

$ make -n EBOOT.PBP DISC_ID=STALE-PROOF | grep -cE 'sfo|psp-sfo|psp-create'
0
```

The values it should track are all set in this repo — `VERSION_TAG`
(`Makefile:447`, moves on every commit), `PSP_EBOOT_TITLE` (`Makefile:452`) and
`DISC_ID` (`Makefile:491`, the per-worktree save-segregation key). None was a
prerequisite.

## Why it is not only a stale string

AGENTS.md §Versioning states the guarantee this voids:

> the build number is the number of commits in the tree being built … so **two
> different builds can never present the same number**

That held in the ELF (`-DVERSION_SHORT`) and not in the SFO, which is what the
player reads first. This is the same failure that retired `v0.14.2` — *"two
different builds presented identically and neither a launch nor a screenshot
told you which one you had"* — reached a different way.

The DISC_ID half is independent. #1316 exists because parallel worktrees must
not share SAVEDATA, and `check-disc-id-isolation.sh` gates the **source** side:
it proves `-DDISC_ID` and the C macro derive correctly. It could not see that the
artefact the console actually reads was frozen. The isolation the gate enforced
was not the isolation the console used.

Same class as #2140 (`EBOOT.PBP` packed media it did not depend upon) and #2137.

## The fix

A prerequisite on a **stamp whose content encodes the tracked values**:

- values unchanged → the stamp's bytes are identical, `cmp` succeeds, it is not
  touched, its mtime stays put, and the SFO stays up to date;
- any value changed → the bytes differ, the stamp is rewritten, its mtime moves,
  and the SFO rebuilds.

A phony prerequisite would have rebuilt the SFO on every make — correct, but
wrong in the other direction: it re-packs a byte-identical file forever and
forces a needless relink.

Only the *prerequisite* is declared here. build.mak keeps the recipe: a second
recipe would override it and silently drop the `mksfoex` call.

## The guard: `scripts/check_sfo_prerequisites.sh`

Not a text check. #2159's lesson is that a file which says the right thing is not
a file which does the right thing, so this runs real builds and observes:

1. a changed `PSP_EBOOT_TITLE` regenerates the SFO **and the new title reaches the
   bytes**;
2. unchanged values do **not** regenerate it — so the fix is not a
   rebuild-everything hammer;
3. a changed `DISC_ID` regenerates it too, and the id reaches the bytes;
4. `make EBOOT.PBP` with a new `DISC_ID` runs a `mksfoex` step — the packaging
   path the stale proof was taken through.

Wired into `pre-merge-check` as step 0e-2, immediately after the DISC_ID guard it
complains about.

**Proven in both directions:** 5/5 on the fixed tree; with the `Makefile`
reverted, three targeted failures — the title not regenerating, the DISC_ID not
regenerating, and `EBOOT.PBP` running no `mksfoex` step at all.

### Three bugs the guard had while being written

Recorded because each one made the guard report a failure that had nothing to do
with what it was checking:

- It prepended `$HOME/pspdev/psp/bin`, which does not contain `mksfoex` here.
  `PSPSDK=$(shell psp-config --pspsdk-path)` then resolved to nothing, the
  `build.mak` include never happened, and make said *"No rule to make target
  `PARAM.SFO`"* — a failure the guard attributed to the SFO wiring. A hardcoded
  toolchain path in a gate is the mistake it was written to catch.
- It resolved the repo root as `../..` from `scripts/`, landing in `~/projects`,
  which has no Makefile and produced the same misleading error.
- It silenced make's output, so the diagnosis above took several passes to reach.
  It now captures and prints the build log.

The guard skips with a message when PSPSDK is unavailable, rather than passing
quietly.

**Refs:** #2139, #2159, #2140, #2137, #1316