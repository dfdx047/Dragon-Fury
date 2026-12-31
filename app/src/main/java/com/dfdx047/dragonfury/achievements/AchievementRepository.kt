// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under GPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonfury.achievements

import android.content.Context
import com.dfdx047.dragonfury.data.AppPaths
import com.dfdx047.dragonfury.data.Game
import com.dfdx047.dragonfury.data.GameLib
import org.json.JSONArray
import org.json.JSONObject
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.nio.charset.StandardCharsets
import java.text.DateFormat
import java.util.Date
import java.util.Locale

enum class AchievementTier {
    BRONZE, SILVER, GOLD, PLATINUM;

    companion object {
        fun of(gamerscore: Int, platinum: Boolean = false): AchievementTier = when {
            platinum -> PLATINUM
            gamerscore >= 40 -> GOLD
            gamerscore >= 20 -> SILVER
            else -> BRONZE
        }
    }
}

data class AchievementEntry(
    val id: Int,
    val label: String,
    val description: String,
    val imageId: Int,
    val gamerscore: Int,
    val flags: Int,
    val unlocked: Boolean,
    val unlockedAtMs: Long,
    val iconFile: File?,
) {
    val tier: AchievementTier get() = AchievementTier.of(gamerscore)
    val isSecret: Boolean get() = (flags and 0x08) == 0

    fun formattedDate(): String? {
        if (!unlocked || unlockedAtMs <= 0L) return null
        return try {
            DateFormat.getDateTimeInstance(DateFormat.SHORT, DateFormat.SHORT, Locale.getDefault())
                .format(Date(unlockedAtMs))
        } catch (_: Exception) {
            null
        }
    }
}

data class AchievementSummary(
    val entries: List<AchievementEntry>,
    val gameInstalled: Boolean,
) {
    val totalCount: Int get() = entries.size
    val unlockedCount: Int get() = entries.count { it.unlocked }
    val totalGamerscore: Int get() = entries.sumOf { it.gamerscore }
    val unlockedGamerscore: Int get() = entries.filter { it.unlocked }.sumOf { it.gamerscore }
    val percent: Int get() = if (totalCount == 0) 0 else (unlockedCount * 100) / totalCount
    val progress: Float get() = if (totalCount == 0) 0f else unlockedCount.toFloat() / totalCount.toFloat()
    val bronzeUnlocked: Int get() = entries.count { it.unlocked && it.tier == AchievementTier.BRONZE }
    val silverUnlocked: Int get() = entries.count { it.unlocked && it.tier == AchievementTier.SILVER }
    val goldUnlocked: Int get() = entries.count { it.unlocked && it.tier == AchievementTier.GOLD }
}

data class AchievementToastEvent(
    val id: Int,
    val label: String,
    val description: String,
    val imageId: Int,
    val gamerscore: Int,
    val unlockedCount: Int,
    val totalCount: Int,
    val platinum: Boolean,
    val iconFile: File?,
) {
    val tier: AchievementTier get() = AchievementTier.of(gamerscore, platinum)

    companion object {
        fun fromJson(raw: String): AchievementToastEvent? = try {
            val j = JSONObject(raw)
            val imgId = j.optInt("imageId", 0)
            val icon = AchievementRepository.iconFile(imgId).takeIf { imgId > 0 && it.isFile }
            AchievementToastEvent(
                id = j.optInt("id", 0),
                label = j.optString("label", "").trim(),
                description = j.optString("description", "").trim(),
                imageId = imgId,
                gamerscore = j.optInt("gamerscore", 0),
                unlockedCount = j.optInt("unlockedCount", 0),
                totalCount = j.optInt("totalCount", 0),
                platinum = j.optBoolean("platinum", false),
                iconFile = icon,
            )
        } catch (_: Exception) {
            null
        }
    }
}

/**
 * Conquistas Xbox 360 -> Android para Budokai HD Collection (Title ID 4E4D0856).
 * Extrai o catalogo e os icones PNG diretamente do XDBF dentro de yae3_xenon.xex / yae1_xenon.xex
 * do jogador e le os desbloqueios persistidos pelo ReXGlue em user_data/dbz3 e user_data/dbz1.
 */
