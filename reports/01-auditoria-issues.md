# Auditoria de Issues, Upstream PC e Catálogo `Xbox360-Patches` (Fase 1)

**Data:** 2026-12-25  
**Repositório:** `dfdx047/DBZ3-Android` → será renomeado para **`dfdx047/Dragon-Fury`** (Fase 7)  
**Base anterior:** `v0.8.0` (`4dc03bd`, upstream PC `v1.5.5.5` `b5bff8a`)  
**Upstream PC atual:** `novapowers0/DBZ-Budokai-3-HD-Collection` `v1.5.7.2` (`1dad0c6`)

---

## 1. Bancada ADB Autorizada (Validada na Fase 1)

| Aparelho | Conexão ADB | Android / API | SoC / GPU | Arquitetura |
|---|---|---|---|---|
| **AYN Odin 3** | `192.168.1.203:5555` (Wi-Fi migrado do USB `7f0c9d37`) | Android 15 (API 35) | Snapdragon 8 Elite / Adreno 830 (120 Hz) | ARMv8.2 |
| **POCO X6 Pro** | `192.168.1.213:5555` (Wi-Fi) | Android 16 (API 36) | Dimensity 8300-Ultra / Mali-G615 MC6 | ARMv8.2 |
| **Xiaomi Mi A3** | `192.168.1.136:5555` (Wi-Fi) | Android 17 (API 37) | Snapdragon 665 / Adreno 610 | ARMv8.0 (sem LSE) |

---

## 2. Mapeamento das Issues Abertas (`dfdx047/DBZ3-Android`)

| # | Autor | Idioma | Título / Problema | Diagnóstico & Plano de Ação | Ação na Fase 7 |
|---|---|---|---|---|---|
| **#6** | `jpaulob1995-alt` | PT-BR | Pedido de app gerenciador de arquivos para ler HD externo de PC no Android | **Fora de escopo** do port Dragon Fury. | Responder educadamente em PT-BR explicando que o foco exclusivo é o port de DBZ Budokai HD Collection e fechar como **not planned**. |
| **#7** | `justsom3kid` | EN | Crash antes do início da luta em **Mali-G57 MC2** (Helio G100, Android 16, 540p) | Logs anexados confirmam `VK_ERROR_DEVICE_LOST` no início da partida (logo após restore de depth/passes de luta). Em GPUs Mali legadas (Bifrost/Valhall Gen 1-3: G52/G57/G68/G78), `banjo_gpu_robustness_off=true`, compilação concorrente de pipelines (`libGLES_mali.so`), `point_sprite_gs` e ausência de scissor pass causam GPU fault. Aplicar patches Renut do *Dragon-Burst* (`mali-four-descriptor-sets`, `mali-serial-pipelines-auto`, `mali-no-point-sprite-gs`, `mali-scissor-pass`, `plume-state-inside-render-pass`, `present-own-command-list`, `finite-shader-constants`, e manter `banjo_gpu_robustness_off=false` em Mali legadas). | Responder em EN detalhando as correções específicas para Mali-G57 e manter aberta (aguardando reteste do autor em Mali-G57, pois a bancada possui Mali-G615). |
| **#8** | `mohamadwazny23-stack` (+ `NamekPiccolo`) | EN | Pedido de mais opções gráficas para reduzir carga de GPU (desativar sombras/efeitos) | Adicionar opções dedicadas de redução de carga na GPU (ex.: sombras/pós-processamento, preset de desempenho, otimizações FP16/discard/dead-resolves no Renut, SGSR e escalas de resolução incluindo 540p/900p). | Responder em EN listando as novas opções de otimização e redução de carga de GPU implementadas e fechar como resolvida (validada em hardware real). |
| **#9** | `NamekPiccolo` | EN | Erro Vulkan no Samsung A22 (Helio G80, **Mali-G52 MC2**): `descriptorIndexing 2048-textures 5-descriptor-sets` | `DragonFury` v0.8 exigia `>= 5` descriptor sets e `>= 2048` texturas. Aplicar `X360-0469` (layout mesclado de 4 descriptor sets em qualquer GPU não-Turnip com `< 5` sets) e reduzir limite mínimo bindless para `1024` texturas (como no *Dragon-Burst* `renut/0133`). Nota: se o driver stock da Mali-G52 não expuser `VK_EXT_descriptor_indexing`, o modo Xenia ou driver PanVK (agora listável na aba Drivers) serve como alternativa. | Responder em EN explicando as correções de 4 descriptor sets + 1024 texturas + suporte a PanVK/Xenia e manter aberta aguardando reteste do autor em Mali-G52. |
| **#10** | `devinprater` | EN | Leitor de acessibilidade para jogadores cegos — pergunta se queremos como PR | Contribuição extremamente valiosa e bem estruturada (baseada no leitor MIT do BlindChallengerX, opt-in desligado por padrão). | Responder calorosamente em EN na Fase 7 aceitando/encorajando o **Pull Request** (opção 1), pedindo apenas strings localizadas em `values/` + `values-pt/` + `values-es/`, desligado por padrão e mantendo a issue aberta para receber o PR. |

