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

## Build & Credential Hygiene

- No private API keys or OAuth client secrets are committed to this repository.
- Official release builds should only be produced from verified CI workflows with repository-level secrets.
