---
type: doc
status: done
area: project
tags: [template]
---

# Screen Audit: [Screen Name]

**Auditor:** [name]
**Date:** [date]
**PSP file:** `docs/audit/psp/[name].png`
**Original file:** `docs/audit/original/[name].png`

---

## Side-by-side

| PSP-latro | Original Balatro |
|-----------|-----------------|
| ![PSP](psp/[name].png) | ![Original](original/[name].png) |

---

## Layout differences

| Element | PSP position | Original position | Difference |
|---------|-------------|-------------------|------------|
| [title] | (x,y,w,h) | (x,y,w,h) | [offset/size] |
| [button] | (x,y,w,h) | (x,y,w,h) | [offset/size] |

---

## Styling differences

| Element | PSP style | Original style | Difference |
|---------|-----------|---------------|------------|
| [panel] | color, border, shadow | color, border, shadow | [description] |
| [text] | font, size, color | font, size, color | [description] |

---

## Missing elements

| Element | In original? | In PSP? | Notes |
|---------|-------------|---------|-------|
| [element] | Yes/No | Yes/No | [description] |

---

## Animation differences

| Animation | PSP behavior | Original behavior | Difference |
|-----------|-------------|-------------------|------------|
| [transition] | [instant/fade/etc] | [instant/fade/etc] | [description] |

---

## Priority

- **P0** — blocks "looks like Balatro" impression
- **P1** — noticeable but not blocking
- **P2** — polish, nice-to-have

---

## Notes

[Additional observations, gotchas, or cross-references]
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
