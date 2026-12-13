---
tags: [index]
---

# QA

**Current** — how to functionally test the port: scripted input, stage markers, headless runs, save states.

```dataview
TABLE WITHOUT ID file.link AS "Document"
FROM "docs/qa"
SORT file.name ASC
```

- [[HOME|Back to Home]]

## Functional verdict evidence

Code reads and reasoning are never functional verdicts. Per #2322, a PR that claims
a feature "works"/"passes" must attach build log, boot log/marker, and a captured
frame (or golden diff) in the PR's "Execution evidence" section
(.github/PULL_REQUEST_TEMPLATE.md). `pre-merge-check.sh` cannot verify a headless
boot or frame dump, so this is enforced on review.

## Running the declarative cases

Seven input scripts live in `tests/integration/cases/*.case`. Each drives the QA-input
EBOOT under headless PPSSPP and asserts the `[QA_*]` markers it writes to
`qa_markers.log`. Run them with:

```sh
make qa-case                                                  # every case
make qa-case CASES='tests/integration/cases/warp_menu.case'   # just one
```

Prerequisites: a QA-input EBOOT (built automatically on first run via
`make PSP_LATRO_QA_INPUT=1`), a deployed runtime containing `Balatro.exe`, and
`ppsspp` on `PATH`. Override the first two with `QA_CASE_RUNTIME` / `PPSSPP_BIN`.

**These cases are not wired into `pre-merge-check` or CI, deliberately.** CI runs on
`ubuntu-latest` with no PSP SDK and no emulator, so a case cannot execute there, and
gating the host gate on a local emulator install would make every contributor's
`pre-merge-check` silently depend on their own machine. Until that changes, running
`make qa-case` is a manual step before calling an input-path or navigation change
verified — the same standing the golden-frame comparison has, and for the same reason
(`scripts/pre-merge-check.sh` prints that reminder in its own summary).

Two behaviours worth knowing, both measured rather than assumed:

- **The runner needs bash's portable empty-array expansion.** Under `set -u`,
  macOS's bash 3.2 treats an empty array as unset, which aborted every
  default-state case before the emulator ever launched. Fixed in #2115; the
  expansion is now `${arr[@]+"${arr[@]}"}`, the same idiom `scripts/check-assets.sh`
  already uses.
- **The corpus is emulator-load-flaky when cases run back to back**, though each
  passes reliably on its own. `make qa-case` therefore retries a failing case once
  (`QA_CASE_RETRY=1`). A case that fails twice is a real failure, not load.