object AchievementRepository {
    private const val TITLE_ID_HEX = "4E4D0856"
    private const val FILETIME_EPOCH_DELTA = 116_444_736_000_000_000L

    private const val XDBF_SECTION_METADATA = 1
    private const val XDBF_SECTION_IMAGE = 2
    private const val XDBF_SECTION_STRING = 3
    private const val XDBF_ID_XACH = 0x58414348L
    private const val XLANG_ENGLISH = 1L
    private const val XLANG_SPANISH = 5L

    private val iconsDir: File get() = File(AppPaths.cacheDir, "achievement_icons")
    private val catalogCacheFile: File get() = File(AppPaths.cacheDir, "achievements_catalog_v1.json")

    fun iconFile(imageId: Int): File = File(iconsDir, "$imageId.png")

    fun filetimeToEpochMs(filetime: Long): Long {
        if (filetime <= FILETIME_EPOCH_DELTA) return 0L
        return (filetime - FILETIME_EPOCH_DELTA) / 10_000L
    }

    private data class CatalogItem(
        val id: Int,
        val labelEn: String,
        val descEn: String,
        val labelEs: String,
        val descEs: String,
        val imageId: Int,
        val gamerscore: Int,
        val flags: Int,
    )

    private fun cleanText(s: String): String =
        s.replace("\r\n", " ").replace('\n', ' ').replace('\r', ' ').replace(Regex("\\s+"), " ").trim()

    private fun sanitizeDescription(desc: String, unachieved: String): String {
        val d = cleanText(desc)
        if (d.isNotEmpty() && !d.equals("<Translated text>", ignoreCase = true)) return d
        val u = cleanText(unachieved)
        if (u.isNotEmpty() && !u.equals("<Translated text>", ignoreCase = true)) return u
        return ""
    }

    /** Encontra o executavel instalado do jogo atual, ou cai no outro jogo da colecao (mesmo Title ID 4E4D0856). */
    private fun findXex(): File? {
        val current = AppPaths.xexFile
        if (current.isFile) return current
        val b3 = AppPaths.xexFile(Game.B3)
        if (b3.isFile) return b3
        val b1 = AppPaths.xexFile(Game.B1)
        if (b1.isFile) return b1
        return null
    }

    fun load(context: Context, language: String = Locale.getDefault().language): AchievementSummary {
        val xex = findXex() ?: return AchievementSummary(emptyList(), gameInstalled = false)
        val catalog = loadOrExtractCatalog(context, xex)
        val unlocks = readUnlockedFromDisk()
        val useEs = language.equals("es", ignoreCase = true)
        val entries = catalog.map { c ->
            val ft = unlocks[c.id]
            val unlocked = ft != null
            val icon = iconFile(c.imageId).takeIf { c.imageId > 0 && it.isFile }
            AchievementEntry(
                id = c.id,
                label = if (useEs && c.labelEs.isNotEmpty()) c.labelEs else c.labelEn,
                description = if (useEs && c.descEs.isNotEmpty()) c.descEs else c.descEn,
                imageId = c.imageId,
                gamerscore = c.gamerscore,
                flags = c.flags,
                unlocked = unlocked,
                unlockedAtMs = if (ft != null) filetimeToEpochMs(ft) else 0L,
                iconFile = icon,
            )
        }.sortedWith(
            compareByDescending<AchievementEntry> { it.unlocked }
                .thenByDescending { it.unlockedAtMs }
                .thenBy { it.id },
        )
        return AchievementSummary(entries, gameInstalled = true)
    }

