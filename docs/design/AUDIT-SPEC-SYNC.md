---
type: doc
status: done
area: project
tags: [audit, spec, sync, workflow]
---

# Audit → Spec Sync Workflow

**Reference** — how audit findings connect to design specs.

**Purpose:** How audit findings connect to design specs and what to do when they diverge.

## Audit types

| Audit | Location | Updates |
|-------|----------|---------|
| Parity depth | `docs/audit/PARITY-DEPTH-AUDIT-*.md` | Gameplay specs |
| Codebase health | `docs/audit/CODEBASE-HEALTH-*.md` | Architecture docs |
| Widget audit | `docs/audit/WIDGETS-1635.md` | Component library |
| Golden audit | `docs/audit/GOLDEN-AUDIT-*.md` | Golden test specs |
| UI asset pipeline | `docs/audit/UI-ASSET-PIPELINE-*.md` | Generator palette |

## Sync rules

### When an audit finds a gap

1. **Create GitHub issue** with `audit` label
2. **Update the spec** to document the current state
3. **Add to GUIDB-LINKS.md** if a reference screenshot exists
4. **Update PALETTE-TRACEABILITY.md** if colours changed

### When a spec changes

1. **Update the spec** in `docs/design/specs/`
2. **Update component-library.md** if it affects reusable elements
3. **Update generate_ui_assets.py** if palette changed
4. **Regenerate assets** with `python3 tools/generate_ui_assets.py`
5. **Update goldens** with `make golden-update`
6. **Update PALETTE-TRACEABILITY.md** if colours changed

### When GUIDB adds new references

1. **Add to manifest.json** with tags and palette
2. **Add to GUIDB-LINKS.md** with spec mapping
3. **Update PALETTE-TRACEABILITY.md** if new colours found

## Checklist for spec changes

- [ ] Spec updated in `docs/design/specs/`
- [ ] Component library updated (if reusable element)
- [ ] Generator palette updated (if colours changed)
- [ ] Assets regenerated
- [ ] Goldens updated
- [ ] GUIDB-LINKS.md updated (if new reference)
- [ ] PALETTE-TRACEABILITY.md updated (if new colour)
- [ ] GitHub issue closed with evidence

## Example: fixing shop colours

```bash
# 1. Update spec
vim docs/design/specs/shop.md  # §4 colours

# 2. Update generator
vim tools/generate_ui_assets.py  # palette constants

# 3. Regenerate assets
python3 tools/generate_ui_assets.py

# 4. Update goldens
make golden-test GOLDEN_SCREENS=shop:3 GOLDEN_RUNTIME=~/.config/ppsspp/PSP/GAME/PSPalatro

# 5. Update traceability
vim docs/design/PALETTE-TRACEABILITY.md

# 6. Commit
git add -A && git commit -m "fix(shop): update colours to match spec"

# 7. Close issue
gh issue close <number> --comment "Fixed in commit <sha>"
```
