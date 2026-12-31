<p align="center"><img src="docs/banner.png" alt="Dragon Fury — Dragon Ball Z: Budokai HD Collection for Android" width="820"></p>

<p align="center">
  <a href="https://github.com/dfdx047/Dragon-Fury/releases/latest"><img src="https://img.shields.io/github/v/release/dfdx047/Dragon-Fury?label=Release&color=FF6D00" alt="Release"></a>
  <a href="https://github.com/dfdx047/Dragon-Fury/releases"><img src="https://img.shields.io/github/downloads/dfdx047/Dragon-Fury/total?label=Downloads&color=2962FF" alt="Downloads"></a>
  <img src="https://img.shields.io/badge/Android-10%E2%80%9317%20(API%2029%E2%80%9337)-3DDC84?logo=android&logoColor=white" alt="Android 10-17">
  <img src="https://img.shields.io/badge/ABI-Universal%20ARMv8.2%20%2B%20ARMv8.0-7C4DFF" alt="Universal ARMv8.2 + ARMv8.0">
  <img src="https://img.shields.io/badge/Renderer-Renut%20Vulkan%20%2B%20ZeroFG%20v1.3.0-E65100" alt="Renut + ZeroFG">
</p>

# Dragon Fury

[Português (Brasil)](README.md) · **English** · [Español](README.es.md)

