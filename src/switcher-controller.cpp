#include "switcher-controller.hpp"

#include <graphics/vec2.h>
#include <obs-frontend-api.h>
#include <obs-module.h>
#include <util/bmem.h>
#include <util/platform.h>

#include <QMetaObject>
#include <QPointer>
#include <QThread>

#include <algorithm>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_set>

namespace {

struct ObsSourceDeleter {
    void operator()(obs_source_t *ptr) const
    {
        if (ptr) {
            obs_source_release(ptr);
        }
    }
};
using ObsSourcePtr = std::unique_ptr<obs_source_t, ObsSourceDeleter>;

struct ObsDataDeleter {
    void operator()(obs_data_t *ptr) const
    {
        if (ptr) {
            obs_data_release(ptr);
        }
    }
};
using ObsDataPtr = std::unique_ptr<obs_data_t, ObsDataDeleter>;

struct ObsDataArrayDeleter {
    void operator()(obs_data_array_t *ptr) const
    {
        if (ptr) {
            obs_data_array_release(ptr);
        }
    }
};
using ObsDataArrayPtr = std::unique_ptr<obs_data_array_t, ObsDataArrayDeleter>;

struct BfreeDeleter {
    void operator()(char *ptr) const
    {
        if (ptr) {
            bfree(ptr);
        }
    }
};
using ObsStringPtr = std::unique_ptr<char, BfreeDeleter>;

struct ObsFrontendSourceListGuard {
    struct obs_frontend_source_list list = {};

    ObsFrontendSourceListGuard() = default;
    ~ObsFrontendSourceListGuard()
    {
        obs_frontend_source_list_free(&list);
    }

    ObsFrontendSourceListGuard(const ObsFrontendSourceListGuard &) = delete;
    ObsFrontendSourceListGuard &operator=(const ObsFrontendSourceListGuard &) = delete;
};

struct ScopedAtomicBoolFlag {
    std::atomic<bool> &flag;
    bool previous;

    explicit ScopedAtomicBoolFlag(std::atomic<bool> &target)
        : flag(target), previous(target.exchange(true))
    {
    }

    ~ScopedAtomicBoolFlag()
    {
        flag.store(previous);
    }

    ScopedAtomicBoolFlag(const ScopedAtomicBoolFlag &) = delete;
    ScopedAtomicBoolFlag &operator=(const ScopedAtomicBoolFlag &) = delete;
};

void obsFrontendEventTrampoline(enum obs_frontend_event event, void *privateData)
{
    auto *controller = static_cast<obs_switcher::SwitcherController *>(privateData);
    if (controller) {
        controller->dispatchFrontendEvent(static_cast<int>(event));
    }
}

void onTitleBarMediaEnded(void *privateData, calldata_t *)
{
    auto *controller = static_cast<obs_switcher::SwitcherController *>(privateData);
    if (controller) {
        controller->dispatchTitleBarMediaEnded();
    }
}

std::string titleBarBaseName(const obs_switcher::SwitcherConfig &cfg, int index)
{
    const auto &slot = cfg.titleBars[static_cast<size_t>(index)];
    std::string base = !slot.label.empty() ? slot.label : slot.id;
    if (base.empty()) {
        base = "Slot " + std::to_string(index + 1);
    }

    int duplicateCount = 0;
    for (size_t i = 0; i < cfg.titleBars.size(); ++i) {
        const auto &other = cfg.titleBars[i];
        std::string otherBase = !other.label.empty() ? other.label : other.id;
        if (otherBase.empty()) {
            otherBase = "Slot " + std::to_string(i + 1);
        }
        if (otherBase == base) {
            ++duplicateCount;
        }
    }
    if (duplicateCount > 1) {
        base += " (" + std::to_string(index + 1) + ")";
    }
    return base;
}

std::string titleBarVideoSourceName(const obs_switcher::SwitcherConfig &cfg, int index)
{
    return "TitleBar - " + titleBarBaseName(cfg, index);
}

std::string titleBarTextSourceName(const obs_switcher::SwitcherConfig &cfg, int index)
{
    return "TitleBar Text - " + titleBarBaseName(cfg, index);
}

// Returns the live Program scene currently rendered on output channel 0.
// In Studio Mode with "Duplicate Scene" enabled, this is the live duplicate
// scene rather than the original scene returned by obs_frontend_get_current_scene().
ObsSourcePtr resolveLiveProgramSceneSource()
{
    ObsSourcePtr out0(obs_get_output_source(0));
    if (!out0) {
        return nullptr;
    }
    if (obs_scene_from_source(out0.get())) {
        return out0;
    }
    ObsSourcePtr livePgm(obs_transition_get_active_source(out0.get()));
    if (livePgm && obs_scene_from_source(livePgm.get())) {
        return livePgm;
    }
    return nullptr;
}

void copySceneItemTransform(obs_sceneitem_t *srcItem, obs_sceneitem_t *dstItem)
{
    if (!srcItem || !dstItem) {
        return;
    }
    struct vec2 pos = {};
    struct vec2 scale = {};
    struct vec2 bounds = {};
    obs_sceneitem_get_pos(srcItem, &pos);
    obs_sceneitem_get_scale(srcItem, &scale);
    obs_sceneitem_get_bounds(srcItem, &bounds);

    obs_sceneitem_set_alignment(dstItem, obs_sceneitem_get_alignment(srcItem));
    obs_sceneitem_set_pos(dstItem, &pos);
    obs_sceneitem_set_rot(dstItem, obs_sceneitem_get_rot(srcItem));
    obs_sceneitem_set_scale(dstItem, &scale);
    obs_sceneitem_set_bounds_type(dstItem, obs_sceneitem_get_bounds_type(srcItem));
    obs_sceneitem_set_bounds_alignment(dstItem, obs_sceneitem_get_bounds_alignment(srcItem));
    obs_sceneitem_set_bounds(dstItem, &bounds);
}

const char *titleBarPositionToString(obs_switcher::TitleBarPosition pos)
{
    switch (pos) {
    case obs_switcher::TitleBarPosition::Fullscreen:
        return "fullscreen";
    case obs_switcher::TitleBarPosition::TopBar:
        return "top_bar";
    case obs_switcher::TitleBarPosition::LowerThird:
    default:
        return "lower_third";
    }
}

obs_switcher::TitleBarPosition titleBarPositionFromString(const char *str)
{
    if (str) {
        if (std::strcmp(str, "fullscreen") == 0) {
            return obs_switcher::TitleBarPosition::Fullscreen;
        }
        if (std::strcmp(str, "top_bar") == 0) {
            return obs_switcher::TitleBarPosition::TopBar;
        }
    }
    return obs_switcher::TitleBarPosition::LowerThird;
}

struct EnumSourcesContext {
    QStringList *outNames = nullptr;
    std::unordered_set<std::string> *seen = nullptr;
};

bool enumSceneItemsCallback(obs_scene_t *, obs_sceneitem_t *item, void *param)
{
    auto *ctx = static_cast<EnumSourcesContext *>(param);
    if (!ctx || !ctx->outNames || !ctx->seen || !item) {
        return true;
    }

    if (obs_sceneitem_is_group(item)) {
        obs_sceneitem_group_enum_items(item, enumSceneItemsCallback, param);
        return true;
    }

    // Borrowed pointer: do not release.
    obs_source_t *src = obs_sceneitem_get_source(item);
    if (!src) {
        return true;
    }

    const char *name = obs_source_get_name(src);
    if (name && name[0] != '\0') {
        if (ctx->seen->insert(name).second) {
            ctx->outNames->append(QString::fromUtf8(name));
        }
    }
    return true;
}

std::string resolveTransitionIdByName(const std::string &transitionName)
{
    ObsFrontendSourceListGuard transitions;
    obs_frontend_get_transitions(&transitions.list);

    for (size_t i = 0; i < transitions.list.sources.num; ++i) {
        obs_source_t *tr = transitions.list.sources.array[i];
        if (!tr) {
            continue;
        }
        const char *name = obs_source_get_name(tr);
        if (name && transitionName == name) {
            const char *id = obs_source_get_id(tr);
            if (id && id[0] != '\0') {
                return id;
            }
        }
    }

    // Fallback to standard fade transition if requested transition was not found.
    return "fade_transition";
}

obs_source_t *findCutTransition(const obs_frontend_source_list &transitions)
{
    for (size_t i = 0; i < transitions.sources.num; ++i) {
        obs_source_t *tr = transitions.sources.array[i];
        if (!tr) {
            continue;
        }
        const char *id = obs_source_get_id(tr);
        if (id && std::strcmp(id, "cut_transition") == 0) {
            return tr;
        }
    }
    for (size_t i = 0; i < transitions.sources.num; ++i) {
        obs_source_t *tr = transitions.sources.array[i];
        if (!tr) {
            continue;
        }
        const char *name = obs_source_get_name(tr);
        if (name && std::strcmp(name, "Cut") == 0) {
            return tr;
        }
    }
    return nullptr;
}

const char *previewLayoutToString(obs_switcher::PreviewLayout layout)
{
    switch (layout) {
    case obs_switcher::PreviewLayout::Off:
        return "off";
    case obs_switcher::PreviewLayout::Multiview:
        return "multiview";
    case obs_switcher::PreviewLayout::PvwPgm:
    default:
        return "pvw_pgm";
    }
}

obs_switcher::PreviewLayout previewLayoutFromString(const char *str)
{
    if (str) {
        if (std::strcmp(str, "off") == 0) {
            return obs_switcher::PreviewLayout::Off;
        }
        if (std::strcmp(str, "multiview") == 0) {
            return obs_switcher::PreviewLayout::Multiview;
        }
    }
    return obs_switcher::PreviewLayout::PvwPgm;
}

ObsSourcePtr resolveOverlaySceneSource(const obs_switcher::OverlaySlot &slot,
                                       const obs_switcher::SwitcherConfig &cfg)
{
    if (!slot.sceneName.empty()) {
        return ObsSourcePtr(obs_get_source_by_name(slot.sceneName.c_str()));
    }
    if (cfg.mode == obs_switcher::SwitcherMode::Source) {
        if (cfg.targetSceneName.empty()) {
            return nullptr;
        }
        return ObsSourcePtr(obs_get_source_by_name(cfg.targetSceneName.c_str()));
    }
    return ObsSourcePtr(obs_frontend_get_current_scene());
}

} // namespace

