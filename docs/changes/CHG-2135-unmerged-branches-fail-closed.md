# CHG-2135-unmerged-branches-fail-closed

**Issue:** #2135 · **Status:** implemented

## The defect

`scripts/check-unmerged-branches.sh` audited whether feature branches had been merged
into the mainline, and printed `✅ All branches merged — ready for release` when it
found none. Three separate swallows turned *absent evidence* into *positive evidence*:

1. **`git fetch ... || true`** — a remote that could not be reached was ignored, and the
   audit continued against whatever refs happened to be in the clone. Refs that were
   current an hour ago were read as current now.
2. **`git rev-list --count ... || echo "0"`** — a branch whose *objects* are not in the
   local store makes `rev-list` fail. `|| echo "0"` turned that failure into
   `"0 unmerged commits"`, which the next line read as **MERGED**.
3. **`[ "$unmerged" -gt 0 ] 2>/dev/null`** — a non-numeric count made the test error;
   `2>/dev/null` hid the message and the expression evaluated false. Again: merged.

Every one of those fails in the same direction, and that direction produces a green
release sign-off.

## The fix

"Could not measure" is now a third state, distinct from both merged and unmerged. Such
a branch is counted separately, named in the output, and the run exits **2** — the
verdict this file's own header already reserved for "the audit could not be
completed" (`#1470` established that contract for an unresolvable baseline; the same
verdict is the right one here).

The `✅ ready for release` line is now gated on `UNMERGED -eq 0 && UNMEASURABLE -eq 0`,
and the unmeasurable check is evaluated **first**, so the green line cannot print on an
audit the script knows it could not complete.

One distinction the fix preserves: a remote that is **not configured** is not a failed
fetch. That is how the throwaway repos in `tests/unit/check_mainline_ref.sh` are
built, and there is nothing to refresh when the refs under audit were planted locally.
Only a remote that *is* configured and then fails to fetch stops the audit.

## Verification

Two cases added to `tests/unit/check_mainline_ref.sh`, which already drives this script
in throwaway repos:

- **4b** — a remote-tracking ref is planted via `packed-refs` pointing at a commit from
  a scratch repo that has been deleted. This is the shape a partially-fetched clone is
  left in, and it is the exact state the issue describes. `git update-ref` refuses to
  create this state (it validates the object), so the ref is written directly.
- **4c** — a remote is *configured* at a non-existent path, so `git fetch` genuinely
  fails.

Against the **pristine pre-fix script** (extracted from `HEAD`, not reconstructed) both
cases fail, and the output is the issue's bug verbatim:

```
baseline: github/main = fbf1773
✅ All branches merged into main — ready for release.
```

with an unmeasurable branch present and `rc=0`. Six assertions bite in total, including
one that asserts the string `ready for release` never appears in that state — so the
test cannot be satisfied by a reworded message.

With the fix applied to the same fixture, the suite passes and the live script still
audits the real repository correctly (122 unmerged branches found and reported).
