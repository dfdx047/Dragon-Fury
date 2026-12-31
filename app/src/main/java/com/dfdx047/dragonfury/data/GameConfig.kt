// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under GPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonfury.data

import java.io.File

/**
 * Predefinicoes rapidas de desempenho (Issue #8: reduzir carga na GPU com um toque).
 */
enum class GpuPreset { MINIMUM, LIGHT, BALANCED, HIGH, ULTRA }

/**
 * Opcoes do jogo, guardadas no dbz3_user.toml / dbz1_user.toml que o runtime le no arranque
 * (LoadUserSettings -> rex::cvar::LoadConfig). O launcher escreve o ficheiro
 * antes de abrir o jogo, por isso ate as opcoes "so no arranque" (resolucao
 * interna, MSAA, anisotropico) entram sem reiniciar. As mudancas feitas no
 * menu rapido do jogo ficam no mesmo ficheiro e o launcher le-as ao abrir.
 */
data class GameConfig(
    // Desempenho / imagem
    val resolutionScale: Int = 1,             // dbz3_resolution_scale 1-3 (720p x N)
    // Abaixo de 720p: 50 (360p), 75 (540p), 100 (720p).
    // No Renut tambem: 125 (900p = 5/4) e 150 (1080p = 3/2) via sa2_render_height_handheld.
    val resolutionPercent: Int = 100,         // draw_resolution_percent (<=100 no Xenia; 125/150 no Renut)
    // "Tela": a altura que a imagem ocupa na tela (ScreenFit), refeita a cada gravacao.
    val screenRes: Boolean = false,           // swordman_resolution_choice = "screen"
    val presentEffect: String = "bilinear",   // dbz3_present_effect bilinear|cas|fsr|sgsr|sgsr_hq
    val fsrRender: String = "native",         // dbz3_fsr_render native|quality|balanced|performance|ultra_performance
    val fsrSharpness: Double = 0.2,           // dbz3_fsr_sharpness 0-2 (0 = mais nitido)
    val casSharpness: Double = 0.0,           // dbz3_cas_sharpness 0-1
    val sgsrSharpness: Double = 1.0,          // swordman_renut_sgsr_sharpness 0-2 (1.0 = padrao Qualcomm)
    val fxaa: String = "none",                // dbz3_fxaa none|fxaa|fxaa_extreme
    val msaa2x: Boolean = true,               // dbz3_native_2x_msaa
    val anisotropic: Int = 5,                 // dbz3_anisotropic 0-5 (5 = 16x)
    val rimLight: Double = 1.0,               // dbz3_hd_rim_light 0-1 (brilho HD)
    val dither: Boolean = false,              // dbz3_present_dither
    val frameCap: Int = 60,                   // dbz3_frame_cap (30 ou 60) + dbz3_frameskip (30 = 1)
    // 120 FPS interpolado legado (Xenia, patch 0057). No Renut, prefira o ZeroFG v1.3.0.
    val frameInterp: Boolean = false,         // dbz3_frame_interpolation
    // ZeroFG v1.3.0 (renut/0224): geracao de quadros por fluxo optico no Renut.
    val zeroFgMode: String = "off",           // swordman_zerofg_mode off|reallyzero|zero
    val zeroFgMaxHeight: Int = 720,           // swordman_zerofg_max_height 540|720|900|1080
    val zeroFgForce: Boolean = false,         // swordman_zerofg_force (forca mesmo em 60 Hz / 30->60)
    val showFps: Boolean = false,             // dbz3_show_fps
    val letterbox: Boolean = true,            // present_letterbox (16:9 com barras / esticar)
    // Ultrawide: interruptor separado, combina com qualquer resolucao no Renut.
    val widescreen: Boolean = false,          // dbz3_widescreen
    // Jogo (100% offline: modo online permanece sempre desativado)
    val gameLanguage: Int = 1,                // dbz3_language 1 EN, 2 JP, 3 DE, 4 FR, 5 ES, 6 IT
    val ptBrTranslation: Boolean = false,     // traducao PT-BR completa do jogo (Budokai 1/3 + Hub + Gateway)
    val tagTeam: Boolean = true,              // dbz3_tag_team_enabled
    val online: Boolean = false,              // dbz3_online_enabled (sempre false no Android offline)
    val formSelect: Boolean = true,           // dbz3_form_select_enabled (LT/RT escolhem a forma inicial)
    val hub: Boolean = true,                  // dbz3_hub_enabled (fila HUB do menu principal)
    val tutorials: Boolean = true,            // dbz3_tutoriales
    val texturePacksOn: Boolean = true,       // dbz3_texture_packs_on
    // Audio
    val masterVolume: Double = 1.0,           // dbz3_master_volume
    val mute: Boolean = false,                // dbz3_mute
    // Comando fisico
    val deadzone: Double = 0.1,               // dbz3_deadzone
    val rumble: Boolean = true,               // dbz3_rumble
    // Cheats
    val unlockAllCharacters: Boolean = false, // dbz3_unlock_all_characters
    // Depuracao e otimizacoes de GPU
    val verboseLog: Boolean = false,          // log_level = "debug" (senao "info")
    val perfLogging: Boolean = false,         // dbz3_perf_logging + logs/gpu_stats.log
    val directResolve: Int = 1,               // dbz3_direct_resolve_texture 0/1
    val directResolveFast: Boolean = true,    // dbz3_direct_resolve_skip_memory
    val rtDirect: Boolean = true,             // dbz3_rt_direct
    val specShaders: Boolean = true,          // dbz3_spec_texture_signs + dbz3_tex_implicit_lod
    // Efeitos do jogo (desligar alivia bastante GPUs fracas - Issue #8).
    val fxBloom: Boolean = true,              // dbz3_fx_bloom
    val fxDof: Boolean = true,                // dbz3_fx_dof
    val fxFxaa: Boolean = true,               // dbz3_fx_fxaa
    val renutPsFp16: Boolean = true,          // swordman_renut_ps_fp16 (FP16 nos shaders do Renut)
    // Renderizador: auto = Renut em todas as GPUs; xenos = Xenia apenas se escolhido.
    val renderer: String = "auto",            // swordman_renderer_choice auto|renut|xenos
    // Renut: afinidade de CPU (0 = livre [padrao], 1 = nucleos grandes, 2 = dividido).
    val renutCores: Int = 0,                  // swordman_renut_cores 0-2
) {
    /** O jogo arranca no Renut com estas opcoes. */
    val useRenut: Boolean get() = renderer != "xenos"

    /** ZeroFG v1.3.0 ativo (apenas no Renut). */
    val zeroFgOn: Boolean get() = useRenut && zeroFgMode in ZEROFG_ACTIVE

    /**
     * sa2_render_height_handheld: a altura que o Renut desenha
     * (render_scale.h: 360, 480, 540, 720, 900, 1080, 1440, 2160).
     */
    val renutHeight: Int get() = when {
        resolutionScale > 1 -> 720 * resolutionScale.coerceAtMost(MAX_RESOLUTION_SCALE)
        screenRes -> ScreenFit.renutHeight(letterbox && !wideOn)
        effectivePercent == PERCENT_900 -> 900
        effectivePercent == PERCENT_1080 -> 1080
        else -> 720 * effectivePercent / 100
    }

    /** Filtro efetivo (SGSR so existe no Renut; no Xenia cai para FSR 1). */
    val effectivePresentEffect: String get() =
        if (!useRenut && presentEffect in SGSR_EFFECTS) "fsr" else presentEffect

    fun toToml(): Map<String, Any> {
        val effZeroFg = if (useRenut && zeroFgMode in ZEROFG_MODES) zeroFgMode else "off"
        val legacyInterp = frameInterp && effZeroFg == "off"
        return linkedMapOf(
            "dbz3_quality_preset" to "manual",
            "dbz3_input_backend" to "sdl",
            "quick_menu_buttons" to "none",
            "dbz3_resolution_scale" to resolutionScale.coerceIn(1, MAX_RESOLUTION_SCALE),
            "draw_resolution_percent" to effectivePercent.coerceAtMost(100),
            "dbz3_present_effect" to effectivePresentEffect,
            "dbz3_fsr_render" to fsrRender,
            "dbz3_fsr_sharpness" to fsrSharpness.coerceIn(0.0, 2.0),
            "dbz3_cas_sharpness" to casSharpness.coerceIn(0.0, 1.0),
            "swordman_renut_sgsr_sharpness" to sgsrSharpness.coerceIn(0.0, 2.0),
            "dbz3_fxaa" to fxaa,
            "dbz3_native_2x_msaa" to msaa2x,
            "dbz3_anisotropic" to anisotropic.coerceIn(0, 5),
            "dbz3_hd_rim_light" to rimLight.coerceIn(0.0, 1.0),
            "dbz3_present_dither" to dither,
            "dbz3_frame_cap" to if (legacyInterp) 60 else frameCap,
            "dbz3_frameskip" to if (!legacyInterp && frameCap in 1..30) 1 else 0,
            "dbz3_frame_interpolation" to legacyInterp,
            "swordman_zerofg_mode" to effZeroFg,
            "swordman_zerofg_max_height" to zeroFgMaxHeight.let { if (it in ZEROFG_HEIGHTS) it else 720 },
            "swordman_zerofg_force" to zeroFgForce,
            "dbz3_show_fps" to showFps,
            "present_letterbox" to keepAspect,
            // Com traducao PT-BR ligada: jogo base em ingles (data_usi.afs/data_us.afs sobreposto pelo patch PT-BR)
            // e textos do Hub/Gateway/modos em portugues (dbz3_ui_language = "pt").
            "dbz3_language" to if (ptBrTranslation) 1 else gameLanguage.coerceIn(1, 6),
            "dbz3_ui_language" to if (ptBrTranslation) "pt" else "",
            "df_ptbr_translation" to ptBrTranslation,
            "dbz3_tag_team_enabled" to tagTeam,
            "dbz3_online_enabled" to false,
            "dbz3_form_select_enabled" to formSelect,
            "dbz3_hub_enabled" to hub,
            "dbz3_tutoriales" to tutorials,
            "dbz3_texture_packs_on" to texturePacksOn,
            "dbz3_master_volume" to masterVolume.coerceIn(0.0, 1.0),
            "dbz3_mute" to mute,
            "dbz3_deadzone" to deadzone.coerceIn(0.0, 0.9),
            "dbz3_rumble" to rumble,
            "dbz3_unlock_all_characters" to unlockAllCharacters,
            "log_level" to if (verboseLog) "debug" else "info",
            "dbz3_perf_logging" to perfLogging,
            "dbz3_direct_resolve_texture" to directResolve.coerceIn(0, 2),
            "dbz3_direct_resolve_skip_memory" to directResolveFast,
            "dbz3_rt_direct" to rtDirect,
            "dbz3_spec_texture_signs" to specShaders,
            "dbz3_tex_implicit_lod" to specShaders,
            "dbz3_fx_bloom" to fxBloom,
            "dbz3_fx_dof" to fxDof,
            "dbz3_fx_fxaa" to fxFxaa,
            "swordman_renut_ps_fp16" to renutPsFp16,
            "vulkan_sparse_shared_memory" to false,
            "swordman_renderer" to if (useRenut) "renut" else "xenos",
            "swordman_renderer_choice" to renderer,
            "swordman_renut_cores" to renutCores.coerceIn(0, 2),
            "sa2_render_height_handheld" to renutHeight,
            "swordman_resolution_choice" to if (screenRes && resolutionScale == 1) "screen" else "",
            "swordman_aspect" to if (keepAspect) "original" else "stretch",
            "dbz3_aspect" to if (keepAspect) "keep" else "stretch",
            "dbz3_widescreen" to wideOn,
        )
    }

    val wideOn: Boolean get() = widescreen && wideAvailable
    val wideAvailable: Boolean get() = useRenut
    val keepAspect: Boolean get() = letterbox || wideOn

    fun aspectToml(): Map<String, String> = mapOf(
        "present_letterbox" to keepAspect.toString(),
        "swordman_aspect" to if (keepAspect) "original" else "stretch",
        "dbz3_aspect" to if (keepAspect) "keep" else "stretch",
        "dbz3_widescreen" to wideOn.toString(),
    )

    /** Percentagem que o jogo usa: abaixo de 100, ou 125 (900p) / 150 (1080p) no Renut. */
    val effectivePercent: Int
        get() = when {
            resolutionScale > 1 -> 100
            screenRes -> ScreenFit.xeniaPercent(letterbox)
            resolutionPercent == PERCENT_900 -> if (useRenut) PERCENT_900 else 100
            resolutionPercent == PERCENT_1080 -> if (useRenut) PERCENT_1080 else 100
            else -> resolutionPercent.let { if (it in PERCENTS) it else 100 }
        }

    /** Taxa de saida pedida a tela: 120 Hz com ZeroFG (em 60 FPS) ou interpolacao legada, senao 60 Hz. */
    val outputHz: Int get() = when {
        zeroFgOn && frameCap > 30 -> 120
        frameInterp && !zeroFgOn -> 120
        else -> 60
    }

    /** Resolucao escolhida como uma so lista: (escala, percentagem). */
    val resolutionChoice: Pair<Int, Int> get() = if (screenRes && resolutionScale == 1) 1 to SCREEN_PERCENT
        else resolutionScale to effectivePercent

    /**
     * Predefinicao inicial conforme o tier da GPU (Mali, Adreno ou Xclipse).
     */
    fun withGpuPreset(profile: com.dfdx047.dragonfury.drivers.GpuProfile): GameConfig {
        if (profile.tier != com.dfdx047.dragonfury.drivers.GpuTier.LOW) return this
        val defaultRes = resolutionScale == 1 && resolutionPercent == 100
        return copy(
            resolutionPercent = if (defaultRes) 75 else resolutionPercent,
            screenRes = screenRes || (defaultRes && ScreenFit.small()),
            frameCap = if (profile.isBifrost) 30 else frameCap,
            renderer = if (profile.isBifrost && renderer == "auto") "xenos" else renderer,
            msaa2x = false,
            fxBloom = false,
            fxDof = false,
            fxFxaa = false,
            renutPsFp16 = true,
        )
    }

    /** Aplica uma predefinicao rapida de desempenho (Issue #8). */
    fun withQuickPreset(preset: GpuPreset): GameConfig = when (preset) {
        GpuPreset.MINIMUM -> copy(
            resolutionScale = 1, resolutionPercent = 50, screenRes = false,
            frameCap = 30, frameInterp = false, zeroFgMode = "off",
            presentEffect = "bilinear", msaa2x = false, anisotropic = 0,
            fxBloom = false, fxDof = false, fxFxaa = false, rimLight = 0.0,
            renutPsFp16 = true,
        )
        GpuPreset.LIGHT -> copy(
            resolutionScale = 1, resolutionPercent = 75, screenRes = false,
            frameCap = 60, frameInterp = false, zeroFgMode = "off",
            presentEffect = if (useRenut) "sgsr" else "fsr", msaa2x = false, anisotropic = 2,
            fxBloom = false, fxDof = false, fxFxaa = false, rimLight = 0.5,
            renutPsFp16 = true,
        )
        GpuPreset.BALANCED -> copy(
            resolutionScale = 1, resolutionPercent = 100, screenRes = false,
            frameCap = 60, frameInterp = false,
            presentEffect = if (useRenut) "sgsr" else "fsr", msaa2x = true, anisotropic = 4,
            fxBloom = true, fxDof = false, fxFxaa = true, rimLight = 1.0,
            renutPsFp16 = true,
        )
        GpuPreset.HIGH -> copy(
            resolutionScale = 1, resolutionPercent = if (useRenut) PERCENT_900 else 100, screenRes = false,
            frameCap = 60, frameInterp = false,
            presentEffect = if (useRenut) "sgsr_hq" else "fsr", msaa2x = true, anisotropic = 5,
            fxBloom = true, fxDof = true, fxFxaa = true, rimLight = 1.0,
            renutPsFp16 = true,
        )
        GpuPreset.ULTRA -> copy(
            resolutionScale = 1, resolutionPercent = if (useRenut) PERCENT_1080 else 100, screenRes = false,
            frameCap = 60, frameInterp = false,
            presentEffect = if (useRenut) "sgsr_hq" else "cas", msaa2x = true, anisotropic = 5,
            fxBloom = true, fxDof = true, fxFxaa = true, rimLight = 1.0,
            renutPsFp16 = true,
        )
    }

    fun matchingQuickPreset(): GpuPreset? = GpuPreset.entries.firstOrNull { p ->
        val ref = withQuickPreset(p)
        resolutionScale == ref.resolutionScale &&
            effectivePercent == ref.effectivePercent &&
            screenRes == ref.screenRes &&
            frameCap == ref.frameCap &&
            fxBloom == ref.fxBloom &&
            fxDof == ref.fxDof &&
            fxFxaa == ref.fxFxaa
    }

    fun withResolution(choice: Pair<Int, Int>): GameConfig =
        if (choice.second == SCREEN_PERCENT) copy(resolutionScale = 1, resolutionPercent = 100, screenRes = true)
        else copy(
            resolutionScale = choice.first.coerceIn(1, MAX_RESOLUTION_SCALE),
            resolutionPercent = if (choice.first > 1) 100 else choice.second,
            screenRes = false,
        )

    companion object {
        /** Abaixo de 720p: 75% (960x540) e 50% (640x360). */
        val PERCENTS = listOf(50, 75, 100)
        /** 900p (0.9): 5/4 x 720p (1600x900), so no Renut. Gravado como sa2_render_height_handheld = 900. */
        const val PERCENT_900 = 125
        /** 1080p: 3/2 x 720p (1920x1080), so no Renut. Gravado como sa2_render_height_handheld = 1080. */
        const val PERCENT_1080 = 150
        /** A "Tela" na lista de resolucoes (resolutionChoice = 1 to SCREEN_PERCENT). */
        const val SCREEN_PERCENT = 0
        val EFFECTS = listOf("bilinear", "cas", "fsr", "sgsr", "sgsr_hq")
        val SGSR_EFFECTS = setOf("sgsr", "sgsr_hq")
        val FSR_RENDER = listOf("native", "quality", "balanced", "performance", "ultra_performance")
        val FXAA = listOf("none", "fxaa", "fxaa_extreme")
        val ZEROFG_MODES = listOf("off", "reallyzero", "zero")
        val ZEROFG_ACTIVE = setOf("reallyzero", "zero")
        val ZEROFG_HEIGHTS = listOf(540, 720, 900, 1080)
        const val MAX_RESOLUTION_SCALE = 3
        val RENDERERS = listOf("auto", "renut", "xenos")

        fun load(file: File = AppPaths.userToml): GameConfig {
            val m = try {
                TomlLite.read(file)
            } catch (e: TomlLite.ParseError) {
                emptyMap()
            }
            val d = GameConfig()
            fun str(k: String, def: String) = (m[k] as? TomlLite.Value.Str)?.v ?: def
            fun bool(k: String, def: Boolean) = (m[k] as? TomlLite.Value.Bool)?.v ?: def
            fun int(k: String, def: Int) = when (val v = m[k]) {
                is TomlLite.Value.Num -> v.v.toInt()
                is TomlLite.Value.Dbl -> v.v.toInt()
                else -> def
            }
            fun dbl(k: String, def: Double) = when (val v = m[k]) {
                is TomlLite.Value.Num -> v.v.toDouble()
                is TomlLite.Value.Dbl -> v.v
                else -> def
            }
            val renutH = int("sa2_render_height_handheld", 720)
            val isScreen = str("swordman_resolution_choice", "") == "screen"
            val scale = int("dbz3_resolution_scale", d.resolutionScale).coerceIn(1, MAX_RESOLUTION_SCALE)
            val loadedPct = int("draw_resolution_percent", d.resolutionPercent).let { if (it in PERCENTS) it else 100 }.let {
                if (it == 100 && scale == 1 && !isScreen) {
                    when (renutH) {
                        900 -> PERCENT_900
                        1080 -> PERCENT_1080
                        else -> it
                    }
                } else it
            }
            val loadedPtBr = bool("df_ptbr_translation", str("dbz3_ui_language", "") == "pt")
            return GameConfig(
                resolutionScale = scale,
                resolutionPercent = loadedPct,
                screenRes = isScreen,
                presentEffect = str("dbz3_present_effect", d.presentEffect).let { if (it in EFFECTS) it else "bilinear" },
                fsrRender = str("dbz3_fsr_render", d.fsrRender).let { if (it in FSR_RENDER) it else "native" },
                fsrSharpness = dbl("dbz3_fsr_sharpness", d.fsrSharpness),
                casSharpness = dbl("dbz3_cas_sharpness", d.casSharpness),
                sgsrSharpness = dbl("swordman_renut_sgsr_sharpness", d.sgsrSharpness).coerceIn(0.0, 2.0),
                fxaa = str("dbz3_fxaa", d.fxaa).let { if (it in FXAA) it else "none" },
                msaa2x = bool("dbz3_native_2x_msaa", d.msaa2x),
                anisotropic = int("dbz3_anisotropic", d.anisotropic),
                rimLight = dbl("dbz3_hd_rim_light", d.rimLight),
                dither = bool("dbz3_present_dither", d.dither),
                frameCap = int("dbz3_frame_cap", d.frameCap).let { if (it in 1..30) 30 else 60 },
                frameInterp = bool("dbz3_frame_interpolation", d.frameInterp),
                zeroFgMode = str("swordman_zerofg_mode", d.zeroFgMode).let { if (it in ZEROFG_MODES) it else "off" },
                zeroFgMaxHeight = int("swordman_zerofg_max_height", d.zeroFgMaxHeight).let { if (it in ZEROFG_HEIGHTS) it else 720 },
                zeroFgForce = bool("swordman_zerofg_force", d.zeroFgForce),
                showFps = bool("dbz3_show_fps", d.showFps),
                letterbox = bool("present_letterbox", d.letterbox),
                widescreen = bool("dbz3_widescreen", d.widescreen),
                gameLanguage = int("dbz3_language", d.gameLanguage),
                ptBrTranslation = loadedPtBr,
                tagTeam = bool("dbz3_tag_team_enabled", d.tagTeam),
                online = false,
                formSelect = bool("dbz3_form_select_enabled", d.formSelect),
                hub = bool("dbz3_hub_enabled", d.hub),
                tutorials = bool("dbz3_tutoriales", d.tutorials),
                texturePacksOn = bool("dbz3_texture_packs_on", d.texturePacksOn),
                masterVolume = dbl("dbz3_master_volume", d.masterVolume),
                mute = bool("dbz3_mute", d.mute),
                deadzone = dbl("dbz3_deadzone", d.deadzone),
                rumble = bool("dbz3_rumble", d.rumble),
                unlockAllCharacters = bool("dbz3_unlock_all_characters", d.unlockAllCharacters),
                verboseLog = str("log_level", "info").let { it == "debug" || it == "trace" },
                perfLogging = bool("dbz3_perf_logging", d.perfLogging),
                directResolve = if (int("dbz3_direct_resolve_texture", d.directResolve) == 0) 0 else 1,
                directResolveFast = bool("dbz3_direct_resolve_skip_memory", d.directResolveFast),
                rtDirect = bool("dbz3_rt_direct", d.rtDirect),
                specShaders = bool("dbz3_spec_texture_signs", d.specShaders),
                fxBloom = bool("dbz3_fx_bloom", d.fxBloom),
                fxDof = bool("dbz3_fx_dof", d.fxDof),
                fxFxaa = bool("dbz3_fx_fxaa", d.fxFxaa),
                renutPsFp16 = bool("swordman_renut_ps_fp16", d.renutPsFp16),
                renderer = str("swordman_renderer_choice", d.renderer).let { if (it in RENDERERS) it else "auto" },
                renutCores = int("swordman_renut_cores", d.renutCores).coerceIn(0, 2),
            )
        }

        fun save(config: GameConfig, file: File = AppPaths.userToml) {
            TomlLite.merge(file, config.toToml())
        }
    }
}