    fun loadLive(context: Context, snapshotJson: String?, language: String = Locale.getDefault().language): AchievementSummary {
        if (snapshotJson.isNullOrBlank()) return load(context, language)
        return try {
            val xex = findXex()
            val catalogById = if (xex != null) loadOrExtractCatalog(context, xex).associateBy { it.id } else emptyMap()
            val useEs = language.equals("es", ignoreCase = true)
            val arr = JSONArray(snapshotJson)
            val entries = ArrayList<AchievementEntry>(arr.length())
            for (i in 0 until arr.length()) {
                val o = arr.getJSONObject(i)
                val id = o.optInt("id", 0)
                if (id == 0) continue
                val cat = catalogById[id]
                val imgId = o.optInt("imageId", cat?.imageId ?: 0)
                val unlocked = o.optBoolean("unlocked", false)
                val ft = o.optLong("filetime", 0L)
                val label = if (useEs && !cat?.labelEs.isNullOrEmpty()) {
                    cat!!.labelEs
                } else {
                    cleanText(o.optString("label", "")).ifEmpty { cat?.labelEn.orEmpty() }
                }
                val desc = if (useEs && !cat?.descEs.isNullOrEmpty()) {
                    cat!!.descEs
                } else {
                    sanitizeDescription(o.optString("description", ""), o.optString("unachieved", ""))
                        .ifEmpty { cat?.descEn.orEmpty() }
                }
                entries += AchievementEntry(
                    id = id,
                    label = label,
                    description = desc,
                    imageId = imgId,
                    gamerscore = o.optInt("gamerscore", cat?.gamerscore ?: 0),
                    flags = o.optInt("flags", cat?.flags ?: 0),
                    unlocked = unlocked,
                    unlockedAtMs = if (unlocked) filetimeToEpochMs(ft) else 0L,
                    iconFile = iconFile(imgId).takeIf { imgId > 0 && it.isFile },
                )
            }
            val sorted = entries.sortedWith(
                compareByDescending<AchievementEntry> { it.unlocked }
                    .thenByDescending { it.unlockedAtMs }
                    .thenBy { it.id },
            )
            AchievementSummary(sorted, gameInstalled = true)
        } catch (_: Exception) {
            load(context, language)
        }
    }

    fun ensureIconsExtracted(context: Context) {
        findXex()?.let { loadOrExtractCatalog(context, it) }
    }

    private fun loadOrExtractCatalog(context: Context, xex: File): List<CatalogItem> {
        val sig = "${xex.name}:${xex.length()}:${xex.lastModified()}"
        readCachedCatalog(sig)?.let { cached ->
            if (cached.isNotEmpty() && iconsDir.isDirectory && (iconsDir.listFiles()?.size ?: 0) >= 5) {
                return cached
            }
        }
        val xdbfBytes = GameLib.extractXdbf(context, xex) ?: return readCachedCatalog(null).orEmpty()
        val parsed = parseXdbfAndSaveIcons(xdbfBytes)
        if (parsed.isNotEmpty()) {
            writeCachedCatalog(sig, parsed)
        }
        return parsed
    }

    private fun readCachedCatalog(expectedSig: String?): List<CatalogItem>? {
        val f = catalogCacheFile
        if (!f.isFile) return null
        return try {
            val root = JSONObject(f.readText())
            if (expectedSig != null && root.optString("sig") != expectedSig) return null
            val arr = root.optJSONArray("items") ?: return null
            val out = ArrayList<CatalogItem>(arr.length())
            for (i in 0 until arr.length()) {
                val o = arr.getJSONObject(i)
                out += CatalogItem(
                    id = o.getInt("id"),
                    labelEn = o.optString("labelEn", ""),
                    descEn = o.optString("descEn", ""),
                    labelEs = o.optString("labelEs", ""),
                    descEs = o.optString("descEs", ""),
                    imageId = o.optInt("imageId", 0),
                    gamerscore = o.optInt("gamerscore", 0),
                    flags = o.optInt("flags", 0),
                )
            }
            out
        } catch (_: Exception) {
            null
        }
    }