Native Android port of **Dragon Ball Z: Budokai 3 HD** and **Dragon Ball Z: Budokai HD** (*Budokai HD Collection* for Xbox 360), built on top of the static recompilation [DBZ Budokai 3 HD Collection](https://github.com/novapowers0/DBZ-Budokai-3-HD-Collection) (v1.5.7.2 offline, ReXGlue SDK). Game code executes **natively on ARM64** (not an emulator), powered by the **Renut** native Vulkan renderer, **ZeroFG v1.3.0** frame generation, **Qualcomm SGSR 1.0** spatial upscaling, **PS2 Gateway** (*Budokai 1*, *Budokai 2*, and *Infinite World*), full **Brazilian Portuguese (PT-BR)** translation, and a complete **Xbox 360 Achievements** system.

> **No game files are included.** You must supply your own legal copy of *Dragon Ball Z: Budokai HD Collection* (**USA / NTSC-U**) and, optionally, your own PS2 ISOs for Gateway modes.
>
> **Version 0.9.0.** Hardware-validated on **AYN Odin 3** (Android 15), **POCO X6 Pro** (Android 16), and **Xiaomi Mi A3** (ARMv8.0 / Android 17). Full history in [CHANGELOG.md](CHANGELOG.md).

<p align="center">
  <img src="docs/img/odin3_1080p_sgsrhq.jpg" alt="Budokai 3 HD at 1080p SGSR HQ on AYN Odin 3" width="820"><br>
  <sub>AYN Odin 3 (Snapdragon 8 Elite / Adreno 830): Budokai 3 HD at 1080p + SGSR HQ locked at 60 FPS (3.16 ms GPU/frame).</sub>
</p>

## What's New in 0.9.0

- **Upstream v1.5.7.2 offline core**: full **Dragon HUB** (*Tag Team*, *Quick Battle*, *Tower*, *Survival*, *Kumite*, *Hero Mode*, *Dragon Tactics*, *Dragon Rogue*, *Dragon Budokai Survivors*, and **PS2 Gateway**).
- **Complete PS2 Gateway on Android** (fixed Android `R8G8B8A8_UNORM` swapchain format, hardware additive blending, `WRAP` samplers, and `VtxOffset` >65,535 vertices): play **Legend of Hercule** (*Budokai 1 PS2*), **Dragon World 3D & Babidi's Ship** (*Budokai 2 PS2*), and **Dragon Mission** (*Infinite World PS2*) at **60 FPS** using your own standard ISO-9660 (2048 B/sector) PS2 ISOs.
- **ZeroFG v1.3.0** (Vulkan frame generation with *HUD S.H.I.E.L.D.* / *Motion R.A.N.G.E.* / *Clean S.C.O.U.T.*): **Fast (`ReallyZero`)** and **Quality (`Zero`)** modes doubling **60 → 120 FPS** on 120 Hz screens (AYN Odin 3 at 1080p: **locked 120.0 FPS**; POCO X6 Pro Mali-G615 at 720p: **90–107 FPS**).
- **Qualcomm SGSR 1.0 (Fast & HQ)** single-pass spatial upscaler with live sharpness control, plus **900p**, **1080p**, **FP16 fragment shaders**, and **5 quick GPU presets** (Minimum, Light, Balanced, High, Ultra).
- **Full Brazilian Portuguese (PT-BR) translation** with crisp accented Android Roboto fonts and a dedicated toggle under **Settings → Portuguese (PT-BR) Translation**.
- **Full Xbox 360 Achievements system**: automatic XDBF metadata and real trophy icon extraction (`yae3_xenon.xex` / `yae1_xenon.xex`), Launcher & In-Game tabs with Gamerscore (`0 / 1000 G`), filters, non-touch-blocking toast notifications, and Bronze/Silver/Gold/Platinum audio cues.
- **Revamped Drivers tab for all GPUs**: **Turnip** (Adreno), **PanVK** (Mali), and **RADV** (Xclipse) across 8 active community repositories, Android asset filtering, HTTP 301/302 redirect fix, and auto-activation on download/import.
- **Background Auto-Updater (12h WorkManager)** with native Android notifications, APK file size, and localized changelog in the update dialog.
- **Signed Universal APK (ARMv8.2 + ARMv8.0)** supporting **Android 10 through Android 17 (API 29–37)**, including Android 14–17 W^X (`setReadOnly`) compliance and zero leaked LSE instructions in the ARMv8.0 payload.

## Real-Hardware Showcase

<table>
  <tr>
    <td><img src="docs/img/poco_x6_pro_fight_sgsr.jpg" alt="POCO X6 Pro 720p SGSR fight"></td>
    <td><img src="docs/img/poco_x6_pro_900p_ultrawide.jpg" alt="POCO X6 Pro 900p Ultrawide"></td>
  </tr>
  <tr>
    <td><sub>POCO X6 Pro (Mali-G615 MC6, Android 16): 720p SGSR at 60 FPS with Touch Pro.</sub></td>
    <td><sub>POCO X6 Pro: 900p SGSR in native 20:9 Ultrawide at 58–60 FPS.</sub></td>
  </tr>
  <tr>
    <td><img src="docs/img/odin3_1080p_zerofg_120fps.jpg" alt="AYN Odin 3 1080p ZeroFG 120 FPS"></td>
    <td><img src="docs/img/mia3_armv80_540p_sgsr.jpg" alt="Xiaomi Mi A3 ARMv8.0 Android 17"></td>
  </tr>
  <tr>
    <td><sub>AYN Odin 3: 1080p SGSR HQ + ZeroFG v1.3.0 locked at 120 FPS (1% low: 120).</sub></td>
    <td><sub>Xiaomi Mi A3 (SD 665 / ARMv8.0 / Android 17): 540p SGSR via Turnip + Renut.</sub></td>
  </tr>
</table>

## Dragon HUB & PS2 Gateway

<table>
  <tr>
    <td><img src="docs/img/hub_ptbr_gateway.jpg" alt="Dragon HUB in PT-BR"></td>
    <td><img src="docs/img/gateway_budokai1_ps2.jpg" alt="Gateway Budokai 1 PS2 Legend of Hercule"></td>
  </tr>
  <tr>
    <td><sub>Dragon HUB with accented PT-BR Roboto typography.</sub></td>
    <td><sub>PS2 Gateway: Legend of Hercule (Budokai 1 PS2) at 60 FPS.</sub></td>
  </tr>
  <tr>
    <td><img src="docs/img/gateway_budokai2_board3d.jpg" alt="Gateway Budokai 2 PS2 Dragon World 3D"></td>
    <td><img src="docs/img/gateway_infinite_world.jpg" alt="Gateway Infinite World PS2 Dragon Mission"></td>
  </tr>
  <tr>
    <td><sub>PS2 Gateway: Dragon World 3D (Budokai 2 PS2) with hardware additive blend at 60 FPS.</sub></td>
    <td><sub>PS2 Gateway: Dragon Mission (Infinite World PS2) at 60 FPS.</sub></td>
  </tr>
</table>

## Real-Hardware Benchmarks (v0.9.0)

Measured in live 3D combat (*Dueling 1P vs COM*, World Tournament arena) with the signed Release Universal APK:

| Device | SoC / GPU | Android / CPU | Driver | Settings (Renut) | Combat FPS | GPU Time |
|---|---|---|---|---|---|---|
| **AYN Odin 3** | Snapdragon 8 Elite / Adreno 830 | Android 15 (ARMv8.2) | System (Qualcomm) | **1080p · SGSR HQ** | **60.0 FPS** (1% low: 60) | 3.16 ms |
| **AYN Odin 3** | Snapdragon 8 Elite / Adreno 830 | Android 15 (ARMv8.2) | System (Qualcomm) | **1080p · SGSR HQ · ZeroFG (`ReallyZero`)** | **60 → 120.0 FPS** (1% low: 120) | 3.49–4.31 ms |
| **AYN Odin 3** | Snapdragon 8 Elite / Adreno 830 | Android 15 (ARMv8.2) | System (Qualcomm) | **PS2 Gateway (B1 / B2 3D / IW)** | **60.0 FPS** | 1.2–2.5 ms |
| **POCO X6 Pro** | Dimensity 8300-Ultra / Mali-G615 MC6 | Android 16 (ARMv8.2) | System (Mali) | **720p · SGSR · FP16** | **59.6–60.0 FPS** | 2.9–9.7 ms |
| **POCO X6 Pro** | Dimensity 8300-Ultra / Mali-G615 MC6 | Android 16 (ARMv8.2) | System (Mali) | **900p · SGSR · Ultrawide 20:9** | **57.8–59.6 FPS** | 3.9–7.4 ms |
| **POCO X6 Pro** | Dimensity 8300-Ultra / Mali-G615 MC6 | Android 16 (ARMv8.2) | System (Mali) | **1080p · SGSR · FP16** | **53.5–60.0 FPS** | 8.9–16.4 ms |
| **POCO X6 Pro** | Dimensity 8300-Ultra / Mali-G615 MC6 | Android 16 (ARMv8.2) | System (Mali) | **720p · SGSR HQ · ZeroFG (`ReallyZero`)** | **90.8–107.6 FPS** (presented) | 4.8–9.0 ms |
| **Xiaomi Mi A3** | Snapdragon 665 / Adreno 610 | Android 17 (ARMv8.0) | Turnip (MrPurple T31v2) | **540p · SGSR · FP16 · FX OFF** | **26.2–34.6 FPS** (53–60 menus) | 16.5–38.1 ms |

## Requirements & Installation

- **Android 10–17 (API 29–37)**, 64-bit ARM (`arm64-v8a`, universal ARMv8.2 + ARMv8.0 APK), Vulkan 1.1+, ~3 GB free storage, and your own legal **USA (NTSC-U)** copy of *Dragon Ball Z: Budokai HD Collection*.
- Download the latest APK from [Releases](https://github.com/dfdx047/Dragon-Fury/releases/latest), import your `.iso` or extracted folder, optionally add your PS2 ISOs in **Settings → Gateway**, pick a Performance preset, and tap **PLAY**.

## How to Credit

If you fork, redistribute, or reuse code authored by **DFD (dfdx047)** from Dragon Fury, keep [LICENSE](LICENSE), [NOTICE](NOTICE), the copyright/SPDX headers in files authored by **DFD (dfdx047)**, and the attribution in the **About** screen (GPLv3 **Section 7(b)** additional term for DFD (dfdx047)'s contributions only — see [NOTICE](NOTICE)), crediting **DFD (dfdx047)** ([https://github.com/dfdx047/Dragon-Fury](https://github.com/dfdx047/Dragon-Fury)) alongside all upstream projects.

## License

Licensed under **GNU General Public License v3.0 or later (GPL-3.0-or-later)** ([LICENSE](LICENSE)), with Section 7(b) additional term in [NOTICE](NOTICE) for DFD (dfdx047)'s contributions only.

## Legal & Credits

No game data or ISOs are included. Dump your own legal discs. Non-commercial fan project; *Dragon Ball* belongs to Bird Studio/Shueisha, Toei Animation, and Bandai Namco.

- **novapowers0** ([DBZ-Budokai-3-HD-Collection](https://github.com/novapowers0/DBZ-Budokai-3-HD-Collection)), **ReXGlue SDK**, **Xenia**, **Zandatsu / Renut**, **ZeroFG v1.3.0**, **Qualcomm SGSR 1.0**, **SDL3**, **libadrenotools**, and the Android Vulkan driver community.

Developed by **dfdx047** · [Discord](https://discord.gg/nXSANX9V6k) · [YouTube](https://www.youtube.com/@DFDX47) · [Ko-fi](https://ko-fi.com/dfdx047)
