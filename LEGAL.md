# Legal Notice, Trademarks, and Compliance Policy

## 1. Non-Affiliation & Trademark Disclaimers

**NOT AN OFFICIAL MINECRAFT PRODUCT. NOT APPROVED BY OR ASSOCIATED WITH MOJANG OR MICROSOFT.**

Spectralis is an independent, community-developed open-source launcher for Minecraft.

- **Minecraft** is a trademark of Mojang Synergies AB. Spectralis is not affiliated with, endorsed by, sponsored by, or associated with Mojang Synergies AB or Microsoft Corporation.
- **Prism Launcher**, **PolyMC**, and **MultiMC** are separate projects maintained by their respective contributors. Spectralis is an independent open-source fork of Prism Launcher and is **not** affiliated with, endorsed by, or supported by the Prism Launcher, PolyMC, or MultiMC teams. Please do **not** report Spectralis issues to upstream Prism Launcher channels.
- **Modrinth**, **CurseForge**, **Feed The Beast (FTB)**, **Technic**, **ATLauncher**, **Fabric**, **Forge**, **NeoForge**, **Quilt**, and **LiteLoader** are trademarks or projects of their respective owners. Spectralis interacts solely with their publicly accessible APIs/formats in accordance with user-initiated requests.

All trademarks, service marks, and logos mentioned in this project belong to their respective owners and are referenced solely for compatibility and descriptive identification.

## 2. Open-Source License (GPL-3.0-only)

Spectralis is licensed under the **GNU General Public License v3.0 (GPL-3.0-only)** — see [LICENSE](LICENSE) and [COPYING.md](COPYING.md).

In full compliance with the GPL-3.0 and Apache-2.0 licenses of upstream components:
- Original copyright notices and license headers from **Prism Launcher Contributors**, **PolyMC Contributors**, and **MultiMC Contributors** are preserved throughout the source tree.
- Upstream lineage and attribution are documented in [NOTICE](NOTICE), [README.md](README.md), and the in-app **About** dialog.
- Complete corresponding source code for every release is publicly available in this repository.

## 3. No Proprietary Game Assets or Piracy Distribution

Spectralis does **not** distribute, host, bundle, or provide:
- Proprietary Minecraft client or server binaries, textures, sounds, or assets.
- Cracked game copies, stolen accounts, bypassed authentication servers, or circumvention of Mojang/Microsoft online server authentication (`online-mode=true`).

Users are solely responsible for complying with the [Minecraft EULA](https://www.minecraft.net/en-us/eula), applicable local laws, and the terms of service of any server or third-party platform they access.

## 4. Third-Party API Keys & Platform Terms of Service

Spectralis does **not** hardcode, redistribute, or reuse Prism Launcher's private API keys or OAuth client identifiers:
- `Launcher_MSA_CLIENT_ID` (Microsoft Identity Platform / Xbox Live OAuth)
- `Launcher_CURSEFORGE_API_KEY` (CurseForge 3rd-Party API)
- `Launcher_IMGUR_CLIENT_ID` (Imgur API)

Anyone building or distributing binaries of Spectralis who wishes to enable Microsoft login or CurseForge integration must register and supply their own credentials via CMake variables or build environment secrets in compliance with the respective platform Terms of Service:
- [Microsoft Identity Platform Terms of Use](https://learn.microsoft.com/en-us/legal/microsoft-identity-platform/terms-of-use)
- [CurseForge 3rd Party API Terms and Conditions](https://support.curseforge.com/en/support/solutions/articles/9000207405-curse-forge-3rd-party-api-terms-and-conditions)

## 5. Brand & Data Isolation

To avoid any confusion or conflict with an existing Prism Launcher installation:
- Spectralis uses its own distinct application name, reverse-DNS AppID (`org.spectralis.Spectralis`), executable names (`spectralis` / `spectralis.exe`), visual identity, and icons.
- Spectralis stores configuration, accounts, logs, and instances in separate platform data directories (`%APPDATA%\Spectralis` on Windows, `~/.local/share/Spectralis` on Linux) and does not overwrite or modify Prism Launcher data or URI handlers.

## 6. Warranty Disclaimer

As stated in Sections 15 and 16 of the GNU General Public License v3.0, Spectralis is provided **"AS IS"**, without warranty of any kind, express or implied, including but not limited to merchantability, fitness for a particular purpose, and non-infringement.