    private fun writeCachedCatalog(sig: String, items: List<CatalogItem>) {
        try {
            catalogCacheFile.parentFile?.mkdirs()
            val arr = JSONArray()
            for (c in items) {
                arr.put(
                    JSONObject()
                        .put("id", c.id)
                        .put("labelEn", c.labelEn)
                        .put("descEn", c.descEn)
                        .put("labelEs", c.labelEs)
                        .put("descEs", c.descEs)
                        .put("imageId", c.imageId)
                        .put("gamerscore", c.gamerscore)
                        .put("flags", c.flags),
                )
            }
            val root = JSONObject().put("sig", sig).put("items", arr)
            catalogCacheFile.writeText(root.toString())
        } catch (_: Exception) {
        }
    }

    private fun parseXdbfAndSaveIcons(xdbf: ByteArray): List<CatalogItem> {
        if (xdbf.size < 24) return emptyList()
        if (xdbf[0] != 'X'.code.toByte() || xdbf[1] != 'D'.code.toByte() ||
            xdbf[2] != 'B'.code.toByte() || xdbf[3] != 'F'.code.toByte()
        ) {
            return emptyList()
        }
        val bb = ByteBuffer.wrap(xdbf).order(ByteOrder.BIG_ENDIAN)
        val entryCount = bb.getInt(8)
        val entryUsed = bb.getInt(12)
        val freeCount = bb.getInt(16)
        val contentOffset = 24 + entryCount * 18 + freeCount * 8
        if (contentOffset < 24 || contentOffset >= xdbf.size) return emptyList()

        data class Entry(val section: Int, val id: Long, val offset: Int, val size: Int)
        val entries = ArrayList<Entry>(entryUsed.coerceAtMost(2048))
        for (i in 0 until entryUsed) {
            val pos = 24 + i * 18
            if (pos + 18 > xdbf.size) break
            val sec = bb.getShort(pos).toInt() and 0xFFFF
            val id = bb.getLong(pos + 2)
            val off = bb.getInt(pos + 10)
            val sz = bb.getInt(pos + 14)
            if (off >= 0 && sz > 0 && contentOffset + off + sz <= xdbf.size) {
                entries += Entry(sec, id, off, sz)
            }
        }

        val dir = iconsDir.apply { mkdirs() }
        for (e in entries) {
            if (e.section != XDBF_SECTION_IMAGE || e.size < 8) continue
            val start = contentOffset + e.offset
            if (xdbf[start] == 0x89.toByte() && xdbf[start + 1] == 0x50.toByte() &&
                xdbf[start + 2] == 0x4E.toByte() && xdbf[start + 3] == 0x47.toByte()
            ) {
                val out = File(dir, "${e.id}.png")
                if (!out.isFile || out.length() != e.size.toLong()) {
                    try {
                        out.outputStream().use { it.write(xdbf, start, e.size) }
                    } catch (_: Exception) {
                    }
                }
            }
        }

        fun parseStringTable(langId: Long): Map<Int, String> {
            val e = entries.firstOrNull { it.section == XDBF_SECTION_STRING && it.id == langId } ?: return emptyMap()
            val start = contentOffset + e.offset
            if (e.size < 14) return emptyMap()
            val count = bb.getShort(start + 12).toInt() and 0xFFFF
            var p = start + 14
            val end = start + e.size
            val map = HashMap<Int, String>(count)
            for (i in 0 until count) {
                if (p + 4 > end) break
                val sid = bb.getShort(p).toInt() and 0xFFFF
                val slen = bb.getShort(p + 2).toInt() and 0xFFFF
                p += 4
                if (p + slen > end) break
                map[sid] = String(xdbf, p, slen, StandardCharsets.UTF_8)
                p += slen
            }
            return map
        }

        val enStrings = parseStringTable(XLANG_ENGLISH)
        val esStrings = parseStringTable(XLANG_SPANISH)

        val xach = entries.firstOrNull { it.section == XDBF_SECTION_METADATA && it.id == XDBF_ID_XACH }
            ?: return emptyList()
        val xStart = contentOffset + xach.offset
        if (xach.size < 14) return emptyList()
        val achCount = bb.getShort(xStart + 12).toInt() and 0xFFFF
        val items = ArrayList<CatalogItem>(achCount)
        for (i in 0 until achCount) {
            val p = xStart + 14 + i * 36
            if (p + 36 > xStart + xach.size) break
            val id = bb.getShort(p).toInt() and 0xFFFF
            val labelId = bb.getShort(p + 2).toInt() and 0xFFFF
            val descId = bb.getShort(p + 4).toInt() and 0xFFFF
            val unachId = bb.getShort(p + 6).toInt() and 0xFFFF
            val imageId = bb.getInt(p + 8)
            val gamerscore = bb.getShort(p + 12).toInt() and 0xFFFF
            val flags = bb.getInt(p + 16)
            if (id == 0) continue
            val labelEn = cleanText(enStrings[labelId].orEmpty()).ifEmpty { "#$id" }
            val descEn = sanitizeDescription(enStrings[descId].orEmpty(), enStrings[unachId].orEmpty())
            val labelEs = cleanText(esStrings[labelId].orEmpty())
            val descEs = sanitizeDescription(esStrings[descId].orEmpty(), esStrings[unachId].orEmpty())
            items += CatalogItem(id, labelEn, descEn, labelEs, descEs, imageId, gamerscore, flags)
        }
        return items
    }

