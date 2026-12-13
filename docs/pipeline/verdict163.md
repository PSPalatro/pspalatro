---
type: doc
status: done
area: project
tags: [verdict163]
---

Verdict: PASS

**PR:** [#1139](https://github.com/scotthawes/PSP-latro/pull/1139) — `fix(PSP-163, PSP-158): seal stake gating + duplicate stake chip` (MERGED)

**Gates verified on main:**
- make dev ✅
- make test ✅ (all suites)
- make pre-merge-check ✅
- git clang-format --diff ✅ (no style issues)

**Assessment:**
- Fix correctly gates seal generation to Green Stake+ in Standard booster packs, matching Balatro behavior.
- Seal transfer from shop booster to new card added, preventing stale memory values.
- Duplicate stake chip removed (PSP-158).
- All acceptance criteria met: seals only appear when stake allows them.

**Recommendation:** Issue can be closed by the "Close reviewed issues" autopilot.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
