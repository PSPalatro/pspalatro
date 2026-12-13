---
type: change
status: archived
area: build
tags: [chg, ci,svg,converter]
created: |
---

# CHG-1374-ci-svg-converter

| Field | Value |
|-------|-------|
| Created | 2026-09-12 |
| Last updated | 2026-09-12 |
| Owner | build agent |

## Context

The PSP Build job could not produce an EBOOT on Linux at all (#1374). `make EBOOT.PBP` reached the SVG→PNG rule, `tools/svg2psp.sh` found neither `rsvg-convert` nor ImageMagick's `convert`, and exited with an instruction the workflow never followed:

```
ERROR: No SVG converter found.
Install: brew install librsvg  (macOS)
Or:      apt-get install librsvg2-bin  (Linux)
make: *** [Makefile:635: assets/generated/svg-out/blind_panel_big.png] Error 1
make: *** Waiting for unfinished jobs....
```

The job installs `make libzip-dev libvorbis-dev liblzma-dev xz-utils python3-pil` — everything except that. So the build dies in asset generation, no EBOOT is packed, and the dependent boot-smoke job is skipped for want of a binary.

**The rule fires on every fresh Linux checkout, not just on asset edits.** `Makefile:634` is

```
$(GENERATED_TEXS): assets/generated/svg-out/%.png: assets/generated/svg/%.svg tools/svg2psp.sh
```

so a PNG is stale when either prerequisite is newer. A fresh clone writes them in git-index order, and both are written *after* the target — measured in a pristine `git clone` of main:

```
assets/generated/svg-out/blind_panel_big.png  1789218486176586282
assets/generated/svg/blind_panel_big.svg      1789218486186373678   (+10 ms)
tools/svg2psp.sh                              1789218486468775551   (+283 ms)
```

Ubuntu's GNU make 4.x compares sub-second timestamps, so all 16 textures look out of date and regenerate. Apple's `/usr/bin/make` is 3.81, which compares whole seconds — every mtime compares equal, `make -n EBOOT.PBP` in a pristine clone plans **0** conversions, and the machine that does have `rsvg-convert` never notices. That is precisely why this stayed invisible until CI ran.

Decisive either way: 5 of the 16 SVGs — `shop_panel`, `sidebar_bg`, `sidebar_blind_select`, `sidebar_ingame`, `sidebar_shop` — have no committed PNG at all, so those conversions are required regardless of make's timestamp granularity. Any machine without a converter cannot build a fresh checkout, full stop.

## Approach

Add `librsvg2-bin` to the PSP Build job's `Install host packages` step, with a comment naming the rule that needs it, so the dependency is stated where the other host packages are.

One line, in the job that lacks it. The Boot Smoke job does not build assets and is unaffected.

## Tasks

- [x] add `librsvg2-bin` to PSP Build's host packages
- [x] comment the dependency (rule + why a fresh checkout triggers it)
- [x] change record + INDEX row

## Verification

- [x] `python3 -c "import yaml,sys; yaml.safe_load(open('.github/workflows/ci.yml'))"` → parses
- [x] PSP Build on this PR passes the rule and reaches compilation: run `34695822950` takes 123 s against 43 s for the failing main run, `make EBOOT.PBP` completes past `Makefile:634`, and the job fails later — in the `Build card render visual test` step, on three stale declarations in `tests/visual/test_card_render/test_main.c` (#1378), nothing to do with assets

## Context sync

- [x] No — the workflow is the only place that lists the job's host packages; no context document enumerates them.

## Notes

- Found by the Actions re-enablement probe (run `34695257191`), alongside #1373.
- make blames `Makefile:635` on the main dispatch and `Makefile:636` on this PR's run; both are recipe lines of the same rule (634), the latter being the `svg2psp.sh` invocation itself.
- Deliberately not changed: the churn itself. Because Linux make regenerates the 16 committed PNGs on every build, CI's textures come from the runner's rsvg version rather than from the committed bytes. Making generation explicit (`generate-assets`, or an order-only/phony split) would remove the need for a converter on the critical path, but it changes build semantics and belongs in its own change.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