---

## 3. Auditoria Cruzada: `Xbox360-Patches` e `Dragon-Burst`

| Patch / ID | Descrição | Status no `DragonFury` v0.8 | Ação na Fase 2 |
|---|---|---|---|
| `X360-0467` | POSIX `ListFiles` usar `S_ISDIR(st.st_mode)` em Android FUSE `DT_UNKNOWN` | **Ausente** | Aplicar patch SDK `0080-posix-listfiles-dt-unknown.patch` |
| `X360-0468` | SDK CMake respeitar `REXGLUE_OUTPUT_DIR` para isolar ARMv8.2 e ARMv8.0 | **Parcial** (`CMakeLists.txt` do SDK precisa verificação para não vazar `.a` ARMv8.2) | Aplicar patch SDK `0081-sdk-respect-output-dir.patch` + verificar `objdump` zero LSE no build ARMv8.0 |
| `X360-0469` | Renut layout mesclado de 4 descriptor sets em Mali stock (`maxBoundDescriptorSets < 5`) | **Ausente** | Aplicar patch Renut + atualizar `renut_glue.cpp` (`>= 4` sets e `>= 1024` texturas) |
| `X360-0470` | Renut escala nativa **900p** (`1600x900`, fator `5/4`, código `7`) + auditoria **1080p** | **Ausente** | Aplicar patch Renut 900p + auditar 1080p no Budokai 1 e 3 |
| `X360-0471` | **ZeroFG v1.3.0** + `turnipA8xxPreemptGuard` + fix `sync_fd` Mali | **Ausente** (sem `third_party/zerofg`) | Copiar `third_party/zerofg`, integrar no `cmake/renut.cmake` e patches Renut/Plume + UI |
| `X360-0472` | Renut otimizações genéricas mobile (triple buffering, DepthHandOver D24S8, native present, dead resolves, mobile shadows) | **Ausente** | Portar patch Renut adaptado sobre `0212` |
| `X360-0473` | Renut SPIR-V FP16 full-chain (`RelaxedPrecision`), `LOAD_OP_CLEAR` pós-proc, bilinear < 720p | **Ausente** | Portar patch Renut adaptado sobre `0212` |
| `X360-0474` | Android 14+ W^X (`libgame_*.so` somente leitura), detecção de fallback silencioso Turnip e fallback de SoC por placa | **Ausente/Parcial** | Aplicar em `GameLib.kt`, `renut_glue.cpp` e `GpuProfile.kt` |
| `X360-0475` | Renut Glue: remover duplo pacing VBlank, liberar afinidade big.LITTLE (`cores=0`), turbo KGSL genérico no Turnip | **Parcial** (`cores=1` prendia big.LITTLE, sem `adrenotools_turbo`) | Atualizar `renut_glue.cpp` e SDK KGSL turbo |
| Mali stability (`0123`–`0134` do *Dragon-Burst*) | `plume-state-inside-render-pass`, `present-own-command-list`, `mali-scissor-pass`, `compile-guard-serial-pipelines`, `log-vulkan-driver-version`, `mailbox-when-vsync-off`, `finite-shader-constants`, `mali-serial-pipelines-auto`, `mali-no-point-sprite-gs`, `vertex-locations-16` (Adreno 610!) | **Ausentes** | Portar todos aplicáveis para `patches/renut/` do Dragon Fury |
| **SGSR** | Snapdragon Game Super Resolution (modos qualidade + nitidez) no pipeline Vulkan de present | **Ausente** | Implementar shader SPIR-V SGSR no `present.cpp` + exportar patch genérico para `Xbox360-Patches` |