namespace obs_switcher {

SwitcherController::SwitcherController(QObject *parent) : QObject(parent)
{
    qRegisterMetaType<obs_switcher::SwitcherMode>("obs_switcher::SwitcherMode");
    qRegisterMetaType<obs_switcher::PreviewLayout>("obs_switcher::PreviewLayout");
    qRegisterMetaType<obs_switcher::TitleBarPosition>("obs_switcher::TitleBarPosition");
    qRegisterMetaType<obs_switcher::TitleBarSlot>("obs_switcher::TitleBarSlot");
    qRegisterMetaType<obs_switcher::SwitcherConfig>("obs_switcher::SwitcherConfig");
    qRegisterMetaType<obs_switcher::SwitcherState>("obs_switcher::SwitcherState");
}

SwitcherController::~SwitcherController()
{
    shutdown();
}

bool SwitcherController::initialize()
{
    if (initialized_.exchange(true)) {
        return true;
    }

    shuttingDown_.store(false);
    loadConfig();
    obs_frontend_add_event_callback(obsFrontendEventTrampoline, this);
    syncFromObs();
    return true;
}

void SwitcherController::shutdown()
{
    if (!initialized_.exchange(false)) {
        return;
    }

    shuttingDown_.store(true);
    disconnectTitleBarMediaEndedSignal();
    emit shuttingDown();
    obs_frontend_remove_event_callback(obsFrontendEventTrampoline, this);
    saveConfig();
}

bool SwitcherController::loadConfig()
{
    ObsStringPtr configPath(obs_module_config_path("config.json"));
    if (!configPath) {
        return false;
    }

    ObsDataPtr root(obs_data_create_from_json_file_safe(configPath.get(), "bak"));
    if (!root) {
        return false;
    }

    obs_data_set_default_string(root.get(), "mode", "scene");
    obs_data_set_default_string(root.get(), "target_scene_name", "");
    obs_data_set_default_string(root.get(), "transition_name", "Fade");
    obs_data_set_default_int(root.get(), "transition_duration_ms", kDefaultTransitionDurationMs);
    obs_data_set_default_bool(root.get(), "auto_swap_preview_on_cut", true);
    obs_data_set_default_string(root.get(), "preview_layout", "pvw_pgm");

    SwitcherConfig loaded;
    const char *modeStr = obs_data_get_string(root.get(), "mode");
    loaded.mode = (modeStr && std::strcmp(modeStr, "source") == 0) ? SwitcherMode::Source
                                                                   : SwitcherMode::Scene;

    const char *targetScene = obs_data_get_string(root.get(), "target_scene_name");
    loaded.targetSceneName = targetScene ? targetScene : "";

    const char *transitionName = obs_data_get_string(root.get(), "transition_name");
    loaded.transitionName = (transitionName && transitionName[0] != '\0') ? transitionName : "Fade";

    loaded.transitionDurationMs =
        static_cast<int>(obs_data_get_int(root.get(), "transition_duration_ms"));
    loaded.autoSwapPreviewOnCut = obs_data_get_bool(root.get(), "auto_swap_preview_on_cut");
    loaded.previewLayout =
        previewLayoutFromString(obs_data_get_string(root.get(), "preview_layout"));

    ObsDataArrayPtr camerasArr(obs_data_get_array(root.get(), "cameras"));
    if (camerasArr) {
        const size_t count = obs_data_array_count(camerasArr.get());
        loaded.cameras.reserve(count);
        for (size_t i = 0; i < count; ++i) {
            ObsDataPtr item(obs_data_array_item(camerasArr.get(), i));
            if (!item) {
                continue;
            }
            CameraSlot slot;
            const char *id = obs_data_get_string(item.get(), "id");
            const char *label = obs_data_get_string(item.get(), "label");
            const char *targetName = obs_data_get_string(item.get(), "target_name");
            const char *accentColor = obs_data_get_string(item.get(), "accent_color");

            slot.id = id ? id : "";
            slot.label = label ? label : "";
            slot.targetName = targetName ? targetName : "";
            slot.accentColor = accentColor ? accentColor : "";
            loaded.cameras.push_back(std::move(slot));
        }
    }

    ObsDataArrayPtr overlaysArr(obs_data_get_array(root.get(), "overlays"));
    if (overlaysArr) {
        const size_t count = obs_data_array_count(overlaysArr.get());
        loaded.overlays.reserve(count);
        for (size_t i = 0; i < count; ++i) {
            ObsDataPtr item(obs_data_array_item(overlaysArr.get(), i));
            if (!item) {
                continue;
            }
            OverlaySlot slot;
            const char *id = obs_data_get_string(item.get(), "id");
            const char *label = obs_data_get_string(item.get(), "label");
            const char *sceneName = obs_data_get_string(item.get(), "scene_name");
            const char *sourceName = obs_data_get_string(item.get(), "source_name");
            const char *accentColor = obs_data_get_string(item.get(), "accent_color");

            slot.id = id ? id : "";
            slot.label = label ? label : "";
            slot.sceneName = sceneName ? sceneName : "";
            slot.sourceName = sourceName ? sourceName : "";
            slot.accentColor = accentColor ? accentColor : "";
            loaded.overlays.push_back(std::move(slot));
        }
    }

    ObsDataArrayPtr titleBarsArr(obs_data_get_array(root.get(), "title_bars"));
    if (titleBarsArr) {
        const size_t count = obs_data_array_count(titleBarsArr.get());
        loaded.titleBars.reserve(count);
        for (size_t i = 0; i < count; ++i) {
            ObsDataPtr item(obs_data_array_item(titleBarsArr.get(), i));
            if (!item) {
                continue;
            }
            TitleBarSlot slot;
            const char *id = obs_data_get_string(item.get(), "id");
            const char *label = obs_data_get_string(item.get(), "label");
            const char *videoPath = obs_data_get_string(item.get(), "video_path");
            const char *titleText = obs_data_get_string(item.get(), "title_text");
            const char *position = obs_data_get_string(item.get(), "position");
            const char *accentColor = obs_data_get_string(item.get(), "accent_color");

            slot.id = id ? id : "";
            slot.label = label ? label : "";
            slot.videoPath = videoPath ? videoPath : "";
            slot.titleText = titleText ? titleText : "";
            slot.position = titleBarPositionFromString(position);
            slot.loop = obs_data_get_bool(item.get(), "loop");
            slot.accentColor = accentColor ? accentColor : "";
            loaded.titleBars.push_back(std::move(slot));
        }
    }

    machine_.setConfig(loaded);
    emit configChanged(machine_.config());
    emit stateChanged(machine_.state());
    return true;
}

bool SwitcherController::saveConfig() const
{
    ObsStringPtr configDir(obs_module_config_path(""));
    if (configDir) {
        os_mkdirs(configDir.get());
    }

    ObsStringPtr configPath(obs_module_config_path("config.json"));
    if (!configPath) {
        return false;
    }

    ObsDataPtr root(obs_data_create());
    if (!root) {
        return false;
    }

    const SwitcherConfig &cfg = machine_.config();
    obs_data_set_string(root.get(), "mode", cfg.mode == SwitcherMode::Source ? "source" : "scene");
    obs_data_set_string(root.get(), "target_scene_name", cfg.targetSceneName.c_str());
    obs_data_set_string(root.get(), "transition_name", cfg.transitionName.c_str());
    obs_data_set_int(root.get(), "transition_duration_ms", cfg.transitionDurationMs);
    obs_data_set_bool(root.get(), "auto_swap_preview_on_cut", cfg.autoSwapPreviewOnCut);
    obs_data_set_string(root.get(), "preview_layout", previewLayoutToString(cfg.previewLayout));

    ObsDataArrayPtr camerasArr(obs_data_array_create());
    if (camerasArr) {
        for (const auto &slot : cfg.cameras) {
            ObsDataPtr item(obs_data_create());
            if (!item) {
                continue;
            }
            obs_data_set_string(item.get(), "id", slot.id.c_str());
            obs_data_set_string(item.get(), "label", slot.label.c_str());
            obs_data_set_string(item.get(), "target_name", slot.targetName.c_str());
            obs_data_set_string(item.get(), "accent_color", slot.accentColor.c_str());
            obs_data_array_push_back(camerasArr.get(), item.get());
        }
        obs_data_set_array(root.get(), "cameras", camerasArr.get());
    }

    ObsDataArrayPtr overlaysArr(obs_data_array_create());
    if (overlaysArr) {
        for (const auto &slot : cfg.overlays) {
            ObsDataPtr item(obs_data_create());
            if (!item) {
                continue;
            }
            obs_data_set_string(item.get(), "id", slot.id.c_str());
            obs_data_set_string(item.get(), "label", slot.label.c_str());
            obs_data_set_string(item.get(), "scene_name", slot.sceneName.c_str());
            obs_data_set_string(item.get(), "source_name", slot.sourceName.c_str());
            obs_data_set_string(item.get(), "accent_color", slot.accentColor.c_str());
            obs_data_array_push_back(overlaysArr.get(), item.get());
        }
        obs_data_set_array(root.get(), "overlays", overlaysArr.get());
    }

    ObsDataArrayPtr titleBarsArr(obs_data_array_create());
    if (titleBarsArr) {
        for (const auto &slot : cfg.titleBars) {
            ObsDataPtr item(obs_data_create());
            if (!item) {
                continue;
            }
            obs_data_set_string(item.get(), "id", slot.id.c_str());
            obs_data_set_string(item.get(), "label", slot.label.c_str());
            obs_data_set_string(item.get(), "video_path", slot.videoPath.c_str());
            obs_data_set_string(item.get(), "title_text", slot.titleText.c_str());
            obs_data_set_string(item.get(), "position", titleBarPositionToString(slot.position));
            obs_data_set_bool(item.get(), "loop", slot.loop);
            obs_data_set_string(item.get(), "accent_color", slot.accentColor.c_str());
            obs_data_array_push_back(titleBarsArr.get(), item.get());
        }
        obs_data_set_array(root.get(), "title_bars", titleBarsArr.get());
    }

    return obs_data_save_json_safe(root.get(), configPath.get(), "tmp", "bak");
}

QString SwitcherController::cameraTargetName(int index) const
{
    if (!machine_.isValidCameraIndex(index)) {
        return {};
    }
    return QString::fromStdString(machine_.config().cameras[static_cast<size_t>(index)].targetName);
}

QString SwitcherController::previewSourceName() const
{
    return cameraTargetName(machine_.state().previewIndex);
}

QString SwitcherController::programSourceName() const
{
    return cameraTargetName(machine_.state().programIndex);
}

bool SwitcherController::isOverlayActive(int index) const
{
    if (!machine_.isValidOverlayIndex(index)) {
        return false;
    }
    const auto &active = machine_.state().overlayActive;
    const size_t idx = static_cast<size_t>(index);
    return idx < active.size() ? active[idx] : false;
}

QVector<bool> SwitcherController::overlayActiveStates() const
{
    const auto &active = machine_.state().overlayActive;
    QVector<bool> result;
    result.reserve(static_cast<qsizetype>(active.size()));
    for (bool v : active) {
        result.append(v);
    }
    return result;
}

QStringList SwitcherController::availableScenes() const
{
    QStringList result;
    if (shuttingDown_.load()) {
        return result;
    }

    ObsFrontendSourceListGuard scenes;
    obs_frontend_get_scenes(&scenes.list);

    for (size_t i = 0; i < scenes.list.sources.num; ++i) {
        obs_source_t *src = scenes.list.sources.array[i];
        if (!src) {
            continue;
        }
        const char *name = obs_source_get_name(src);
        if (name && name[0] != '\0') {
            result.append(QString::fromUtf8(name));
        }
    }
    return result;
}

QStringList SwitcherController::availableSourcesInScene(const QString &sceneName) const
{
    QStringList result;
    if (shuttingDown_.load() || sceneName.isEmpty()) {
        return result;
    }

    const QByteArray utf8 = sceneName.toUtf8();
    ObsSourcePtr sceneSource(obs_get_source_by_name(utf8.constData()));
    if (!sceneSource) {
        return result;
    }

    // obs_scene_from_source returns a borrowed pointer; do not call obs_scene_release.
    obs_scene_t *scene = obs_scene_from_source(sceneSource.get());
    if (!scene) {
        return result;
    }

    std::unordered_set<std::string> seen;
    EnumSourcesContext ctx{&result, &seen};
    obs_scene_enum_items(scene, enumSceneItemsCallback, &ctx);
    return result;
}

QStringList SwitcherController::availableTransitions() const
{
    QStringList result;
    if (shuttingDown_.load()) {
        return result;
    }

    ObsFrontendSourceListGuard transitions;
    obs_frontend_get_transitions(&transitions.list);

    for (size_t i = 0; i < transitions.list.sources.num; ++i) {
        obs_source_t *tr = transitions.list.sources.array[i];
        if (!tr) {
            continue;
        }
        const char *name = obs_source_get_name(tr);
        if (name && name[0] != '\0') {
            result.append(QString::fromUtf8(name));
        }
    }
    return result;
}

void SwitcherController::selectPreview(int index)
{
    const SwitchAction action = machine_.selectPreview(index);
    executeAction(action);
    emit stateChanged(machine_.state());
}

void SwitcherController::cutToProgram(int index)
{
    const SwitchAction action = machine_.cutToProgram(index);
    executeAction(action);
    if (!action.isNoOp() && !machine_.config().overlays.empty()) {
        syncOverlaysFromObs();
    }
    emit stateChanged(machine_.state());
}

void SwitcherController::executeCut()
{
    const SwitchAction action = machine_.executeCut();
    executeAction(action);
    if (!action.isNoOp() && !machine_.config().overlays.empty()) {
        syncOverlaysFromObs();
    }
    emit stateChanged(machine_.state());
}

void SwitcherController::executeAuto()
{
    const SwitchAction action = machine_.executeAuto();
    executeAction(action);
    if (!action.isNoOp() && !machine_.config().overlays.empty()) {
        syncOverlaysFromObs();
    }
    emit stateChanged(machine_.state());
}

void SwitcherController::setTBarPosition(int position)
{
    if (shuttingDown_.load()) {
        return;
    }

    const int clamped = std::clamp(position, 0, kTBarMax);
    if (machine_.config().mode == SwitcherMode::Scene &&
        obs_frontend_preview_program_mode_active()) {
        obs_frontend_set_tbar_position(clamped);
    }
}

void SwitcherController::releaseTBar()
{
    if (shuttingDown_.load()) {
        return;
    }

    if (machine_.config().mode == SwitcherMode::Scene &&
        obs_frontend_preview_program_mode_active()) {
        obs_frontend_release_tbar();
        syncFromObs();
    }
}

void SwitcherController::triggerTBarComplete()
{
    if (shuttingDown_.load()) {
        return;
    }
    executeAuto();
}

void SwitcherController::toggleOverlay(int index)
{
    if (!machine_.isValidOverlayIndex(index)) {
        return;
    }
    setOverlayVisible(index, !isOverlayActive(index));
}

void SwitcherController::setOverlayVisible(int index, bool visible)
{
    if (shuttingDown_.load() || !machine_.isValidOverlayIndex(index)) {
        return;
    }

    const SwitcherConfig &cfg = machine_.config();
    const OverlaySlot &slot = cfg.overlays[static_cast<size_t>(index)];
    if (slot.sourceName.empty()) {
        return;
    }

    ObsSourcePtr sceneSource = resolveOverlaySceneSource(slot, cfg);
    if (!sceneSource) {
        blog(LOG_WARNING, "[obs-camera-switcher] Overlay scene not found for DSK '%s'",
             slot.label.c_str());
        return;
    }

    // Borrowed pointer: valid while sceneSource is alive; do not call obs_scene_release.
    obs_scene_t *scene = obs_scene_from_source(sceneSource.get());
    if (!scene) {
        return;
    }

    bool applied = false;
    obs_sceneitem_t *item = obs_scene_find_source_recursive(scene, slot.sourceName.c_str());
    if (item) {
        obs_sceneitem_set_visible(item, visible);
        applied = true;
    }

    // In Studio Mode ("Duplicate Scene" ON), also update the live Program scene on output channel 0
    // when this overlay targets the active Program scene (or the currently live scene by name).
    ObsSourcePtr liveSceneSource = resolveLiveProgramSceneSource();
    if (liveSceneSource) {
        obs_scene_t *liveScene = obs_scene_from_source(liveSceneSource.get());
        const char *liveName = obs_source_get_name(liveSceneSource.get());
        const bool targetsLive =
            slot.sceneName.empty() || (liveName && slot.sceneName == liveName);
        if (liveScene && liveScene != scene && targetsLive) {
            obs_sceneitem_t *liveItem =
                obs_scene_find_source_recursive(liveScene, slot.sourceName.c_str());
            if (liveItem) {
                obs_sceneitem_set_visible(liveItem, visible);
                applied = true;
            }
        }
    }

    if (!applied) {
        blog(LOG_WARNING, "[obs-camera-switcher] Overlay source '%s' not found in scene",
             slot.sourceName.c_str());
        return;
    }

    machine_.setOverlayActive(index, visible);
    emit stateChanged(machine_.state());
}

void SwitcherController::clearAllOverlays()
{
    if (shuttingDown_.load()) {
        return;
    }

    ObsSourcePtr liveSceneSource = resolveLiveProgramSceneSource();
    obs_scene_t *liveScene =
        liveSceneSource ? obs_scene_from_source(liveSceneSource.get()) : nullptr;
    const char *liveName = liveSceneSource ? obs_source_get_name(liveSceneSource.get()) : nullptr;

    const SwitcherConfig &cfg = machine_.config();
    for (const auto &slot : cfg.overlays) {
        if (slot.sourceName.empty()) {
            continue;
        }
        obs_scene_t *scene = nullptr;
        ObsSourcePtr sceneSource = resolveOverlaySceneSource(slot, cfg);
        if (sceneSource) {
            scene = obs_scene_from_source(sceneSource.get());
            if (scene) {
                obs_sceneitem_t *item =
                    obs_scene_find_source_recursive(scene, slot.sourceName.c_str());
                if (item) {
                    obs_sceneitem_set_visible(item, false);
                }
            }
        }
        const bool targetsLive =
            slot.sceneName.empty() || (liveName && slot.sceneName == liveName);
        if (liveScene && liveScene != scene && targetsLive) {
            obs_sceneitem_t *liveItem =
                obs_scene_find_source_recursive(liveScene, slot.sourceName.c_str());
            if (liveItem) {
                obs_sceneitem_set_visible(liveItem, false);
            }
        }
    }

    machine_.clearAllOverlaysState();
    emit stateChanged(machine_.state());
}

void SwitcherController::triggerTitleBar(int index)
{
    if (!machine_.isValidTitleBarIndex(index)) {
        return;
    }
    if (machine_.state().activeTitleBarIndex == index) {
        stopTitleBar();
    } else {
        playTitleBar(index);
    }
}

void SwitcherController::playTitleBar(int index)
{
    if (shuttingDown_.load() || !machine_.isValidTitleBarIndex(index)) {
        return;
    }

    const SwitcherConfig &cfg = machine_.config();
    const TitleBarSlot &slot = cfg.titleBars[static_cast<size_t>(index)];
    if (slot.videoPath.empty()) {
        blog(LOG_WARNING, "[obs-camera-switcher] Title Bar '%s' has empty videoPath",
             slot.label.c_str());
        return;
    }

    ObsSourcePtr sceneSource;
    if (cfg.mode == SwitcherMode::Source && !cfg.targetSceneName.empty()) {
        sceneSource.reset(obs_get_source_by_name(cfg.targetSceneName.c_str()));
    }
    if (!sceneSource) {
        sceneSource.reset(obs_frontend_get_current_scene());
    }
    if (!sceneSource) {
        blog(LOG_WARNING, "[obs-camera-switcher] No target scene available for Title Bar");
        return;
    }

    const char *sceneNameCStr = obs_source_get_name(sceneSource.get());
    const std::string resolvedSceneName = sceneNameCStr ? sceneNameCStr : "";
    const std::string videoSourceName = titleBarVideoSourceName(cfg, index);
    const std::string textSourceName = titleBarTextSourceName(cfg, index);

    // Stop and hide any previously active Title Bar slot before starting this one.
    if (!titleBarActiveVideoSourceName_.empty() &&
        (titleBarActiveVideoSourceName_ != videoSourceName ||
         titleBarActiveSceneName_ != resolvedSceneName)) {
        disconnectTitleBarMediaEndedSignal();
        hideTitleBarItems(titleBarActiveSceneName_, titleBarActiveVideoSourceName_,
                          titleBarActiveTextSourceName_);
        ObsSourcePtr prevVideoSrc(obs_get_source_by_name(titleBarActiveVideoSourceName_.c_str()));
        if (prevVideoSrc) {
            obs_source_media_stop(prevVideoSrc.get());
        }
    }

    // Borrowed pointer: valid while sceneSource is alive; do not call obs_scene_release.
    obs_scene_t *scene = obs_scene_from_source(sceneSource.get());
    if (!scene) {
        return;
    }

    ObsSourcePtr liveSceneSource = resolveLiveProgramSceneSource();
    obs_scene_t *liveScene =
        liveSceneSource ? obs_scene_from_source(liveSceneSource.get()) : nullptr;
    const bool hasSeparateLiveScene = (liveScene != nullptr && liveScene != scene);

    struct obs_video_info ovi = {};
    float baseW = 1920.0f;
    float baseH = 1080.0f;
    if (obs_get_video_info(&ovi) && ovi.base_width > 0 && ovi.base_height > 0) {
        baseW = static_cast<float>(ovi.base_width);
        baseH = static_cast<float>(ovi.base_height);
    }

    ObsDataPtr videoSettings(obs_data_create());
    if (!videoSettings) {
        return;
    }
    obs_data_set_string(videoSettings.get(), "local_file", slot.videoPath.c_str());
    obs_data_set_bool(videoSettings.get(), "is_local_file", true);
    obs_data_set_bool(videoSettings.get(), "looping", slot.loop);
    obs_data_set_bool(videoSettings.get(), "restart_on_activate", true);
    obs_data_set_bool(videoSettings.get(), "clear_on_media_end", !slot.loop);
    obs_data_set_bool(videoSettings.get(), "close_when_inactive", true);

    ObsSourcePtr videoSrc(obs_get_source_by_name(videoSourceName.c_str()));
    if (videoSrc) {
        obs_source_update(videoSrc.get(), videoSettings.get());
    } else {
        videoSrc.reset(obs_source_create("ffmpeg_source", videoSourceName.c_str(),
                                         videoSettings.get(), nullptr));
    }
    if (!videoSrc) {
        blog(LOG_WARNING, "[obs-camera-switcher] Failed to create ffmpeg_source '%s'",
             videoSourceName.c_str());
        return;
    }

    // Borrowed pointer: do not release.
    obs_sceneitem_t *videoItem = obs_scene_find_source(scene, videoSourceName.c_str());
    const bool isNewVideoItem = (videoItem == nullptr);
    if (isNewVideoItem) {
        videoItem = obs_scene_add(scene, videoSrc.get());
    }
    if (!videoItem) {
        return;
    }

    // Only apply the default position/bounds preset on newly added items so
    // user-customized transforms in OBS are preserved across triggers.
    if (isNewVideoItem) {
        struct vec2 videoPos = {0.0f, 0.0f};
        struct vec2 videoBounds = {baseW, baseH};
        switch (slot.position) {
        case TitleBarPosition::Fullscreen:
            videoPos = {0.0f, 0.0f};
            videoBounds = {baseW, baseH};
            break;
        case TitleBarPosition::TopBar:
            videoPos = {0.0f, baseH * 0.02f};
            videoBounds = {baseW, baseH * 0.20f};
            break;
        case TitleBarPosition::LowerThird:
        default:
            videoPos = {0.0f, baseH * 0.74f};
            videoBounds = {baseW, baseH * 0.24f};
            break;
        }

        obs_sceneitem_set_alignment(videoItem, OBS_ALIGN_TOP | OBS_ALIGN_LEFT);
        obs_sceneitem_set_pos(videoItem, &videoPos);
        obs_sceneitem_set_bounds_type(videoItem, OBS_BOUNDS_SCALE_INNER);
        obs_sceneitem_set_bounds_alignment(videoItem, OBS_ALIGN_CENTER);
        obs_sceneitem_set_bounds(videoItem, &videoBounds);
        obs_sceneitem_set_order(videoItem, OBS_ORDER_MOVE_TOP);
    }
    obs_sceneitem_set_visible(videoItem, true);

    // Sync to Studio Mode's live duplicated Program scene so it appears immediately on-air.
    if (hasSeparateLiveScene) {
        obs_sceneitem_t *liveVideoItem = obs_scene_find_source(liveScene, videoSourceName.c_str());
        if (!liveVideoItem) {
            liveVideoItem = obs_scene_add(liveScene, videoSrc.get());
        }
        if (liveVideoItem) {
            copySceneItemTransform(videoItem, liveVideoItem);
            obs_sceneitem_set_order(liveVideoItem, OBS_ORDER_MOVE_TOP);
            obs_sceneitem_set_visible(liveVideoItem, true);
        }
    }

    disconnectTitleBarMediaEndedSignal();
    signal_handler_t *sh = obs_source_get_signal_handler(videoSrc.get());
    if (sh) {
        signal_handler_connect(sh, "media_ended", onTitleBarMediaEnded, this);
        titleBarWeakSource_ = obs_source_get_weak_source(videoSrc.get());
    }

    obs_source_media_restart(videoSrc.get());

    // Optional Title Text overlay on top of the video
    if (!slot.titleText.empty()) {
        ObsDataPtr textSettings(obs_data_create());
        ObsDataPtr fontData(obs_data_create());
        if (textSettings && fontData) {
            obs_data_set_string(fontData.get(), "face", "Segoe UI");
            obs_data_set_int(fontData.get(), "size", 56);
            obs_data_set_int(fontData.get(), "flags", OBS_FONT_BOLD);
            obs_data_set_string(fontData.get(), "style", "Bold");

            obs_data_set_obj(textSettings.get(), "font", fontData.get());
            obs_data_set_string(textSettings.get(), "text", slot.titleText.c_str());
            obs_data_set_int(textSettings.get(), "color", 0xFFFFFF);
            obs_data_set_bool(textSettings.get(), "outline", true);
            obs_data_set_int(textSettings.get(), "outline_size", 3);
            obs_data_set_int(textSettings.get(), "outline_color", 0x000000);
            obs_data_set_string(textSettings.get(), "align", "center");
            obs_data_set_string(textSettings.get(), "valign", "center");

            ObsSourcePtr textSrc(obs_get_source_by_name(textSourceName.c_str()));
            if (textSrc) {
                obs_source_update(textSrc.get(), textSettings.get());
            } else {
                textSrc.reset(obs_source_create("text_gdiplus_v3", textSourceName.c_str(),
                                                textSettings.get(), nullptr));
                if (!textSrc) {
                    textSrc.reset(obs_source_create("text_gdiplus_v2", textSourceName.c_str(),
                                                    textSettings.get(), nullptr));
                }
                if (!textSrc) {
                    textSrc.reset(obs_source_create("text_gdiplus", textSourceName.c_str(),
                                                    textSettings.get(), nullptr));
                }
            }

            if (textSrc) {
                obs_sceneitem_t *textItem = obs_scene_find_source(scene, textSourceName.c_str());
                const bool isNewTextItem = (textItem == nullptr);
                if (isNewTextItem) {
                    textItem = obs_scene_add(scene, textSrc.get());
                }
                if (textItem) {
                    if (isNewTextItem) {
                        struct vec2 textPos = {baseW * 0.05f, baseH * 0.78f};
                        struct vec2 textBounds = {baseW * 0.90f, baseH * 0.16f};
                        if (slot.position == TitleBarPosition::TopBar) {
                            textPos = {baseW * 0.05f, baseH * 0.05f};
                            textBounds = {baseW * 0.90f, baseH * 0.14f};
                        } else if (slot.position == TitleBarPosition::Fullscreen) {
                            textPos = {baseW * 0.05f, baseH * 0.80f};
                            textBounds = {baseW * 0.90f, baseH * 0.14f};
                        }

                        obs_sceneitem_set_alignment(textItem, OBS_ALIGN_TOP | OBS_ALIGN_LEFT);
                        obs_sceneitem_set_pos(textItem, &textPos);
                        obs_sceneitem_set_bounds_type(textItem, OBS_BOUNDS_SCALE_INNER);
                        obs_sceneitem_set_bounds_alignment(textItem, OBS_ALIGN_CENTER);
                        obs_sceneitem_set_bounds(textItem, &textBounds);
                        obs_sceneitem_set_order(textItem, OBS_ORDER_MOVE_TOP);
                    }
                    obs_sceneitem_set_visible(textItem, true);

                    if (hasSeparateLiveScene) {
                        obs_sceneitem_t *liveTextItem =
                            obs_scene_find_source(liveScene, textSourceName.c_str());
                        if (!liveTextItem) {
                            liveTextItem = obs_scene_add(liveScene, textSrc.get());
                        }
                        if (liveTextItem) {
                            copySceneItemTransform(textItem, liveTextItem);
                            obs_sceneitem_set_order(liveTextItem, OBS_ORDER_MOVE_TOP);
                            obs_sceneitem_set_visible(liveTextItem, true);
                        }
                    }
                }
            }
        }
    } else {
        obs_sceneitem_t *textItem = obs_scene_find_source(scene, textSourceName.c_str());
        if (textItem) {
            obs_sceneitem_set_visible(textItem, false);
        }
        if (hasSeparateLiveScene) {
            obs_sceneitem_t *liveTextItem =
                obs_scene_find_source(liveScene, textSourceName.c_str());
            if (liveTextItem) {
                obs_sceneitem_set_visible(liveTextItem, false);
            }
        }
    }

    titleBarActiveSceneName_ = resolvedSceneName;
    titleBarActiveVideoSourceName_ = videoSourceName;
    titleBarActiveTextSourceName_ = textSourceName;
    machine_.setActiveTitleBar(index);
    emit stateChanged(machine_.state());
}

void SwitcherController::stopTitleBar()
{
    if (shuttingDown_.load()) {
        return;
    }

    disconnectTitleBarMediaEndedSignal();

    const std::string activeVideo = titleBarActiveVideoSourceName_;
    const std::string activeText = titleBarActiveTextSourceName_;

    if (!activeVideo.empty() || !activeText.empty()) {
        hideTitleBarItems(titleBarActiveSceneName_, activeVideo, activeText);
        if (!activeVideo.empty()) {
            ObsSourcePtr videoSrc(obs_get_source_by_name(activeVideo.c_str()));
            if (videoSrc) {
                obs_source_media_stop(videoSrc.get());
            }
        }
    }

    titleBarActiveSceneName_.clear();
    titleBarActiveVideoSourceName_.clear();
    titleBarActiveTextSourceName_.clear();
    machine_.setActiveTitleBar(-1);
    emit stateChanged(machine_.state());
}

void SwitcherController::quickAddTitleBar(const TitleBarSlot &slot)
{
    machine_.addTitleBar(slot);
    saveConfig();
    emit configChanged(machine_.config());
    emit stateChanged(machine_.state());
}

void SwitcherController::setMode(SwitcherMode mode)
{
    if (machine_.config().mode == mode) {
        return;
    }
    machine_.setMode(mode);
    saveConfig();
    syncFromObs();
    emit configChanged(machine_.config());
    emit stateChanged(machine_.state());
}

void SwitcherController::setPreviewLayout(PreviewLayout layout)
{
    if (machine_.config().previewLayout == layout) {
        return;
    }
    machine_.setPreviewLayout(layout);
    saveConfig();
    emit configChanged(machine_.config());
}

void SwitcherController::setTargetScene(const QString &sceneName)
{
    const std::string utf8 = sceneName.toUtf8().toStdString();
    if (machine_.config().targetSceneName == utf8) {
        return;
    }
    machine_.setTargetSceneName(utf8);
    saveConfig();
    syncFromObs();
    emit configChanged(machine_.config());
    emit stateChanged(machine_.state());
}

void SwitcherController::setTransitionName(const QString &transitionName)
{
    const std::string utf8 = transitionName.toUtf8().toStdString();
    if (machine_.config().transitionName == utf8) {
        return;
    }
    machine_.setTransitionName(utf8);
    saveConfig();
    emit configChanged(machine_.config());
}

void SwitcherController::setTransitionDurationMs(int durationMs)
{
    const int clamped = SwitcherStateMachine::clampDurationMs(durationMs);
    if (machine_.config().transitionDurationMs == clamped) {
        return;
    }
    machine_.setTransitionDurationMs(clamped);
    saveConfig();
    emit configChanged(machine_.config());
}

void SwitcherController::applyConfig(const SwitcherConfig &newConfig)
{
    machine_.setConfig(newConfig);
    saveConfig();
    syncFromObs();
    emit configChanged(machine_.config());
    emit stateChanged(machine_.state());
}

void SwitcherController::syncFromObs()
{
    if (shuttingDown_.load()) {
        return;
    }

    const bool studioActive = obs_frontend_preview_program_mode_active();
    const bool studioChanged = machine_.setStudioMode(studioActive);

    if (machine_.config().mode == SwitcherMode::Scene) {
        ObsSourcePtr programScene(obs_frontend_get_current_scene());
        const char *pgmName = programScene ? obs_source_get_name(programScene.get()) : "";
        machine_.syncExternalProgramScene(pgmName ? pgmName : "");

        if (studioActive) {
            ObsSourcePtr previewScene(obs_frontend_get_current_preview_scene());
            const char *pvwName = previewScene ? obs_source_get_name(previewScene.get()) : "";
            machine_.syncExternalPreviewScene(pvwName ? pvwName : "");
        }
    } else {
        syncSourceModeVisibilityFromObs();
    }

    syncOverlaysFromObs();

    if (studioChanged) {
        emit studioModeChanged(studioActive);
    }
    emit stateChanged(machine_.state());
}

void SwitcherController::dispatchFrontendEvent(int event)
{
    if (event == OBS_FRONTEND_EVENT_EXIT) {
        // OBS_FRONTEND_EVENT_EXIT runs on the UI thread prior to teardown.
        // Shut down synchronously if we are already on the controller's thread.
        if (QThread::currentThread() == thread()) {
            shutdown();
        } else {
            shuttingDown_.store(true);
            QPointer<SwitcherController> self(this);
            QMetaObject::invokeMethod(
                this,
                [self]() {
                    if (self) {
                        self->shutdown();
                    }
                },
                Qt::QueuedConnection);
        }
        return;
    }

    if (shuttingDown_.load()) {
        return;
    }

    // Drop re-entrant scene/preview change notifications triggered synchronously
    // by our own executeAction() calls before queuing them to the Qt main thread.
    if (suppressObsEvents_.load() &&
        (event == OBS_FRONTEND_EVENT_SCENE_CHANGED ||
         event == OBS_FRONTEND_EVENT_PREVIEW_SCENE_CHANGED)) {
        return;
    }

    QPointer<SwitcherController> self(this);
    QMetaObject::invokeMethod(
        this,
        [self, event]() {
            if (self) {
                self->handleFrontendEventOnMainThread(event);
            }
        },
        Qt::QueuedConnection);
}

void SwitcherController::dispatchTitleBarMediaEnded()
{
    if (shuttingDown_.load()) {
        return;
    }

    QPointer<SwitcherController> self(this);
    QMetaObject::invokeMethod(
        this,
        [self]() {
            if (self) {
                self->handleTitleBarMediaEndedOnMainThread();
            }
        },
        Qt::QueuedConnection);
}

void SwitcherController::handleTitleBarMediaEndedOnMainThread()
{
    if (shuttingDown_.load()) {
        return;
    }

    const int idx = machine_.state().activeTitleBarIndex;
    if (machine_.isValidTitleBarIndex(idx) &&
        !machine_.config().titleBars[static_cast<size_t>(idx)].loop) {
        stopTitleBar();
    }
}

void SwitcherController::disconnectTitleBarMediaEndedSignal()
{
    if (!titleBarWeakSource_) {
        return;
    }
    ObsSourcePtr videoSrc(obs_weak_source_get_source(titleBarWeakSource_));
    if (videoSrc) {
        signal_handler_t *sh = obs_source_get_signal_handler(videoSrc.get());
        if (sh) {
            signal_handler_disconnect(sh, "media_ended", onTitleBarMediaEnded, this);
        }
    }
    obs_weak_source_release(titleBarWeakSource_);
    titleBarWeakSource_ = nullptr;
}

void SwitcherController::hideTitleBarItems(const std::string &sceneName,
                                           const std::string &videoSourceName,
                                           const std::string &textSourceName)
{
    auto hideInScene = [&videoSourceName, &textSourceName](obs_scene_t *scene) {
        if (!scene) {
            return;
        }
        if (!videoSourceName.empty()) {
            obs_sceneitem_t *videoItem = obs_scene_find_source(scene, videoSourceName.c_str());
            if (videoItem) {
                obs_sceneitem_set_visible(videoItem, false);
            }
        }
        if (!textSourceName.empty()) {
            obs_sceneitem_t *textItem = obs_scene_find_source(scene, textSourceName.c_str());
            if (textItem) {
                obs_sceneitem_set_visible(textItem, false);
            }
        }
    };

    obs_scene_t *origScene = nullptr;
    ObsSourcePtr sceneSource;
    if (!sceneName.empty()) {
        sceneSource.reset(obs_get_source_by_name(sceneName.c_str()));
    } else {
        sceneSource.reset(obs_frontend_get_current_scene());
    }
    if (sceneSource) {
        origScene = obs_scene_from_source(sceneSource.get());
        hideInScene(origScene);
    }

    // Also hide in Studio Mode's live duplicated Program scene if distinct.
    ObsSourcePtr liveSceneSource = resolveLiveProgramSceneSource();
    if (liveSceneSource) {
        obs_scene_t *liveScene = obs_scene_from_source(liveSceneSource.get());
        if (liveScene && liveScene != origScene) {
            hideInScene(liveScene);
        }
    }
}

void SwitcherController::handleFrontendEventOnMainThread(int event)
{
    if (shuttingDown_.load()) {
        return;
    }

    switch (static_cast<enum obs_frontend_event>(event)) {
    case OBS_FRONTEND_EVENT_SCENE_CHANGED: {
        if (suppressObsEvents_.load() || machine_.config().mode != SwitcherMode::Scene) {
            break;
        }
        ObsSourcePtr cur(obs_frontend_get_current_scene());
        const char *name = cur ? obs_source_get_name(cur.get()) : "";
        const bool pgmChanged = machine_.syncExternalProgramScene(name ? name : "");
        syncOverlaysFromObs();
        if (pgmChanged || !machine_.config().overlays.empty()) {
            emit stateChanged(machine_.state());
        }
        break;
    }
    case OBS_FRONTEND_EVENT_PREVIEW_SCENE_CHANGED: {
        if (suppressObsEvents_.load() || machine_.config().mode != SwitcherMode::Scene) {
            break;
        }
        ObsSourcePtr prev(obs_frontend_get_current_preview_scene());
        const char *name = prev ? obs_source_get_name(prev.get()) : "";
        if (machine_.syncExternalPreviewScene(name ? name : "")) {
            emit stateChanged(machine_.state());
        }
        break;
    }
    case OBS_FRONTEND_EVENT_STUDIO_MODE_ENABLED: {
        const bool changed = machine_.setStudioMode(true);
        if (machine_.config().mode == SwitcherMode::Scene) {
            ObsSourcePtr prev(obs_frontend_get_current_preview_scene());
            const char *name = prev ? obs_source_get_name(prev.get()) : "";
            machine_.syncExternalPreviewScene(name ? name : "");
        }
        if (changed) {
            emit studioModeChanged(true);
        }
        emit stateChanged(machine_.state());
        break;
    }
    case OBS_FRONTEND_EVENT_STUDIO_MODE_DISABLED: {
        const bool changed = machine_.setStudioMode(false);
        if (changed) {
            emit studioModeChanged(false);
        }
        emit stateChanged(machine_.state());
        break;
    }
    case OBS_FRONTEND_EVENT_SCENE_LIST_CHANGED:
    case OBS_FRONTEND_EVENT_TRANSITION_LIST_CHANGED:
    case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED:
    case OBS_FRONTEND_EVENT_FINISHED_LOADING: {
        syncFromObs();
        emit obsListsChanged();
        break;
    }
    case OBS_FRONTEND_EVENT_EXIT:
        shutdown();
        break;
    default:
        break;
    }
}

void SwitcherController::executeAction(const SwitchAction &action)
{
    if (shuttingDown_.load() || action.isNoOp()) {
        return;
    }

    ScopedAtomicBoolFlag guard(suppressObsEvents_);

    switch (action.kind) {
    case SwitchAction::Kind::SetSceneProgram:
        executeSceneProgram(action);
        break;
    case SwitchAction::Kind::SetScenePreview:
        executeScenePreview(action);
        break;
    case SwitchAction::Kind::TriggerSceneTransition:
        executeSceneTransition(action);
        break;
    case SwitchAction::Kind::ApplySourceVisibility:
        executeSourceVisibility(action);
        break;
    case SwitchAction::Kind::None:
        break;
    }
}

void SwitcherController::executeSceneProgram(const SwitchAction &action)
{
    ObsSourcePtr target(obs_get_source_by_name(action.sceneName.c_str()));
    if (!target) {
        blog(LOG_WARNING, "[obs-camera-switcher] Scene not found for CUT: '%s'",
             action.sceneName.c_str());
        return;
    }

    const bool studioActive = obs_frontend_preview_program_mode_active();
    if (studioActive) {
        // In Studio Mode, obs_frontend_set_current_scene cuts directly to Program.
        obs_frontend_set_current_scene(target.get());
        syncObsPreviewFromState();
        return;
    }

    // Outside Studio Mode, temporarily use the Cut transition for an instant hard cut.
    ObsSourcePtr prevTransition(obs_frontend_get_current_transition());
    const int prevDuration = obs_frontend_get_transition_duration();

    ObsFrontendSourceListGuard transitions;
    obs_frontend_get_transitions(&transitions.list);
    obs_source_t *cutTransition = findCutTransition(transitions.list);

    const bool switchedToCut = (cutTransition && cutTransition != prevTransition.get());
    if (switchedToCut) {
        obs_frontend_set_current_transition(cutTransition);
    }

    obs_frontend_set_current_scene(target.get());

    if (switchedToCut && prevTransition) {
        obs_frontend_set_current_transition(prevTransition.get());
        obs_frontend_set_transition_duration(prevDuration);
    }
}

void SwitcherController::executeScenePreview(const SwitchAction &action)
{
    if (!obs_frontend_preview_program_mode_active()) {
        return;
    }

    ObsSourcePtr target(obs_get_source_by_name(action.sceneName.c_str()));
    if (!target) {
        blog(LOG_WARNING, "[obs-camera-switcher] Scene not found for Preview: '%s'",
             action.sceneName.c_str());
        return;
    }

    obs_frontend_set_current_preview_scene(target.get());
}

void SwitcherController::executeSceneTransition(const SwitchAction &action)
{
    ObsSourcePtr target(obs_get_source_by_name(action.sceneName.c_str()));
    if (!target) {
        blog(LOG_WARNING, "[obs-camera-switcher] Scene not found for AUTO transition: '%s'",
             action.sceneName.c_str());
        return;
    }

    setObsTransitionByName(action.transitionName, action.transitionDurationMs);

    if (obs_frontend_preview_program_mode_active()) {
        obs_frontend_set_current_preview_scene(target.get());
        obs_frontend_preview_program_trigger_transition();
    } else {
        obs_frontend_set_current_scene(target.get());
    }
}

void SwitcherController::executeSourceVisibility(const SwitchAction &action)
{
    ObsSourcePtr sceneSource(obs_get_source_by_name(action.sceneName.c_str()));
    if (!sceneSource) {
        blog(LOG_WARNING, "[obs-camera-switcher] Target scene not found in Source Mode: '%s'",
             action.sceneName.c_str());
        return;
    }

    // Borrowed pointer: valid while sceneSource is alive; do not call obs_scene_release.
    obs_scene_t *scene = obs_scene_from_source(sceneSource.get());
    if (!scene) {
        return;
    }

    std::string transitionId;
    if (action.transitionKind == TransitionKind::Auto) {
        transitionId = resolveTransitionIdByName(action.transitionName);
    }

    for (const auto &op : action.sourceOps) {
        obs_sceneitem_t *item =
            obs_scene_find_source_recursive(scene, op.sourceName.c_str());
        if (!item) {
            blog(LOG_WARNING,
                 "[obs-camera-switcher] Source '%s' not found in target scene '%s'",
                 op.sourceName.c_str(), action.sceneName.c_str());
            continue;
        }

        if (op.useTransition && !transitionId.empty()) {
            ObsSourcePtr itemTransition(obs_source_create_private(
                transitionId.c_str(), "obs_camera_switcher_item_transition", nullptr));
            obs_sceneitem_set_transition(item, op.visible, itemTransition.get());
            obs_sceneitem_set_transition_duration(
                item, op.visible, static_cast<uint32_t>(op.transitionDurationMs));
        } else {
            obs_sceneitem_set_transition(item, op.visible, nullptr);
            obs_sceneitem_set_transition_duration(item, op.visible, 0);
        }

        obs_sceneitem_set_visible(item, op.visible);
    }
}

void SwitcherController::syncObsPreviewFromState()
{
    if (!obs_frontend_preview_program_mode_active() ||
        machine_.config().mode != SwitcherMode::Scene) {
        return;
    }

    const int pvwIdx = machine_.state().previewIndex;
    if (!machine_.isValidCameraIndex(pvwIdx)) {
        return;
    }

    const std::string &pvwSceneName =
        machine_.config().cameras[static_cast<size_t>(pvwIdx)].targetName;
    if (pvwSceneName.empty()) {
        return;
    }

    ObsSourcePtr pvwTarget(obs_get_source_by_name(pvwSceneName.c_str()));
    if (pvwTarget) {
        obs_frontend_set_current_preview_scene(pvwTarget.get());
    }
}

void SwitcherController::syncSourceModeVisibilityFromObs()
{
    const SwitcherConfig &cfg = machine_.config();
    if (cfg.mode != SwitcherMode::Source || cfg.targetSceneName.empty()) {
        return;
    }

    ObsSourcePtr sceneSource(obs_get_source_by_name(cfg.targetSceneName.c_str()));
    if (!sceneSource) {
        return;
    }

    obs_scene_t *scene = obs_scene_from_source(sceneSource.get());
    if (!scene) {
        return;
    }

    for (const auto &slot : cfg.cameras) {
        if (slot.targetName.empty()) {
            continue;
        }
        obs_sceneitem_t *item =
            obs_scene_find_source_recursive(scene, slot.targetName.c_str());
        if (item && obs_sceneitem_visible(item)) {
            machine_.syncExternalSourceVisibility(slot.targetName);
            return;
        }
    }

    machine_.syncExternalSourceVisibility("");
}

void SwitcherController::syncOverlaysFromObs()
{
    if (shuttingDown_.load()) {
        return;
    }

    ObsSourcePtr liveSceneSource = resolveLiveProgramSceneSource();
    obs_scene_t *liveScene =
        liveSceneSource ? obs_scene_from_source(liveSceneSource.get()) : nullptr;

    const SwitcherConfig &cfg = machine_.config();
    for (size_t i = 0; i < cfg.overlays.size(); ++i) {
        const OverlaySlot &slot = cfg.overlays[i];
        bool isVisible = false;

        if (!slot.sourceName.empty()) {
            bool checkedLive = false;
            if (liveScene && slot.sceneName.empty()) {
                obs_sceneitem_t *liveItem =
                    obs_scene_find_source_recursive(liveScene, slot.sourceName.c_str());
                if (liveItem) {
                    isVisible = obs_sceneitem_visible(liveItem);
                    checkedLive = true;
                }
            }
            if (!checkedLive) {
                ObsSourcePtr sceneSource = resolveOverlaySceneSource(slot, cfg);
                if (sceneSource) {
                    obs_scene_t *scene = obs_scene_from_source(sceneSource.get());
                    if (scene) {
                        obs_sceneitem_t *item =
                            obs_scene_find_source_recursive(scene, slot.sourceName.c_str());
                        if (item) {
                            isVisible = obs_sceneitem_visible(item);
                        }
                    }
                }
            }
        }

        machine_.setOverlayActive(static_cast<int>(i), isVisible);
    }
}

bool SwitcherController::setObsTransitionByName(const std::string &transitionName, int durationMs)
{
    obs_frontend_set_transition_duration(SwitcherStateMachine::clampDurationMs(durationMs));

    if (transitionName.empty()) {
        return false;
    }

    ObsFrontendSourceListGuard transitions;
    obs_frontend_get_transitions(&transitions.list);

    for (size_t i = 0; i < transitions.list.sources.num; ++i) {
        obs_source_t *tr = transitions.list.sources.array[i];
        if (!tr) {
            continue;
        }
        const char *name = obs_source_get_name(tr);
        if (name && transitionName == name) {
            obs_frontend_set_current_transition(tr);
            return true;
        }
    }
    return false;
}

} // namespace obs_switcher
