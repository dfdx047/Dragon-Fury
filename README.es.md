<p align="center"><img src="docs/banner.png" alt="Dragon Fury — Dragon Ball Z: Budokai HD Collection para Android" width="820"></p>

<p align="center">
  <a href="https://github.com/dfdx047/Dragon-Fury/releases/latest"><img src="https://img.shields.io/github/v/release/dfdx047/Dragon-Fury?label=Release&color=FF6D00" alt="Release"></a>
  <a href="https://github.com/dfdx047/Dragon-Fury/releases"><img src="https://img.shields.io/github/downloads/dfdx047/Dragon-Fury/total?label=Downloads&color=2962FF" alt="Downloads"></a>
  <img src="https://img.shields.io/badge/Android-10%E2%80%9317%20(API%2029%E2%80%9337)-3DDC84?logo=android&logoColor=white" alt="Android 10-17">
  <img src="https://img.shields.io/badge/ABI-Universal%20ARMv8.2%20%2B%20ARMv8.0-7C4DFF" alt="Universal ARMv8.2 + ARMv8.0">
  <img src="https://img.shields.io/badge/Renderer-Renut%20Vulkan%20%2B%20ZeroFG%20v1.3.0-E65100" alt="Renut + ZeroFG">
</p>

# Dragon Fury

[Português (Brasil)](README.md) · [English](README.en.md) · **Español**