    /**
     * Le os desbloqueios persistidos pelo ReXGlue em:
     *   <appDir>/user_data/dbz3/achievements/[<XUID>/]4E4D0856.toml
     *   <appDir>/user_data/dbz1/achievements/[<XUID>/]4E4D0856.toml
     *   <appDir>/user_data/achievements/[<XUID>/]4E4D0856.toml
     * Como os dois jogos da HD Collection compartilham o mesmo Title ID (4E4D0856) e a mesma lista
     * de 43 conquistas, mesclamos o progresso dos dois jogos.
     */
    fun readUnlockedFromDisk(): Map<Int, Long> {
        val roots = listOf(
            File(AppPaths.appDir, "user_data/dbz3/achievements"),
            File(AppPaths.appDir, "user_data/dbz1/achievements"),
            File(AppPaths.appDir, "user_data/achievements"),
        )
        val out = HashMap<Int, Long>()
        for (root in roots) {
            if (!root.isDirectory) continue
            root.listFiles()?.forEach { child ->
                if (child.isDirectory) {
                    val f = File(child, "$TITLE_ID_HEX.toml")
                    if (f.isFile) parseUnlockToml(f, out)
                } else if (child.isFile && child.name.equals("$TITLE_ID_HEX.toml", ignoreCase = true)) {
                    parseUnlockToml(child, out)
                }
            }
        }
        return out
    }

    private fun parseUnlockToml(file: File, out: MutableMap<Int, Long>) {
        try {
            val sectionRegex = Regex("""^\[unlocked\.(\d+)]$""")
            val filetimeRegex = Regex("""^filetime\s*=\s*(\d+)$""")
            val legacyArrayRegex = Regex("""^unlocked\s*=\s*\[(.*)]$""")
            var currentId: Int? = null
            for (raw in file.readLines()) {
                val line = raw.substringBefore('#').trim()
                if (line.isEmpty()) continue
                val secMatch = sectionRegex.matchEntire(line)
                if (secMatch != null) {
                    currentId = secMatch.groupValues[1].toIntOrNull()
                    if (currentId != null && !out.containsKey(currentId)) {
                        out[currentId] = 0L
                    }
                    continue
                }
                if (line.startsWith("[")) {
                    currentId = null
                    continue
                }
                if (currentId != null) {
                    val ftMatch = filetimeRegex.matchEntire(line)
                    if (ftMatch != null) {
                        val ft = ftMatch.groupValues[1].toLongOrNull() ?: 0L
                        val prev = out[currentId] ?: 0L
                        if (ft > prev) out[currentId] = ft
                    }
                } else {
                    val legMatch = legacyArrayRegex.matchEntire(line)
                    if (legMatch != null) {
                        legMatch.groupValues[1].split(',').forEach { tok ->
                            val id = tok.trim().toIntOrNull()
                            if (id != null && id > 0 && !out.containsKey(id)) out[id] = 0L
                        }
                    }
                }
            }
        } catch (_: Exception) {
        }
    }
}
