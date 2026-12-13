---
type: template
status: done
area: project
tags: [template, pr]
priority: p1
---

# PR Template

**TL;DR:** Template for creating pull requests.

## Template

```markdown
## Description

[What does this PR do?]

## Related Issues

[Closes #123, Fixes #456]

## Type of Change

- [ ] Bug fix
- [ ] New feature
- [ ] Breaking change
- [ ] Documentation update
- [ ] Refactoring

## How Has This Been Tested?

[Describe the tests you ran]

- [ ] PPSSPP smoke test
- [ ] Memory check
- [ ] Performance check

## Checklist

- [ ] My code follows the project style
- [ ] I have commented my code where necessary
- [ ] I have updated documentation accordingly
- [ ] My changes generate no new warnings
- [ ] I have added tests that prove my fix/feature works
- [ ] New and existing unit tests pass locally

## Screenshots

[If applicable]
```

## Review Checklist

| Check | Description |
|-------|-------------|
| Code style | Follows clang-format |
| Documentation | Updated if needed |
| Tests | Pass in PPSSPP |
| Performance | No regressions |
| Memory | No leaks |

## See Also

- [[docs/project/GIT_WORKFLOW|Git Workflow]]
- [[docs/project/WORKFLOWS|Workflows]]
- [[HOME|Back to Home]]