---

## 4. Diff Completo com Upstream PC (`v1.5.5.5` → `v1.5.7.2`)

Verificado o intervalo `v1.5.5.5..v1.5.7.2` (`379 arquivos`, `+243.026 / -6.134 linhas`). Filtragem rigorosa (excluindo **100% do modo online/netplay** e código exclusivo de Windows/macOS):

### Incluir (100% offline)
- **Gateway (PS2 ISOs):**
  - Lógica original do **Infinite World / Dragon Mission** (`iw_mips.cpp`, `iw_gs_traductor.cpp`, `iw_trad_bucle.cpp`, `iw_mini_*.cpp`, `anim_iw.cpp`, `suelo_iw.cpp`, `pasarela_iw.cpp`, `res/datos/iw_minijuegos.toml`);
  - Melhorias e correções em **Budokai 2** (`pasarela_b2.cpp`, `b2_*.h`, `res/datos/b2_ordenes.toml`, `b2_sonidos.toml`) e **Lenda do Mr. Satan / Budokai 1 PS2** (`pasarela_b1.cpp`, `res/datos/satan_tiempos.toml`);
  - Modelos/texturas PS2 (`ps2_modelo.cpp`, `pasarela.cpp`, `pasarela_misiones.cpp`, `pasarela_nave.cpp`) — investigar e corrigir bugs de texturas/renderização no Android/Renut na Fase 3.
- **Novos modos e conteúdos offline:**
  - **Dragon Tactics** (`src/tactics/*`);
  - **Dragon Survivors** (`src/survivors/*`, `res/survivors/*`, `res/mejoras/*`);
  - **Dragon Rogue** (`src/rogue*.cpp`, `res/datos/rogue_caminos.toml`);
  - **Modo Herói expandido & Avatar CaC** (`src/heroe*.cpp`, `src/cac/*`, `res/heroe/*`, `res/datos/xv2_cac.toml`);
  - **Seletor de cenários infinito**, ocultação de duplicados (`res/datos/escenarios_repetidos.toml`, `escenarios_no_jugables.toml`), **modo Sem HUD**, melhorias no **HUB**, **Tag Team offline**, **fusões**, **transformações**, **cinemáticas**, **boca (`boca.cpp`)**, **áudio próprio (`xma_propio.cpp`)**, **ícones de botão**, `res/ingame_ui/i18n_modos.toml` (traduções PT-BR/EN/ES dos modos!).
- **Patches SDK offline relevantes:** `afs.cpp` (ScanModDirs / mods), `dbz3_texture_pack.cpp`, `vulkan/texture_cache.cpp`, `sdl_audio_driver.cpp` (áudio compartilhado IW).

### Excluir explicitamente
- Tudo de modo online/netplay/ranking online (`src/net/*` mudanças de protocolo, `ranking_online.cpp` chamadas de rede, `libjuice`, relatórios de conexão online);
- Código exclusivo de Windows/macOS (D3D12 shaders/presenter, Win32 watchdog/winmm, CI macOS/MoltenVK).