Port nativo para Android de **Dragon Ball Z: Budokai 3 HD** y **Dragon Ball Z: Budokai HD** (*Budokai HD Collection* de Xbox 360), basado en la recompilación estática [DBZ Budokai 3 HD Collection](https://github.com/novapowers0/DBZ-Budokai-3-HD-Collection) (v1.5.7.2 offline, ReXGlue SDK). El código del juego se ejecuta **nativamente en ARM64** (sin emulador), con el renderizador nativo **Renut** en Vulkan, generación de fotogramas **ZeroFG v1.3.0**, reescalado espacial **Qualcomm SGSR 1.0**, **Pasarela PS2** (*Budokai 1*, *Budokai 2* e *Infinite World*), traducción al **Portugués (PT-BR)** y sistema completo de **Logros de Xbox 360**.

> **No incluye archivos del juego.** Necesitas tu propia copia legal de *Dragon Ball Z: Budokai HD Collection* (**USA / NTSC-U**) y, opcionalmente, tus propias ISOs de PS2 para la Pasarela.
>
> **Versión 0.9.0.** Validada en hardware real en **AYN Odin 3** (Android 15), **POCO X6 Pro** (Android 16) y **Xiaomi Mi A3** (ARMv8.0 / Android 17). Historial completo en [CHANGELOG.md](CHANGELOG.md).

## Novedades de la 0.9.0

- **Base actualizada a upstream v1.5.7.2 (100% offline)**: **Dragon HUB** completo (*Tag Team*, *Combate Rápido*, *Torre*, *Supervivencia*, *Kumite*, *Modo Héroe*, *Dragon Tactics*, *Dragon Rogue*, *Dragon Budokai Survivors* y **Portal / Pasarela PS2**).
- **Pasarela PS2 completa en Android** (swapchain `R8G8B8A8_UNORM`, mezcla aditiva por hardware, samplers `WRAP` y soporte `VtxOffset` >65.535 vértices): juega **La Leyenda de Mr. Satán** (*Budokai 1 PS2*), **Dragon World 3D y Nave de Babidi** (*Budokai 2 PS2*) y **Misión del Dragón** (*Infinite World PS2*) a **60 FPS** con tus ISOs ISO-9660 (2048 B/sector).
- **ZeroFG v1.3.0** (generación de fotogramas en Vulkan): modos **Rápido (`ReallyZero`)** y **Calidad (`Zero`)**, duplicando **60 → 120 FPS** en pantallas de 120 Hz (AYN Odin 3 a 1080p: **120,0 FPS constantes**; POCO X6 Pro Mali-G615 a 720p: **90–107 FPS**).
- **Qualcomm SGSR 1.0 (Fast y HQ)** en Renut con nitidez en vivo, además de **900p**, **1080p**, **FP16 en pixel shaders** y **5 perfiles rápidos de GPU** (Mínimo, Ligero, Equilibrado, Alto, Ultra).
- **Traducción completa al Portugués (PT-BR)** con fuente Android Roboto acentuada e interruptor dedicado en **Ajustes**.
- **Sistema completo de Logros de Xbox 360**: extracción automática de metadatos e iconos reales desde XDBF, pestañas en el Launcher y menú en juego con Gamerscore (`0 / 1000 G`), filtros, notificación toast no bloqueante y sonidos de trofeo.
- **Pestaña Drivers para todas las GPUs**: **Turnip** (Adreno), **PanVK** (Mali) y **RADV** (Xclipse) con 8 repositorios comunitarios, filtro Android, redirecciones HTTP 301/302 y activación automática.
- **Actualizador automático en segundo plano (WorkManager 12h)** con notificación nativa, tamaño del APK y notas en 3 idiomas.
- **APK Universal firmado (ARMv8.2 + ARMv8.0)** compatible con **Android 10 a Android 17 (API 29–37)**, con cumplimiento W^X (`setReadOnly`) y cero instrucciones LSE en ARMv8.0.

## Rendimiento real medido (v0.9.0)

| Dispositivo | SoC / GPU | Android / CPU | Driver | Configuración (Renut) | FPS en combate | Tiempo GPU |
|---|---|---|---|---|---|---|
| **AYN Odin 3** | Snapdragon 8 Elite / Adreno 830 | Android 15 (ARMv8.2) | Sistema (Qualcomm) | **1080p · SGSR HQ** | **60,0 FPS** (1% low: 60) | 3,16 ms |
| **AYN Odin 3** | Snapdragon 8 Elite / Adreno 830 | Android 15 (ARMv8.2) | Sistema (Qualcomm) | **1080p · SGSR HQ · ZeroFG (`ReallyZero`)** | **60 → 120,0 FPS** (1% low: 120) | 3,49–4,31 ms |
| **AYN Odin 3** | Snapdragon 8 Elite / Adreno 830 | Android 15 (ARMv8.2) | Sistema (Qualcomm) | **Pasarela PS2 (B1 / B2 3D / IW)** | **60,0 FPS** | 1,2–2,5 ms |
| **POCO X6 Pro** | Dimensity 8300-Ultra / Mali-G615 MC6 | Android 16 (ARMv8.2) | Sistema (Mali) | **720p · SGSR · FP16** | **59,6–60,0 FPS** | 2,9–9,7 ms |
| **POCO X6 Pro** | Dimensity 8300-Ultra / Mali-G615 MC6 | Android 16 (ARMv8.2) | Sistema (Mali) | **900p · SGSR · Ultrawide 20:9** | **57,8–59,6 FPS** | 3,9–7,4 ms |
| **POCO X6 Pro** | Dimensity 8300-Ultra / Mali-G615 MC6 | Android 16 (ARMv8.2) | Sistema (Mali) | **1080p · SGSR · FP16** | **53,5–60,0 FPS** | 8,9–16,4 ms |
| **POCO X6 Pro** | Dimensity 8300-Ultra / Mali-G615 MC6 | Android 16 (ARMv8.2) | Sistema (Mali) | **720p · SGSR HQ · ZeroFG (`ReallyZero`)** | **90,8–107,6 FPS** (presentados) | 4,8–9,0 ms |
| **Xiaomi Mi A3** | Snapdragon 665 / Adreno 610 | Android 17 (ARMv8.0) | Turnip (MrPurple T31v2) | **540p · SGSR · FP16 · Efectos OFF** | **26,2–34,6 FPS** (53–60 menús) | 16,5–38,1 ms |

## Requisitos e Instalación

- **Android 10–17 (API 29–37)**, ARM64 (APK universal ARMv8.2 + ARMv8.0), Vulkan 1.1+, ~3 GB libres y tu copia legal **USA (NTSC-U)** de *Dragon Ball Z: Budokai HD Collection*.
- Descarga el APK en [Releases](https://github.com/dfdx047/Dragon-Fury/releases/latest), importa tu `.iso` o carpeta extraída, añade opcionalmente tus ISOs de PS2 en **Ajustes → Pasarela**, elige un perfil de rendimiento y pulsa **JUGAR**.

## Cómo dar crédito

Si haces fork, redistribuyes o reutilizas código escrito por **DFD (dfdx047)** en Dragon Fury, conserva [LICENSE](LICENSE), [NOTICE](NOTICE), los encabezados de copyright/SPDX en los archivos de autoría de **DFD (dfdx047)** y la atribución en la pantalla **Acerca de** (término adicional de la **Sección 7(b)** de la GPLv3 solo para la parte de DFD (dfdx047) — consulta [NOTICE](NOTICE)), acreditando a **DFD (dfdx047)** ([https://github.com/dfdx047/Dragon-Fury](https://github.com/dfdx047/Dragon-Fury)) junto con los proyectos upstream.

## Licencia

Distribuido bajo **GNU General Public License v3.0 o posterior (GPL-3.0-or-later)** ([LICENSE](LICENSE)), con término adicional de la Sección 7(b) en [NOTICE](NOTICE) solo para la parte de DFD (dfdx047).

## Aviso legal y Créditos

No se incluyen archivos ni ISOs de juegos. Proyecto de fans sin fines comerciales; *Dragon Ball* pertenece a Bird Studio/Shueisha, Toei Animation y Bandai Namco.

Desarrollado por **dfdx047** · [Discord](https://discord.gg/nXSANX9V6k) · [YouTube](https://www.youtube.com/@DFDX47) · [Ko-fi](https://ko-fi.com/dfdx047)
