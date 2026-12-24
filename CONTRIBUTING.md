# Contributing to PSPalatro

## Working with agents

- Role descriptions and project rules: `AGENTS.md` (repo root)
- Project context, workflows and references: `docs/project/`
- Claim an issue before starting: `bash scripts/issue-lease.sh claim <issue> <session-id>`
- One worktree per issue; coordination is the GitHub `in-progress` label

## Getting started

```sh
# Build the PSP binary
make

# After an edit: build + the suites this diff links (seconds, no emulator)
make edit-gate

# On handoff: cold-boot markers + CI state while the pixel baseline is frozen (#2585)
make landing-gate LANDING_GATE_ARGS=--no-pixels
# Once the golden baseline is refreshed: diff-scoped pixels + cold-boot markers
make landing-gate

# To cut a PBP: clean build + unit tests + cppcheck + golden baseline
make release-gate

# Stale-.d rule: touch a header -> make clean

# Run host unit tests
make -C tests/unit && make -C tests/unit run

# Unpack .love archive for Lua editing
bash scripts/unpack_all_love.sh

# Repack .love after editing Lua
bash scripts/repack_love.sh

# Build and run in PPSSPP emulator
BUILD=1 PPSSPP_EXEC="/Applications/PPSSPPSDL.app" bash tests/integration/build_and_run_ppsspp.sh

# See current build version and deploy directory
make build-info
```

There is also a development container (`.devcontainer/`): `docker build -t pspalatro-dev
-f .devcontainer/Dockerfile .` gives you the PSPSDK toolchain without a host install, and
VS Code's "Reopen in Container" uses it directly.

## Build naming convention (PSP-74)

Builds are deployed to PPSSPP with a consistent naming scheme:

| Build type | Directory name | Example |
|------------|----------------|---------|
| Main checkout | `PSPalatro` | `PSPalatro` |
| Worktree | `PSPalatro-<worktree>` | `PSPalatro-issue-1072` |
| With qualifier | `PSPalatro-<worktree>-<q>` | `PSPalatro-pr1083-bench` |
| Custom | Override with `PSP_GAME_DIR` | `PSP_GAME_DIR=/tmp/test make deploy` |

Run `make build-info` to see the current version, commit hash, and deploy directory.

To clean old build directories with inconsistent naming:
```sh
make clean-old-builds
```

## Worktree base

Base every worktree and branch on **`github/main`** — the only integration line. One wrong
base is easy to pick and expensive to notice:

- **`origin` is not a different line.** In this checkout `origin` and `github` both point at
  `github.com/scotthawes/PSP-latro.git`, so `origin/main` and `github/main` name the same
  line — each only as fresh as its last fetch, so fetch the remote you mean. (A local bare
  mirror once made `origin` a separate, stale line; it was deleted.)
- **`develop` and `developer` no longer exist on the remote.** They were retired when
  `main` became the only line, so any script or habit that merges `develop` is stale.

`scripts/bootstrap-worktree.sh` reports drift against `github/main`, and warns when a
`main` ref is a separate line or behind it.

## PR workflow

1. Create a feature branch from `github/main` — the integration line. `origin` and `github`
   point at the same URL here, so a worktree cut from `origin/main` is the same line, but
   `github/main` is the name the scripts expect (see Worktree base above).
