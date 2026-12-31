// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under GPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonfury

import android.Manifest
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Build
import android.os.Bundle
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts
import androidx.activity.viewModels
import androidx.appcompat.app.AppCompatActivity
import androidx.core.content.ContextCompat
import com.dfdx047.dragonfury.data.LauncherPrefs
import com.dfdx047.dragonfury.ui.LauncherApp
import com.dfdx047.dragonfury.ui.LauncherViewModel
import com.dfdx047.dragonfury.ui.theme.DragonFuryTheme
import com.dfdx047.dragonfury.update.UpdateNotifier

/**
 * Launcher Dragon Fury (Jetpack Compose). AppCompatActivity por causa do idioma
 * por app (pt/en/es) tambem em Android 10-12.
 */
class LauncherActivity : AppCompatActivity() {
    private val vm: LauncherViewModel by viewModels()

    private val requestNotifPermission = registerForActivityResult(
        ActivityResultContracts.RequestPermission(),
    ) { /* resultado tratado silenciosamente pelo UpdateNotifier */ }

    override fun onCreate(savedInstanceState: Bundle?) {
        enableEdgeToEdge()
        super.onCreate(savedInstanceState)
        setContent {
            DragonFuryTheme(themeMode = vm.themeMode, darkMode = vm.darkMode) {
                LauncherApp(vm)
            }
        }
        maybeRequestNotificationPermission()
        handleUpdateIntent(intent)
        vm.checkUpdatesOnLaunch()
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        setIntent(intent)
        handleUpdateIntent(intent)
    }

    override fun onResume() {
        super.onResume()
        vm.reloadAfterGame()
    }

    private fun handleUpdateIntent(intent: Intent?) {
        if (intent?.getBooleanExtra(UpdateNotifier.EXTRA_OPEN_UPDATE, false) == true) {
            intent.removeExtra(UpdateNotifier.EXTRA_OPEN_UPDATE)
            UpdateNotifier.cancel(this)
            vm.openUpdateFromNotification()
        }
    }

    private fun maybeRequestNotificationPermission() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU) return
        val prefs = LauncherPrefs(this)
        if (prefs.notifPermissionAsked) return
        if (ContextCompat.checkSelfPermission(this, Manifest.permission.POST_NOTIFICATIONS)
            == PackageManager.PERMISSION_GRANTED
        ) {
            prefs.notifPermissionAsked = true
            return
        }
        prefs.notifPermissionAsked = true
        requestNotifPermission.launch(Manifest.permission.POST_NOTIFICATIONS)
    }
}
