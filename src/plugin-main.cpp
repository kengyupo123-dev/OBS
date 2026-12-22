#include <obs-frontend-api.h>
#include <obs-module.h>

#include <QMainWindow>
#include <QPointer>

#include "plugin-support.h"
#include "switcher-controller.hpp"
#include "switcher-dock.hpp"

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE(PLUGIN_NAME, "en-US")

namespace {

constexpr const char *kDockId = "obs_camera_switcher_dock";

obs_switcher::SwitcherController *g_controller = nullptr;
QPointer<obs_switcher::SwitcherDock> g_dock;
bool g_dockRegistered = false;

} // namespace

const char *obs_module_name(void)
{
    return "OBS Camera Switcher";
}

const char *obs_module_description(void)
{
    return "Manual broadcast-style Camera Switcher dock with PVW/PGM tally, "
           "CUT/AUTO transitions, and Scene/Source switching modes.";
}

bool obs_module_load(void)
{
    obs_log(LOG_INFO, "plugin loading (version %s)", PLUGIN_VERSION_STR);

    g_controller = new obs_switcher::SwitcherController(nullptr);
    if (!g_controller->initialize()) {
        obs_log(LOG_ERROR, "failed to initialize SwitcherController");
        delete g_controller;
        g_controller = nullptr;
        return false;
    }

    auto *mainWindow = static_cast<QMainWindow *>(obs_frontend_get_main_window());
    const char *dockTitle = obs_module_text("Dock.Title");
    if (!dockTitle || dockTitle[0] == '\0') {
        dockTitle = "Camera Switcher";
    }

    auto *dock = new obs_switcher::SwitcherDock(g_controller, mainWindow);

    // OBS Studio 30.0+ / 31.x API: obs_frontend_add_dock_by_id wraps the QWidget
    // in a managed QDockWidget and persists its dock geometry/visibility by ID.
    // Compatibility note: OBS 29.x and earlier used obs_frontend_add_dock(QDockWidget*)
    // instead; this plugin targets OBS Studio 30+ / 31+ (Qt6).
    if (!obs_frontend_add_dock_by_id(kDockId, dockTitle, dock)) {
        obs_log(LOG_ERROR, "failed to register custom dock '%s'", kDockId);
        delete dock;
        g_controller->shutdown();
        delete g_controller;
        g_controller = nullptr;
        return false;
    }

    g_dock = dock;
    g_dockRegistered = true;

    obs_log(LOG_INFO, "plugin loaded successfully (version %s)", PLUGIN_VERSION_STR);
    return true;
}

void obs_module_post_load(void)
{
    if (g_controller) {
        g_controller->syncFromObs();
    }
}

void obs_module_unload(void)
{
    obs_log(LOG_INFO, "plugin unloading");

    // Remove dock first so no UI widgets reference g_controller during teardown.
    if (g_dockRegistered) {
        obs_frontend_remove_dock(kDockId);
        g_dockRegistered = false;
        g_dock.clear();
    }

    if (g_controller) {
        g_controller->shutdown();
        delete g_controller;
        g_controller = nullptr;
    }

    obs_log(LOG_INFO, "plugin unloaded cleanly");
}