2. Make your changes (C code in `src/`, Lua in `Balatro V0.11/game_unpacked/`)
3. Run `make edit-gate` after each edit (seconds: incremental build plus the
   suites your diff links), and `make landing-gate LANDING_GATE_ARGS=--no-pixels`
   once before you hand the work over (cold-boot markers + CI state while the
   pixel golden baseline is frozen, #2585). Once the baseline is refreshed, use
   plain `make landing-gate` (diff-scoped pixels plus a cold boot). `make
   release-gate` is for cutting a PBP, not for a change — see ADR-0005.
4. Submit a PR with the checklist filled out

## PR checklist

- [ ] `make landing-gate LANDING_GATE_ARGS=--no-pixels` passes locally while the
      pixel baseline is frozen (#2585), or `make landing-gate` once refreshed
      (diff-scoped pixels + boot markers)
- [ ] If the branch adds a source that no suite links, `make edit-gate` exited 3
      and the change record says why there is no suite
- [ ] C and Lua linters show no new errors
- [ ] If assets changed, `scripts/repack_love.sh` was run
- [ ] Third-party binary changes documented with provenance and license
- [ ] Changelog entry added (if behaviour changed — e.g. `make golden-status`
      and `landing-gate --no-pixels` are recorded under `CHANGELOG.md` Unreleased)
- [ ] Version bumped if public API changed
- [ ] Reviewer sign-off after emulator smoke test

## Coding conventions

### C code

- **Unity build**: all `.c` files are `#include`d from `src/main.c`. Never add new `.o` files to the Makefile.
- **Single header, as amended (#2499)**: `src/global.h` is the **one** include a `.c` file
  needs, and everything a `.c` uses must be reachable from it. It is a convenience
  include of *focused* API headers — `types.h`, `events_api.h`, `draw_api.h`, `ui.h`, …
  — and it holds no struct, enum or prototype of its own. A new struct, enum, constant
  or prototype therefore goes in the focused header that owns the subsystem, and that
  header is `#include`d from `global.h` in the same commit. The rule this replaces
  ("`src/global.h` contains all structs, enums, constants, and function prototypes")
  was already untrue — `types.h`, `events_api.h` and 20 others exist, and `global.h`
  says so in its own banner — so a subsystem that followed it literally either bloated
  the master header or silently diverged from it. `src/events_score_stages.h` was the
  case that surfaced this. A file-local `enum` inside a `.c` is still correct for a
  coroutine's private stage ids; the header exists when an *observer* has to name the
  same ids (see `events_score_current_stage()`).
- **Style**: C99 with `-Wall -Wno-unused-label -G0 -Ofast` flags.
- **PSP constraints**: 24 MB RAM, no dynamic loading, fixed-point or VFPU float math.
- **Joker states**: use `game_util_set_joker_param(index, value)` / `game_util_get_joker_param(index)`.
- **Scoring triggers**: go in `src/automated_events.c` inside the `SCORE_PRE_SCORE_JOKER` stage.
- **Hint text format**: `#2+1#-` = green mult, `#3+50#-` = blue chips, `#c#1x4#-` = X mult, `#5text#-` = colored keyword.

### Lua code

- LuaJIT std (see `.luacheckrc`)
- 120 col width, 4-space indent, single quotes, Unix line endings (see `.stylua.toml`)
- Format with `stylua` before committing
- Lint with `luacheck` and resolve warnings
- Always repack `.love` after editing

## Release process

1. Run full build and test suite
2. Update `version.jkr`
3. Tag with semantic version (`vMAJOR.MINOR.PATCH`)
4. Attach built `EBOOT.PBP` to the release
5. Update changelog

## Copyrighted assets

**Do not commit Balatro (or any copyrighted game) assets to this repository.**

The original PSPalatro repository was subject to a DMCA takedown on
October 5, 2025 due to inclusion of copyrighted Balatro assets. To
prevent this from recurring, this repository follows a strict
user-provided-assets policy.

### What is forbidden

- The `Balatro V0.11/` directory (containing `game.love` and extracted Lua)
- Any `.love` archive from Balatro or other copyrighted LÖVE games
- Any extracted Lua source from Balatro's `.love` archive
- Any copyrighted sprite, texture, or audio files from Balatro
- PPSSPP save states (`.ppst`): the snapshot is 40 MB of guest RAM with the game's
  textures and audio resident, so it is derived content even though it is not an image
  file (#2633)

### What to do instead

1. The game expects assets at `Balatro V0.11/game.love`
2. This path is referenced by build scripts and unpack tools
3. If using a different path, update `scripts/unpack_all_love.sh` and `scripts/repack_love.sh`
4. The `assets/` directory contains PSP-native assets we authored — UI panels and fonts.
   Balatro-derived textures are **not** committed: `make assets-from-game` writes them
   locally and they stay untracked. `make check-no-game-assets` refuses the class, so a
   `git add -A` after a build cannot put them back

### Legal posture

The policy in this section is the repository's standing one — there is no separate document.
All contributors must follow it.

## Architecture reference

- `docs/ARCHITECTURE.md` — main loop, module map, state machine, key data structures
- `docs/README.md` — the documentation map: what is current, what is reference, what is history
- `docs/project/REFERENCES.md` — reference documents and the core type definitions
- `docs/project/CONTEXT.md` — identity, platform constraints, conventions
