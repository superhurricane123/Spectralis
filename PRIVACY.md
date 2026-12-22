# Privacy Policy

Spectralis is designed with a local-first, zero-telemetry architecture.

## Data We Do Not Collect

- Spectralis contains **no telemetry, analytics, crash-reporting trackers, or advertising SDKs**.
- Spectralis maintainers do **not** operate user-tracking servers and do **not** receive your accounts, credentials, play history, installed mods, or system identifiers.

## Local Data Storage

All application data is stored strictly on your device inside the isolated Spectralis data directory:
- **Windows:** `%APPDATA%\Spectralis` (or portable folder when `portable.txt` is present)
- **Linux:** `~/.local/share/Spectralis` (or `$SPECTRALIS_DATA_DIR`)

This includes your `spectralis.cfg` settings, `accounts.json` (with restricted user-only file permissions), instances, Java profiles, and local logs.

## External Network Requests

Spectralis only makes network requests when you explicitly trigger actions or enable optional features:
- **Game & Loader Metadata:** Fetches version manifests and libraries from official Mojang servers and configured metadata endpoints (`meta.prismlauncher.org` by default).
- **Mod & Modpack Platforms:** Queries Modrinth, CurseForge, FTB, Technic, or ATLauncher APIs only when you browse, install, or update content from those platforms.
- **Microsoft Authentication (Optional):** Connects to Microsoft / Xbox Live / Minecraft Services OAuth endpoints only when you choose to sign in with or refresh a Microsoft account.
- **Java Runtime Downloads (Optional):** Connects to Java runtime providers only when you use the built-in Java downloader.
- **Update Checks (Optional):** Checks the GitHub Releases API of this repository only if updates are enabled.

Each external service is governed by its own privacy policy.
