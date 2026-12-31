// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under GPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonfury.drivers

import android.content.Context
import android.net.Uri
import android.os.Build
import com.dfdx047.dragonfury.data.AppPaths
import com.dfdx047.dragonfury.data.Http
import org.json.JSONArray
import org.json.JSONObject
import java.io.File
import java.util.zip.ZipInputStream

/** Familia de driver Vulkan suportada no Android. */
enum class DriverFamily { TURNIP, PANVK, RADV }

/**
 * Drivers Vulkan alternativos (Mesa Turnip para Adreno, PanVK para Mali, RADV para Xclipse)
 * no formato AdrenoTools (.zip com meta.json e .so). O GameActivity carrega a .so ativa em
 * <appDir>/driver/; sem nada la usa o driver do sistema.
 */
data class DriverSource(
    val owner: String,
    val repo: String,
    val label: String,
    val family: DriverFamily,
) {
    val apiUrl get() = "https://api.github.com/repos/$owner/$repo/releases?per_page=20"
    val pageUrl get() = "https://github.com/$owner/$repo/releases"
}

data class DriverAsset(val name: String, val url: String, val size: Long)
data class DriverRelease(val source: DriverSource, val tag: String, val title: String, val date: String, val assets: List<DriverAsset>)

data class InstalledDriver(
    val dir: File,
    val name: String,
    val description: String,
    val version: String,
    val author: String,
    val library: File,
)

/** Resultado do ultimo arranque do jogo com um driver alternativo (escrito pelo runtime). */
data class DriverStatus(val ok: Boolean, val driver: String, val detail: String)

class DriverException(val reason: Reason, detail: String = "") : Exception(detail) {
    enum class Reason { NO_LIBRARY, NOT_ZIP, IO, NETWORK }
}

object DriverRepository {
    val SOURCES = listOf(
        // Turnip (Qualcomm Adreno)
        DriverSource("MrPurple666", "purple-turnip", "Mr. Purple — Purple Turnip", DriverFamily.TURNIP),
        DriverSource("StevenMXZ", "Adreno-Tools-Drivers", "StevenMXZ — AdrenoTools Turnip", DriverFamily.TURNIP),
        DriverSource("K11MCH1", "AdrenoToolsDrivers", "K11MCH1 — AdrenoTools Drivers", DriverFamily.TURNIP),
        DriverSource("whitebelyash", "freedreno_turnip-CI", "whitebelyash — Turnip CI", DriverFamily.TURNIP),
        // PanVK (ARM Mali)
        DriverSource("JimVulkan", "mali-panvk", "JimVulkan — Mali PanVK", DriverFamily.PANVK),
        DriverSource("FristOneRR", "FristOneRR-Panvk-Driver", "FristOneRR — PanVK Driver", DriverFamily.PANVK),
        DriverSource("zenithblue-oss", "panvk-kbase-android", "zenithblue — PanVK Kbase", DriverFamily.PANVK),
        // RADV (Samsung Xclipse)
        DriverSource("JimVulkan", "radv-xclipse", "JimVulkan — RADV Xclipse", DriverFamily.RADV),
    )

    fun sourcesFor(family: DriverFamily): List<DriverSource> = SOURCES.filter { it.family == family }

    fun detectedFamily(): DriverFamily = when (gpuProfile().vendor) {
        GpuVendor.MALI -> DriverFamily.PANVK
        GpuVendor.XCLIPSE -> DriverFamily.RADV
        else -> DriverFamily.TURNIP
    }

    fun defaultSource(): DriverSource =
        sourcesFor(detectedFamily()).firstOrNull() ?: SOURCES.first()

    /** Perfil completo da GPU (Mali, Adreno, Xclipse + tier). */
    fun gpuProfile(forceRefresh: Boolean = false): GpuProfile = GpuDetector.detect(forceRefresh)

    fun isAdreno(): Boolean = gpuProfile().vendor == GpuVendor.ADRENO
    fun isMali(): Boolean = gpuProfile().vendor == GpuVendor.MALI
    fun isXclipse(): Boolean = gpuProfile().vendor == GpuVendor.XCLIPSE

