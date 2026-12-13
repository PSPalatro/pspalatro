---
type: template
status: done
area: project
tags: [template, feature]
priority: p1
---

# Feature Spec Template

**TL;DR:** Template for creating feature specifications.

## Template

```markdown
---
type: spec
status: draft
area: gameplay
tags: [feature, [feature-name]]
priority: p1
---

# Feature: [Feature Name]

**TL;DR:** One-line summary.

## Overview

[What is this feature?]

## Requirements

### Functional

- [ ] Requirement 1
- [ ] Requirement 2
- [ ] Requirement 3

### Non-Functional

- [ ] Performance: [target]
- [ ] Memory: [limit]
- [ ] Compatibility: [PSP model]

## Design

### Layout

[ASCII art or description]

### Components

| Component | Position | Behavior |
|-----------|----------|----------|
| [Name] | [x, y] | [Action] |

### Input

| Button | Action |
|--------|--------|
| Cross | Confirm |
| Circle | Cancel |
| Up/Down | Navigate |

### State Machine

```
IDLE → [State1] → [State2] → DONE
```

## Implementation Notes

- [Note 1]
- [Note 2]

## Testing

### Test Cases

1. [Test case 1]
2. [Test case 2]
3. [Test case 3]

### Acceptance Criteria

- [ ] Criterion 1
- [ ] Criterion 2
- [ ] Criterion 3

## References

- [[docs/design/specs/[related-spec]|Related Spec]]
- [[docs/design/component-library|Component Library]]
- [[docs/design/visual-style-guide|Visual Style Guide]]

## See Also

- [[docs/design/specs/_template|Spec Template]]
- [[docs/design/component-library|Component Library]]
- [[HOME|Back to Home]]
```

## See Also

- [[docs/design/specs/_template|Spec Template]]
- [[docs/design/component-library|Component Library]]
- [[HOME|Back to Home]]
