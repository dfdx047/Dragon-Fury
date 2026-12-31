// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under GPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

// Dragon Fury: ganchos de plataforma Android para src/main.cpp (DBZ3_PLATFORM_HEADER),
// conectando o renderizador Renut (df_renut_app.h) sem precisar de patch no main.cpp.
#pragma once

#if defined(DF_RENUT)
#include "df_renut_app.h"

#define DBZ3_PLATFORM_PRE_SETUP(config) DfRenutPreSetup(config)

#define DBZ3_PLATFORM_APP_MEMBERS                                                            \
  std::optional<rex::PathConfig> OnFinalizePaths(                                            \
      const rex::PathConfig& defaults, std::function<void(rex::PathConfig)> resume) override { \
    DfRenutStart(app_context(), [this] { return imgui_drawer(); });                          \
    return ReXApp::OnFinalizePaths(defaults, std::move(resume));                             \
  }                                                                                          \
  std::unique_ptr<rex::ui::ImmediateDrawer> OnCreateImmediateDrawer() override {             \
    if (banjo::renut_gpu::Active()) return renut::gpu::CreateOverlayDrawer();                \
    return ReXApp::OnCreateImmediateDrawer();                                                \
  }                                                                                          \
  void OnWindowPixelSizeChanged(uint32_t width, uint32_t height) override {                  \
    ReXApp::OnWindowPixelSizeChanged(width, height);                                         \
    if (banjo::renut_gpu::Active()) renut::gpu::OnWindowResized();                           \
  }

#define DBZ3_PLATFORM_SHUTDOWN()                             \
  do {                                                       \
    if (banjo::renut_gpu::Active()) renut::gpu::ShutdownRenderer(); \
  } while (0)
#endif