    fun socName(): String =
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) "${Build.SOC_MANUFACTURER} ${Build.SOC_MODEL}" else Build.HARDWARE

    private fun isAndroidDriverAsset(name: String): Boolean {
        val low = name.lowercase()
        if (!low.endsWith(".zip") && !low.endsWith(".so")) return false
        // Ignora pacotes de desktop Linux (glibc/wayland/x86_64) incompativeis com Android Bionic.
        if ("glibc" in low || "wayland" in low || "x86_64" in low || "amd64" in low || "win32" in low || "win64" in low) {
            return false
        }
        return true
    }

    fun fetchReleases(source: DriverSource): List<DriverRelease> {
        val json = try {
            JSONArray(Http.getText(source.apiUrl))
        } catch (e: Exception) {
            throw DriverException(DriverException.Reason.NETWORK, e.message ?: "")
        }
        val out = ArrayList<DriverRelease>()
        for (i in 0 until json.length()) {
            val r = json.getJSONObject(i)
            val assets = r.optJSONArray("assets") ?: JSONArray()
            val list = (0 until assets.length()).map { assets.getJSONObject(it) }
                .filter { a -> isAndroidDriverAsset(a.optString("name")) }
                .map { DriverAsset(it.optString("name"), it.optString("browser_download_url"), it.optLong("size")) }
            if (list.isEmpty()) continue
            out += DriverRelease(
                source,
                r.optString("tag_name"),
                r.optString("name").ifBlank { r.optString("tag_name") },
                r.optString("published_at").take(10),
                list,
            )
        }
        return out
    }

    fun download(asset: DriverAsset, onProgress: (Long, Long) -> Unit): InstalledDriver {
        val tmp = File(AppPaths.cacheDir, "drivers/${asset.name}")
        try {
            Http.download(asset.url, tmp, onProgress)
        } catch (e: Exception) {
            throw DriverException(DriverException.Reason.NETWORK, e.message ?: "")
        }
        try {
            return installFile(tmp, asset.name)
        } finally {
            tmp.delete()
        }
    }

    fun importUri(context: Context, uri: Uri, displayName: String): InstalledDriver {
        val tmp = File(AppPaths.cacheDir, "drivers/import_${System.currentTimeMillis()}_$displayName")
        tmp.parentFile?.mkdirs()
        try {
            context.contentResolver.openInputStream(uri)?.use { input -> tmp.outputStream().use { input.copyTo(it) } }
                ?: throw DriverException(DriverException.Reason.IO, displayName)
            return installFile(tmp, displayName)
        } finally {
            tmp.delete()
        }
    }

    /** Instala um .zip do AdrenoTools ou uma .so solta em drivers/<nome>/. */
    private fun installFile(file: File, displayName: String): InstalledDriver {
        val baseName = displayName.substringBeforeLast('.').replace(Regex("""[\\/:*?"<>|]"""), "_")
        val dest = uniqueDir(baseName)
        dest.mkdirs()
        try {
            if (displayName.endsWith(".so")) {
                file.copyTo(File(dest, displayName), overwrite = true)
                File(dest, "meta.json").writeText(
                    JSONObject().put("name", baseName).put("libraryName", displayName).toString(2),
                )
            } else {
                var entries = 0
                ZipInputStream(file.inputStream().buffered()).use { zip ->
                    while (true) {
                        val e = zip.nextEntry ?: break
                        if (e.isDirectory) continue
                        val name = e.name.substringAfterLast('/')
                        if (name.isEmpty() || name.startsWith(".")) continue
                        File(dest, name).outputStream().use { zip.copyTo(it) }
                        entries++
                    }
                }
                if (entries == 0) throw DriverException(DriverException.Reason.NOT_ZIP, displayName)
            }
            return readInstalled(dest) ?: throw DriverException(DriverException.Reason.NO_LIBRARY, displayName)
        } catch (e: DriverException) {
            dest.deleteRecursively()
            throw e
        } catch (e: java.util.zip.ZipException) {
            dest.deleteRecursively()
            throw DriverException(DriverException.Reason.NOT_ZIP, displayName)
        } catch (e: Exception) {
            dest.deleteRecursively()
            throw DriverException(DriverException.Reason.IO, e.message ?: "")
        }
    }

    private fun uniqueDir(base: String): File {
        var d = File(AppPaths.driversDir, base)
        var i = 2
        while (d.exists()) d = File(AppPaths.driversDir, "${base}_${i++}")
        return d
    }

    private fun readInstalled(dir: File): InstalledDriver? {
        val meta = File(dir, "meta.json").takeIf { it.isFile }?.let {
            try { JSONObject(it.readText()) } catch (e: Exception) { null }
        }
        val libName = meta?.optString("libraryName").orEmpty()
        val lib = File(dir, libName).takeIf { libName.isNotEmpty() && it.isFile }
            ?: dir.listFiles()?.firstOrNull { it.name.endsWith(".so") }
            ?: return null
        return InstalledDriver(
            dir = dir,
            name = meta?.optString("name").orEmpty().ifBlank { dir.name },
            description = meta?.optString("description").orEmpty(),
            version = meta?.optString("driverVersion").orEmpty(),
            author = meta?.optString("author").orEmpty(),
            library = lib,
        )
    }

    fun installed(): List<InstalledDriver> =
        AppPaths.driversDir.listFiles()?.filter { it.isDirectory }?.mapNotNull(::readInstalled)?.sortedBy { it.name }.orEmpty()

    fun activeDir(): String? {
        val so = AppPaths.activeDriverDir.listFiles()?.firstOrNull { it.name.endsWith(".so") } ?: return null
        val src = File(AppPaths.activeDriverDir, ".source")
        return if (src.isFile) src.readText().trim() else so.name
    }

    fun activate(driver: InstalledDriver) {
        val dir = AppPaths.activeDriverDir
        dir.deleteRecursively()
        dir.mkdirs()
        driver.dir.listFiles()?.filter { it.isFile && it.name.endsWith(".so") }?.forEach {
            it.copyTo(File(dir, it.name), overwrite = true)
        }
        if (!File(dir, driver.library.name).isFile) {
            driver.library.copyTo(File(dir, driver.library.name), overwrite = true)
        }
        File(dir, ".library").writeText(driver.library.name)
        File(dir, ".source").writeText(driver.dir.name)
        statusFile.delete()
    }

    private val statusFile get() = File(AppPaths.logsDir, "vulkan_driver_status.txt")

    fun lastStatus(): DriverStatus? {
        val lines = statusFile.takeIf { it.isFile }?.readLines() ?: return null
        if (lines.size < 2) return null
        return DriverStatus(lines[0].trim() == "ok", lines[1].trim(), lines.getOrNull(2)?.trim().orEmpty())
    }

    fun activeLibraryName(): String? {
        val lib = File(AppPaths.activeDriverDir, ".library")
        if (lib.isFile) return lib.readText().trim()
        return AppPaths.activeDriverDir.listFiles()?.firstOrNull { it.name.endsWith(".so") }?.name
    }

    fun deactivate() {
        AppPaths.activeDriverDir.deleteRecursively()
        statusFile.delete()
    }

    fun delete(driver: InstalledDriver) {
        if (activeDir() == driver.dir.name) deactivate()
        driver.dir.deleteRecursively()
    }
}
