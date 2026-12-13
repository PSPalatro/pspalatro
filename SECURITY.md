# Security Policy

## Reporting a Vulnerability

If you discover a security vulnerability in PSP-latro, please report it privately.

**Do not** report security vulnerabilities through public GitHub issues, discussions, or pull requests.

Instead, please open a GitHub Issue with the label `security` or contact the maintainer directly via the GitHub profile.

You should receive a response within 48 hours. If you don't, please follow up.

## Scope

This security policy covers:
- The PSP-latro binary (`EBOOT.PBP`) and its source code in `src/`
- Build scripts and tooling in `scripts/` and `tests/`
- GitHub Actions workflows, if any are added — no workflow file is committed today, since CI is refused account-wide (`docs/STATUS.md`)

It does **not** cover:
- The Balatro `.love` game assets (these are copyrighted and user-provided)
- Third-party toolchains (PSPSDK, libzip, etc.) — report those to their respective projects

## Supported Versions

| Version | Supported |
|---------|-----------|
| latest  | ✅ Yes |
| older   | ❌ No (use latest) |
