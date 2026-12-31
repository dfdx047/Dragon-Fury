<p align="center"><img src="docs/banner.png" alt="Dragon Fury — Dragon Ball Z: Budokai HD Collection para Android" width="820"></p>

<p align="center">
  <a href="https://github.com/dfdx047/Dragon-Fury/releases/latest"><img src="https://img.shields.io/github/v/release/dfdx047/Dragon-Fury?label=Release&color=FF6D00" alt="Release"></a>
  <a href="https://github.com/dfdx047/Dragon-Fury/releases"><img src="https://img.shields.io/github/downloads/dfdx047/Dragon-Fury/total?label=Downloads&color=2962FF" alt="Downloads"></a>
  <img src="https://img.shields.io/badge/Android-10%E2%80%9317%20(API%2029%E2%80%9337)-3DDC84?logo=android&logoColor=white" alt="Android 10-17">
  <img src="https://img.shields.io/badge/ABI-Universal%20ARMv8.2%20%2B%20ARMv8.0-7C4DFF" alt="Universal ARMv8.2 + ARMv8.0">
  <img src="https://img.shields.io/badge/Renderer-Renut%20Vulkan%20%2B%20ZeroFG%20v1.3.0-E65100" alt="Renut + ZeroFG">
</p>

# Dragon Fury

**Português (Brasil)** · [English](README.en.md) · [Español](README.es.md)

