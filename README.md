# Spectralis

> **Legal Notice:** **NOT AN OFFICIAL MINECRAFT PRODUCT. NOT APPROVED BY OR ASSOCIATED WITH MOJANG OR MICROSOFT.**  
> Spectralis is an independent open-source fork of [Prism Launcher](https://github.com/PrismLauncher/PrismLauncher), licensed under **GPL-3.0-only**. It is not affiliated with or endorsed by Mojang, Microsoft, Prism Launcher, PolyMC, MultiMC, Modrinth, or CurseForge. See [LEGAL.md](LEGAL.md) and [NOTICE](NOTICE) for full compliance details.

**Spectralis** is a modern, open-source Minecraft launcher for **Windows** and **Linux**, forked from **Prism Launcher 12.0.0** and built with C++23 and native Qt 6 Widgets.

## Key Features & Differences from Upstream Prism Launcher

- **Full Brand & Data Isolation:** Separate application identity (`Spectralis`, `org.spectralis.Spectralis`), executables (`spectralis` / `spectralis.exe`), and data directories (`%APPDATA%\Spectralis` on Windows, `~/.local/share/Spectralis` on Linux) so it never conflicts with an existing Prism Launcher installation.
- **Unrestricted Offline Profiles (with Full Microsoft Auth):** Create, select, edit, and launch offline Minecraft profiles at any time — even with an empty account list — while preserving full official Microsoft (MSA/OAuth) authentication for licensed accounts.
- **Modern Modrinth-Inspired Native UI:**
  - Built-in **Spectralis Dark** (`#16181C` graphite surfaces, `#1BD96A` accent) and **Spectralis Light** themes powered strictly by Qt 6 Widgets and QSS (no QML, Electron, or WebView).
  - Three matching monochrome Lucide-style SVG icon themes (`Spectralis Dark`, `Spectralis Light`, `Spectralis Accent`) that automatically stay readable across dark and light modes.
  - Compact left navigation rail, live debounced library search & sorting, redesigned instance cards with quick Play/Stop buttons, and a contextual bottom action bar.
- **Built-in Languages + Experimental Auto-Translation:** Defaults to English with standard Qt translations plus a collapsible **Experimental** panel supporting 130+ Google Translate world languages with local JSON caching.
- **100% Core Launcher Compatibility:** Preserves Modrinth, CurseForge, FTB, Technic, ATLauncher, Fabric, Forge, NeoForge, Quilt, LiteLoader, Java manager, log viewer, export/import, and metadata servers.
- **Security Hardening:** Strict `http`/`https` scheme validation on all external links, strict offline username validation (`^[A-Za-z0-9_]{3,16}$`), preserved Zip Slip and SHA1/SHA256/SHA512 verification, preserved log token redaction, debounced search inputs, duplicate-launch prevention, and zero hardcoded API secrets.

## Building from Source

### Prerequisites

- **C++23 compiler** (Clang, GCC, or MSVC)
- **Qt 6.8+** (`Core`, `Widgets`, `Network`, `NetworkAuth`, `Xml`, `Concurrent`, `OpenGL`, `Svg`, `ImageFormats`, `Test`)
- **CMake 3.25+**, **Ninja**, **Extra CMake Modules (ECM)**
- **Java 17 JDK** (for the Java launcher components under `libraries/launcher` and `libraries/javacheck`)
- **Libraries:** `cmark`, `libarchive`, `libqrencode`, `tomlplusplus >= 3.2.0`, `zlib`

### Windows (MSYS2 CLANG64)

```bash
pacman -S --needed \
  git mingw-w64-clang-x86_64-toolchain mingw-w64-clang-x86_64-cmake \
  mingw-w64-clang-x86_64-ninja mingw-w64-clang-x86_64-pkgconf \
  mingw-w64-clang-x86_64-extra-cmake-modules mingw-w64-clang-x86_64-qt6-base \
  mingw-w64-clang-x86_64-qt6-imageformats mingw-w64-clang-x86_64-qt6-networkauth \
  mingw-w64-clang-x86_64-qt6-svg mingw-w64-clang-x86_64-cmark \
  mingw-w64-clang-x86_64-libarchive mingw-w64-clang-x86_64-qrencode \
  mingw-w64-clang-x86_64-tomlplusplus mingw-w64-clang-x86_64-zlib

cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

### Linux (Ubuntu / Debian)

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

## API Keys Configuration (Microsoft Auth & CurseForge)

Spectralis does **not** hardcode private third-party API keys in source code. To enable bundled Microsoft login and CurseForge browsing in your own builds or GitHub Actions workflows, pass your keys via CMake cache variables or repository secrets (Microsoft login uses a public OAuth client flow without any Client Secret):

| Feature | CMake Variable | Environment / GitHub Secret |
| --- | --- | --- |
| Microsoft Login (MSA) | `-DLauncher_MSA_CLIENT_ID=<id>` | `LAUNCHER_MSA_CLIENT_ID` |
| CurseForge API | `-DLauncher_CURSEFORGE_API_KEY=<key>` | `LAUNCHER_CURSEFORGE_API_KEY` |

Example:

```bash
cmake -S . -B build -G Ninja \
  -DLauncher_MSA_CLIENT_ID="$LAUNCHER_MSA_CLIENT_ID" \
  -DLauncher_CURSEFORGE_API_KEY="$LAUNCHER_CURSEFORGE_API_KEY"
```

Users can also supply custom API keys directly inside **Settings → APIs** at runtime.

## Legal, Privacy, and Security

- **License:** [GPL-3.0-only](LICENSE) (see also [COPYING.md](COPYING.md) and [NOTICE](NOTICE))
- **Legal & Trademarks:** [LEGAL.md](LEGAL.md)
- **Privacy Policy:** [PRIVACY.md](PRIVACY.md)
- **Security Policy:** [SECURITY.md](SECURITY.md)

## Credits & Acknowledgements

Spectralis is built on the work of the **Prism Launcher**, **PolyMC**, and **MultiMC** communities. Thank you to all upstream contributors for building and maintaining this open-source foundation.
