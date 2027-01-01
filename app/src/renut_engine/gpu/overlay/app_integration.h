/**
 * @file    gpu/overlay/app_integration.h
 * @brief   What RenutApp needs to run the native renderer in the SDK's detached
 *          ("bring your own renderer") mode.
 */
#pragma once

#include <cstddef>
#include <functional>
#include <memory>

namespace rex {
struct RuntimeConfig;
namespace ui {
class ImGuiDrawer;
class ImmediateDrawer;
class WindowedAppContext;
} // namespace ui
} // namespace rex

namespace renut::gpu {

// OnPreSetup: no SDK graphics system and no GPU plugin.
void ConfigureRuntime(rex::RuntimeConfig &config);

// OnCreateImmediateDrawer: the plume-backed ImGui drawer.
std::unique_ptr<rex::ui::ImmediateDrawer> CreateOverlayDrawer();

// UI thread, once the window exists: creates the host device, starts reNut's
// overlay (overlay_ui.h), routes the SDK's menus into Present, and presents
// overlay-only frames whenever the guest is not presenting (before it starts,
// e.g. the path wizard, and while it stalls).
bool StartRenderer(rex::ui::WindowedAppContext &app_context,
                   std::function<rex::ui::ImGuiDrawer *()> imgui_drawer);

// opdarkness (2026-12-30, from ds2-nx): one tick of the overlay pump, by the UI thread itself while it waits on long work before the
// game (the pump's own ticks need that thread): records the SDK's ImGui dialogs and presents them.
void PresentOverlayNow(rex::ui::ImGuiDrawer *imgui_drawer);

// opdarkness (2026-12-30, from ds2-nx): the listed pipelines built once on the calling thread and dropped, each missing shader variant
// compiled there and then (plume::Deko3DSetUrgentVariants): before the game starts, behind a screen, instead of while it draws. The
// variants stay (memory and deko3d_shaders.bin); the prebuild's jobs are untouched. 'progress': done, of how many. Returns how many built (render/pipeline.cpp).
size_t PrecompileListedPipelines(const std::function<void(size_t, size_t)> &progress);

// OnWindowPixelSizeChanged.
void OnWindowResized();

// OnShutdown.
void ShutdownRenderer();

} // namespace renut::gpu