Port nativo para Android de **Dragon Ball Z: Budokai 3 HD** e **Dragon Ball Z: Budokai HD** (*Budokai HD Collection* de Xbox 360), construído sobre a recompilação estática [DBZ Budokai 3 HD Collection](https://github.com/novapowers0/DBZ-Budokai-3-HD-Collection) (v1.5.7.2 offline, ReXGlue SDK). O código do jogo roda **nativo em ARM64** (não é emulador), com o renderizador nativo **Renut** (Direct3D 9 do Xbox 360 traduzido direto para Vulkan), geração de quadros **ZeroFG v1.3.0**, upscaler espacial **Qualcomm SGSR 1.0**, **Gateway PS2** (*Budokai 1*, *Budokai 2* e *Infinite World*), tradução em **Português (PT-BR)** e sistema completo de **Conquistas do Xbox 360**.

> **Nenhum arquivo do jogo vem incluído.** Você precisa da sua própria cópia legal de *Dragon Ball Z: Budokai HD Collection* (**USA / NTSC-U**) e, opcionalmente, das suas ISOs legais de PS2 para o modo Portal (Gateway).
>
> **Versão 0.9.0.** Validada em hardware real no **AYN Odin 3** (Android 15), **POCO X6 Pro** (Android 16) e **Xiaomi Mi A3** (ARMv8.0 / Android 17). Histórico completo em [CHANGELOG.md](CHANGELOG.md).

<p align="center">
  <img src="docs/img/odin3_1080p_sgsrhq.jpg" alt="Budokai 3 HD em 1080p SGSR HQ no AYN Odin 3" width="820"><br>
  <sub>AYN Odin 3 (Snapdragon 8 Elite / Adreno 830): Budokai 3 HD em 1080p + SGSR HQ a 60 FPS cravados (GPU 3,16 ms/frame).</sub>
</p>

## Novidades da 0.9.0

- **Base atualizada para upstream v1.5.7.2 (100% offline)** com novos modos do **Dragon HUB** (*Tag Team*, *Combate Rápido*, *Torre*, *Sobrevivência*, *Kumite*, *Modo Herói*, *Dragon Tactics*, *Dragon Rogue*, *Dragon Budokai Survivors* e **Portal / Gateway PS2**).
- **Gateway PS2 completo e funcional no Android** (com correção de swapchain `R8G8B8A8_UNORM`, blend aditivo por hardware, samplers `WRAP` e suporte a >65.535 vértices `VtxOffset`): jogue **Lenda do Mr. Satan** (*Budokai 1 PS2*), **Dragon World 3D & Nave de Babidi** (*Budokai 2 PS2*) e **Missão do Dragão** (*Infinite World PS2*) a **60 FPS** usando suas próprias ISOs ISO-9660 (2048 B/setor).
- **ZeroFG v1.3.0** (geração de quadros em Vulkan com *HUD S.H.I.E.L.D.* / *Motion R.A.N.G.E.* / *Clean S.C.O.U.T.*): modos **Rápido (`ReallyZero`)** e **Qualidade (`Zero`)** dobrando **60 → 120 FPS** em telas de 120 Hz (AYN Odin 3 em 1080p: **120,0 FPS cravados**; POCO X6 Pro Mali-G615 em 720p: **90–107 FPS**).
- **Qualcomm SGSR 1.0 (Fast e HQ)** integrado ao apresentador do Renut com controle de nitidez ao vivo, além de **resolução 900p**, **1080p**, **FP16 em pixel shaders** e **5 perfis rápidos de GPU** (Mínimo, Leve, Equilibrado, Alto e Ultra).
- **Tradução em Português (PT-BR)** completa para o Dragon HUB, Portal/Gateway, modos extras e menus do app, com fonte Android Roboto acentuada e interruptor dedicado em **Ajustes → Tradução em Português (PT-BR)**.
- **Sistema completo de Conquistas do Xbox 360**: extração automática de metadados e ícones reais do XDBF (`yae3_xenon.xex` / `yae1_xenon.xex`), aba no Launcher e no menu in-game com Gamerscore (`0 / 1000 G`), filtros, notificação toast flutuante não-bloqueante e sons de troféu (Bronze / Prata / Ouro / Platina).
- **Aba Drivers atualizada para todas as GPUs**: famílias **Turnip** (Adreno), **PanVK** (Mali) e **RADV** (Xclipse) com 8 repositórios ativos da comunidade, filtro automático de pacotes Android, correção de redirects HTTP 301/302 e ativação automática após download/importação.
- **Auto-Updater em segundo plano (WorkManager 12h)** com notificação nativa do Android, tamanho do APK e changelog trilíngue no diálogo de atualização.
- **APK Universal assinado (ARMv8.2 + ARMv8.0)** compatível com **Android 10 ao Android 17 (API 29–37)**, incluindo W^X (`setReadOnly`) para Android 14–17 e zero instruções LSE vazadas no conjunto ARMv8.0.

## Destaques visuais (bancada real)

<table>
  <tr>
    <td><img src="docs/img/poco_x6_pro_fight_sgsr.jpg" alt="POCO X6 Pro luta 720p SGSR"></td>
    <td><img src="docs/img/poco_x6_pro_900p_ultrawide.jpg" alt="POCO X6 Pro 900p Ultrawide"></td>
  </tr>
  <tr>
    <td><sub>POCO X6 Pro (Mali-G615 MC6, Android 16): 720p SGSR a 60 FPS com Touch Pro.</sub></td>
    <td><sub>POCO X6 Pro: 900p SGSR em Ultrawide 20:9 real a 58–60 FPS.</sub></td>
  </tr>
  <tr>
    <td><img src="docs/img/odin3_1080p_zerofg_120fps.jpg" alt="AYN Odin 3 1080p ZeroFG 120 FPS"></td>
    <td><img src="docs/img/mia3_armv80_540p_sgsr.jpg" alt="Xiaomi Mi A3 ARMv8.0 Android 17"></td>
  </tr>
  <tr>
    <td><sub>AYN Odin 3: 1080p SGSR HQ + ZeroFG v1.3.0 a 120 FPS cravados (1% low: 120).</sub></td>
    <td><sub>Xiaomi Mi A3 (SD 665 / ARMv8.0 / Android 17): 540p SGSR via Turnip + Renut.</sub></td>
  </tr>
</table>

## Dragon HUB PT-BR & Gateway PS2

<table>
  <tr>
    <td><img src="docs/img/hub_ptbr_gateway.jpg" alt="Dragon HUB em PT-BR"></td>
    <td><img src="docs/img/gateway_budokai1_ps2.jpg" alt="Gateway Budokai 1 PS2 Lenda do Mr. Satan"></td>
  </tr>
  <tr>
    <td><sub>Dragon HUB em Português (PT-BR) com acentuação nítida (Roboto).</sub></td>
    <td><sub>Gateway PS2: Lenda do Mr. Satan (Budokai 1 PS2) a 60 FPS.</sub></td>
  </tr>
  <tr>
    <td><img src="docs/img/gateway_budokai2_board3d.jpg" alt="Gateway Budokai 2 PS2 Tabuleiro 3D"></td>
    <td><img src="docs/img/gateway_infinite_world.jpg" alt="Gateway Infinite World PS2 Missão do Dragão"></td>
  </tr>
  <tr>
    <td><sub>Gateway PS2: Dragon World 3D (Budokai 2 PS2) com blend aditivo e 60 FPS.</sub></td>
    <td><sub>Gateway PS2: Missão do Dragão (Infinite World PS2) a 60 FPS.</sub></td>
  </tr>
</table>

## Conquistas, Drivers e Menu In-Game

<table>
  <tr>
    <td><img src="docs/img/launcher_achievements.jpg" alt="Conquistas Xbox 360 extraídas do XDBF"></td>
    <td><img src="docs/img/launcher_drivers_panvk.jpg" alt="Aba Drivers Turnip / PanVK / RADV"></td>
    <td><img src="docs/img/ingame_menu.jpg" alt="Menu lateral in-game"></td>
  </tr>
  <tr>
    <td><sub>43 conquistas reais extraídas do XDBF com ícones e Gamerscore.</sub></td>
    <td><sub>Drivers Turnip, PanVK (Mali) e RADV direto do GitHub.</sub></td>
    <td><sub>Menu lateral in-game translúcido com Conquistas e Controles.</sub></td>
  </tr>
</table>

## Benchmarks reais (v0.9.0)

Medidos em combate 3D real (*Dueling 1P vs COM*, arena World Tournament) com o APK Universal Release assinado:

| Aparelho | SoC / GPU | Android / CPU | Driver | Configuração (Renut) | FPS em combate | Tempo de GPU |
|---|---|---|---|---|---|---|
| **AYN Odin 3** | Snapdragon 8 Elite / Adreno 830 | Android 15 (ARMv8.2) | Sistema (Qualcomm) | **1080p · SGSR HQ** | **60,0 FPS** (1% low: 60) | 3,16 ms |
| **AYN Odin 3** | Snapdragon 8 Elite / Adreno 830 | Android 15 (ARMv8.2) | Sistema (Qualcomm) | **1080p · SGSR HQ · ZeroFG (`ReallyZero`)** | **60 → 120,0 FPS** (1% low: 120) | 3,49–4,31 ms |
| **AYN Odin 3** | Snapdragon 8 Elite / Adreno 830 | Android 15 (ARMv8.2) | Sistema (Qualcomm) | **Gateway PS2 (B1 / B2 3D / IW)** | **60,0 FPS** | 1,2–2,5 ms |
| **POCO X6 Pro** | Dimensity 8300-Ultra / Mali-G615 MC6 | Android 16 (ARMv8.2) | Sistema (Mali) | **720p · SGSR · FP16** | **59,6–60,0 FPS** | 2,9–9,7 ms |
| **POCO X6 Pro** | Dimensity 8300-Ultra / Mali-G615 MC6 | Android 16 (ARMv8.2) | Sistema (Mali) | **900p · SGSR · Ultrawide 20:9** | **57,8–59,6 FPS** | 3,9–7,4 ms |
| **POCO X6 Pro** | Dimensity 8300-Ultra / Mali-G615 MC6 | Android 16 (ARMv8.2) | Sistema (Mali) | **1080p · SGSR · FP16** | **53,5–60,0 FPS** | 8,9–16,4 ms |
| **POCO X6 Pro** | Dimensity 8300-Ultra / Mali-G615 MC6 | Android 16 (ARMv8.2) | Sistema (Mali) | **720p · SGSR HQ · ZeroFG (`ReallyZero`)** | **90,8–107,6 FPS** (apresentados) | 4,8–9,0 ms |
| **Xiaomi Mi A3** | Snapdragon 665 / Adreno 610 | Android 17 (ARMv8.0) | Turnip (MrPurple T31v2) | **540p · SGSR · FP16 · Efeitos OFF** | **26,2–34,6 FPS** (53–60 menus) | 16,5–38,1 ms |

## Requisitos

| | |
|---|---|
| **Android** | Android 10 até Android 17 (API 29–37), 64-bit (`arm64-v8a`) |
| **CPU** | ARM64 — o mesmo APK universal inclui binários otimizados para **ARMv8.2+** e **ARMv8.0** (sem LSE, ex.: Snapdragon 660/665/835), escolhidos automaticamente |
| **GPU** | Vulkan 1.1+ — Adreno 6xx/7xx/8xx, Mali Valhall/Bifrost (com suporte a tabela de 1024 texturas) ou Samsung Xclipse |
| **Armazenamento** | ~3 GB livres para *Budokai HD Collection* (+ espaço extra opcional para ISOs de PS2 do Gateway) |
| **Jogo** | Cópia legal de *Dragon Ball Z: Budokai HD Collection* (**USA / NTSC-U**, Xbox 360) |

## Como instalar

1. Baixe o APK em [Releases](https://github.com/dfdx047/Dragon-Fury/releases/latest) e instale.
2. Abra o **Dragon Fury**, escolha **Budokai 3** ou **Budokai 1** e toque em **Importar .iso** (ou **Pasta extraída**).
3. *(Opcional)* Em **Ajustes → Gateway (Jogos de PS2)**, selecione suas ISOs de *Budokai 1*, *Budokai 2* e *Infinite World* (ISO-9660 padrão 2048 B/setor).
4. Em **Desempenho**, escolha um perfil rápido (Mínimo / Leve / Equilibrado / Alto / Ultra) e toque em **JOGAR**.

## Compilar do zero

```bash
bash tools/setup-external.sh
bash tools/apply-patches.sh
bash tools/apply-renut-patches.sh
bash tools/codegen.sh /caminho/para/yae3_xenon.xex
./gradlew assembleRelease
```

## Como dar crédito

Se você fizer fork, redistribuir ou reutilizar código escrito por **DFD (dfdx047)** no Dragon Fury, mantenha [LICENSE](LICENSE), [NOTICE](NOTICE), os cabeçalhos de copyright/SPDX nos arquivos de autoria de **DFD (dfdx047)** e a atribuição na tela **Sobre** do app (termo adicional da **Seção 7(b)** da GPLv3 apenas para a parte de DFD (dfdx047) — veja [NOTICE](NOTICE)), creditando **DFD (dfdx047)** ([https://github.com/dfdx047/Dragon-Fury](https://github.com/dfdx047/Dragon-Fury)) junto aos projetos upstream.

## Licença

Distribuído sob a **GNU General Public License v3.0 ou posterior (GPL-3.0-or-later)** ([LICENSE](LICENSE)), com termo adicional da Seção 7(b) em [NOTICE](NOTICE) apenas para a parte de DFD (dfdx047).

## Aviso legal & Créditos

Nenhum arquivo de jogo ou ISO é distribuído com este projeto. Use sempre suas próprias cópias legais. Projeto de fã, sem fins comerciais. *Dragon Ball* pertence a Bird Studio/Shueisha, Toei Animation e Bandai Namco.

- **novapowers0**: [DBZ-Budokai-3-HD-Collection](https://github.com/novapowers0/DBZ-Budokai-3-HD-Collection) (base PC v1.5.7.2).
- **ReXGlue SDK & Xenia**: base do runtime e renderizador emulado.
- **Zandatsu / Renut**: renderizador nativo D3D9→Vulkan e otimizações mobile.
- **ZeroFG v1.3.0 & Qualcomm SGSR 1.0**: geração de quadros e upscaling espacial.
- **SDL3, libadrenotools & comunidade de drivers**: MrPurple666, StevenMXZ, K11MCH1, whitebelyash, JimVulkan, FristOneRR e zenithblue-oss.

Desenvolvido por **dfdx047** · [Discord](https://discord.gg/nXSANX9V6k) · [YouTube](https://www.youtube.com/@DFDX47) · [Ko-fi](https://ko-fi.com/dfdx047)
