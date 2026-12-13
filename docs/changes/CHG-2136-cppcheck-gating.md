# CHG-2136-cppcheck-gating

**`pre-merge-check` step 1b printed `✅ PASS: cppcheck` unconditionally. The
`fail` branch was unreachable.**

**Issue:** #2136
**Branch:** `fix/2136-cppcheck-can-fail`

## The defect

`scripts/pre-merge-check.sh` ran:

```bash
cppcheck --enable=all --inconclusive --suppress=missingIncludeSystem -q src/ 2>/dev/null
```

cppcheck exits **0 regardless of findings** unless `--error-exitcode` is given.
Reproduced on a file with a definite null dereference:

```
$ printf 'int main(void){int*p=0;return *p;}\n' > ce.c
$ cppcheck --enable=all --inconclusive --suppress=missingIncludeSystem -q ce.c 2>/dev/null
ce.c:1:38: error: Null pointer dereference: p [nullPointer]
$ echo $?
0                       # ← the gate read this as PASS
```

`--error-exitcode` appeared nowhere in the repository. So the row reported a
verdict it never computed, in a column of real results, with no marker — unlike
genuinely-skippable rows, which print `⏭ skipping …` with a reason.

## The decision, and why a baseline

The issue listed three options and said plainly that the choice is not free:
this checker set reports **69 findings** on a clean tree, so a bare
`--error-exitcode=1` turns the row permanently red — and a permanently red gate
is a gate nobody reads, which is the state the issue is about.

**Chosen: a baseline that may only shrink.**

- `--enable=warning,performance,portability` (not `all --inconclusive`, which is
  both slower and noisier without adding signal here).
- Two classes suppressed **by id**, having been read and judged conventions
  rather than defects:
  - `varFuncNullUB` (50) — `debug_log_event()` takes a key/value argument list
    terminated by a NULL. That is the API; see `src/audio.c:129`.
  - `unusedLabelSwitch` (10) — the Makefile passes `-Wno-unused-label`
    deliberately.
- The remaining **9 findings are baselined individually** in
  `scripts/cppcheck-baseline.txt` as `id:file:line`, and fed to cppcheck as
  `--suppress=` arguments. They are not silently dropped: three
  `negativeIndex` in `src/graphics.c`, a `zerodivcond` in `src/debug_log.c:222`,
  two `oppositeInnerCondition`, an `arrayIndexOutOfBoundsCond`, a
  `nullPointerRedundantCheck` and an `unknownMacro`. Several look like genuine
  latent defects and are worth filing on their own merits.

The baseline is a mechanism, not a comment: an unbaselined finding fails the
gate, so **the file can only shrink** — fix a finding, delete its line, and the
row moves toward "no findings".

The green row now reads `cppcheck (clean; 9 finding(s) baselined in
cppcheck-baseline.txt)` rather than implying a tree it did not observe.

## Two traps worth recording

**`--suppress=id:reason` silently does nothing.** cppcheck parses everything
after the id as `file[:line]`, so a prose reason is read as a *filename* and
matches nothing. Verified: 2 findings survive `--suppress=unusedLabelSwitch:some
reason`; 1 survives the `id:file:line` form. The first version of this change had
prose reasons inline and the gate stayed red with every "suppressed" finding
still reported. The class-wide suppressions now carry no prose, and the reasons
live in the comment and the baseline header where they cannot be read as syntax.
A suppression that does nothing is worse than none, because it looks like it works.

**`-q` discards the findings text**, leaving only the exit code — which is how
this row could report PASS on findings it never displayed. The invocation drops
`-q` and logs to a file, printing the tail on failure.

## New guard: `scripts/check_cppcheck_gating.sh`

Asserts both directions, because either alone is insufficient:

1. the real flags make cppcheck exit **non-zero on a planted null dereference**,
   and name it — so the row is *capable* of failing;
2. the real flags exit **zero on the real tree with the baseline** — so the gate
   is green today rather than permanently red;
3. `--error-exitcode=1` is present in the script;
4. no cppcheck **invocation** discards findings (matched on the command line,
   not the file — the comment block legitimately quotes `2>/dev/null` while
   explaining its removal, and a whole-file grep flags its own explanation).

Wired into `pre-merge-check` immediately after the cppcheck row.

**Proven both directions:** 4/4 pass here; with `pre-merge-check.sh` reverted to
`github/main`, 2 failures — *"has no --error-exitcode"* and *"still discards
findings with 2>/dev/null"*.

## Not done

Adding cppcheck to CI (the issue's point 4) is **not** in this change: the
workflows have no compile or test job at all (#2087), and adding the first one is
a larger decision than this issue's. The gate is now capable of failing; whether
CI runs it is separate.

**Refs:** #2136, #2087, #1298