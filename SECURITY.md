# Security Policy

## Reporting a Vulnerability

If you discover a security vulnerability in Spectralis, please **do not** disclose it publicly in a regular issue before maintainers have had a chance to investigate and patch it.

Instead, please use GitHub's **Private Vulnerability Reporting** (Security Advisories) in this repository:
`https://github.com/superhurricane123/Spectralis/security/advisories/new`

When reporting, please include:
- A clear description of the issue and affected component.
- Steps to reproduce or a minimal proof of concept.
- Your operating system and Spectralis version/commit hash.

## Upstream Vulnerabilities

Because Spectralis is forked from Prism Launcher, vulnerabilities affecting upstream components should also be responsibly coordinated so fixes benefit the broader open-source ecosystem.

## Security Architecture & Guarantees

- **Zero Hardcoded Secrets:** No private CurseForge API keys, OAuth client secrets, or tokens are committed to the repository. Microsoft login uses a public OAuth client flow.
- **Process & Input Safety:** External processes (Java/Minecraft) are launched via `QProcess` argument arrays (`QStringList`), never shell string concatenation. Offline usernames are strictly validated against `^[A-Za-z0-9_]{3,16}$`.
- **Network & File Integrity:** TLS/SSL certificate validation is never disabled. Downloads use HTTPS with upstream SHA1/SHA256/SHA512 checksum verification and Zip Slip path-traversal protection intact.
- **External Link Protection:** External links opened from mod/pack descriptions, changelogs, and dialogs are strictly restricted to `http` and `https` schemes (blocking `file://`, `javascript:`, `cmd:`, `ms-msdt:`, and similar handlers).
- **Log Redaction:** Session tokens, refresh tokens, device codes, and local user home paths are redacted before sharing or uploading logs.
- **Rate Limiting & Race Protection:** Search inputs are debounced and launch/install actions guard against duplicate concurrent triggers.
