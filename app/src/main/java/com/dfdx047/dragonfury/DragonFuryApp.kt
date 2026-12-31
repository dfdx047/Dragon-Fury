// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under GPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonfury

import android.app.Application
import com.dfdx047.dragonfury.data.AppPaths
import com.dfdx047.dragonfury.update.UpdateNotifier

class DragonFuryApp : Application() {
    override fun onCreate() {
        super.onCreate()
        AppPaths.init(this)
        com.dfdx047.dragonfury.data.AppLog.init(this)
        com.dfdx047.dragonfury.data.AppLog.i(
            R.string.log_app_start,
            BuildConfig.VERSION_NAME,
            getProcessName() ?: "?",
        )
        // Agenda checagem periodica de atualizacoes apenas no processo do launcher.
        if (getProcessName()?.endsWith(":game") != true) {
            UpdateNotifier.ensureChannel(this)
            UpdateNotifier.schedulePeriodic(this)
        }
    }

    companion object {
        /** Repositorio do port (pagina "Sobre" e verificacao de atualizacoes). */
        const val GITHUB_OWNER = "dfdx047"
        const val GITHUB_REPO = "Dragon-Fury"
        const val GITHUB_URL = "https://github.com/$GITHUB_OWNER/$GITHUB_REPO"
        const val DEVELOPER = "DFD (dfdx047)"
        const val ORIGINAL_PROJECT_URL = "https://github.com/novapowers0/DBZ-Budokai-3-HD-Collection"
        const val ORIGINAL_VERSION = "1.5.7.2"

        /** Redes do desenvolvedor (aba Inicio). */
        const val YOUTUBE_URL = "https://www.youtube.com/@DFDX47"
        const val DISCORD_URL = "https://discord.gg/mxjxmkVPuW"
        const val DEVELOPER_GITHUB_URL = "https://github.com/dfdx047"
        const val KOFI_URL = "https://ko-fi.com/dfdx047"
    }
}