object RenutCrash {
    private val pending get() = File(AppPaths.appDir, "renut_run.pending")
    private val count get() = File(AppPaths.appDir, "renut_crashes.txt")

    fun consecutive(): Int = try {
        count.takeIf { it.isFile }?.readText()?.trim()?.toIntOrNull() ?: 0
    } catch (_: Exception) {
        0
    }

    fun check(): Pair<Int, Game> = try {
        if (!pending.exists()) 0 to Game.B3 else {
            val game = Game.byId(pending.readText().trim())
            pending.delete()
            val n = consecutive() + 1
            count.writeText("$n\n")
            n to game
        }
    } catch (_: Exception) {
        0 to Game.B3
    }

    fun missing(): String = try {
        val lines = File(AppPaths.appDir, "renut_support.txt").takeIf { it.isFile }?.readLines().orEmpty()
        if (lines.firstOrNull()?.trim() == "no") lines.getOrNull(1)?.trim().orEmpty() else ""
    } catch (_: Exception) {
        ""
    }
}

object ScreenFit {
    fun height(letterbox: Boolean): Int {
        val m = android.content.res.Resources.getSystem().displayMetrics
        val w = maxOf(m.widthPixels, m.heightPixels)
        val h = minOf(m.widthPixels, m.heightPixels)
        val fit = if (letterbox) minOf(h, w * 9 / 16) else h
        return (fit and 1.inv()).coerceIn(360, 2160)
    }

    private fun nearest(heights: IntArray, fit: Int): Int =
        heights.minByOrNull { kotlin.math.abs(it - fit) * 2 + (if (it > fit) 1 else 0) } ?: 720

    fun renutHeight(letterbox: Boolean): Int = nearest(intArrayOf(360, 480, 540, 720), height(letterbox))

    fun xeniaPercent(letterbox: Boolean): Int = nearest(intArrayOf(360, 540, 720), height(letterbox)) * 100 / 720

    fun small(): Boolean = height(true) < 540
}
