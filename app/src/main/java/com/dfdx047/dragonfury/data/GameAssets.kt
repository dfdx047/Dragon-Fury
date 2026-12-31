// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under GPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonfury.data

import android.content.Context
import android.util.Log
import com.dfdx047.dragonfury.BuildConfig
import java.io.File

/**
 * Extrai os recursos auxiliares do port (res/datos, res/heroe, ingame_ui) empacotados em
 * assets/dbz3_res/ para a pasta de dados da app (<appDir>), uma unica vez por versao do APK.
 * Nao sobrescreve arquivos de usuario nem mods.
 */
object GameAssets {
    private const val TAG = "dbz3"
    private const val ASSET_ROOT = "dbz3_res"
    private const val STAMP = ".dbz3_res_version"

    @JvmStatic
    fun ensureExtracted(context: Context, appDir: File) {
        try {
            val stamp = File(appDir, STAMP)
            val expected = "${BuildConfig.VERSION_CODE}:${BuildConfig.VERSION_NAME}"
            if (stamp.isFile && stamp.readText().trim() == expected &&
                File(appDir, "res/datos").isDirectory &&
                File(appDir, "ingame_ui").isDirectory
            ) {
                return
            }
            copyTree(context, ASSET_ROOT, appDir)
            stamp.writeText("$expected\n")
            Log.i(TAG, "dbz3_res extraido para ${appDir.absolutePath} ($expected)")
        } catch (e: Exception) {
            Log.w(TAG, "Falha ao extrair dbz3_res", e)
        }
    }

    private fun copyTree(context: Context, assetPath: String, targetDir: File) {
        val am = context.assets
        val entries = am.list(assetPath) ?: return
        if (entries.isEmpty()) {
            // Folha (arquivo)
            targetDir.parentFile?.mkdirs()
            am.open(assetPath).use { input ->
                targetDir.outputStream().use { output -> input.copyTo(output) }
            }
            return
        }
        targetDir.mkdirs()
        for (name in entries) {
            copyTree(context, "$assetPath/$name", File(targetDir, name))
        }
    }
}
