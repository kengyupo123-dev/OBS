#include "switcher-state-machine.hpp"

#include <algorithm>
#include <unordered_set>
#include <utility>

namespace obs_switcher {

SwitcherStateMachine::SwitcherStateMachine(const SwitcherConfig &initialConfig)
{
    setConfig(initialConfig);
}

int SwitcherStateMachine::clampDurationMs(int durationMs)
{
    return std::clamp(durationMs, kMinTransitionDurationMs, kMaxTransitionDurationMs);
}

void SwitcherStateMachine::setConfig(const SwitcherConfig &config)
{
    const bool modeChanged = (config_.mode != config.mode);
    const bool targetSceneChanged = (config_.targetSceneName != config.targetSceneName);

    config_ = config;
    config_.transitionDurationMs = clampDurationMs(config_.transitionDurationMs);

    if (modeChanged || (config_.mode == SwitcherMode::Source && targetSceneChanged)) {
        state_.programIndex = -1;
        state_.previewIndex = -1;
    } else {
        clampStateIndices();
    }

    state_.overlayActive.assign(config_.overlays.size(), false);
    if (!isValidTitleBarIndex(state_.activeTitleBarIndex)) {
        state_.activeTitleBarIndex = -1;
    }
}

void SwitcherStateMachine::setMode(SwitcherMode mode)
{
    if (config_.mode == mode) {
        return;
    }
    config_.mode = mode;
    state_.programIndex = -1;
    state_.previewIndex = -1;
}

void SwitcherStateMachine::setTargetSceneName(const std::string &sceneName)
{
    if (config_.targetSceneName == sceneName) {
        return;
    }
    config_.targetSceneName = sceneName;
    if (config_.mode == SwitcherMode::Source) {
        state_.programIndex = -1;
        state_.previewIndex = -1;
    }
}

void SwitcherStateMachine::setTransitionName(const std::string &transitionName)
{
    config_.transitionName = transitionName;
}

void SwitcherStateMachine::setTransitionDurationMs(int durationMs)
{
    config_.transitionDurationMs = clampDurationMs(durationMs);
}

void SwitcherStateMachine::setAutoSwapPreviewOnCut(bool enabled)
{
    config_.autoSwapPreviewOnCut = enabled;
}

void SwitcherStateMachine::setPreviewLayout(PreviewLayout layout)
{
    config_.previewLayout = layout;
}

void SwitcherStateMachine::addCamera(const CameraSlot &slot)
{
    config_.cameras.push_back(slot);
}

bool SwitcherStateMachine::removeCamera(int index)
{
    if (!isValidCameraIndex(index)) {
        return false;
    }

    config_.cameras.erase(config_.cameras.begin() + index);

    if (state_.programIndex == index) {
        state_.programIndex = -1;
    } else if (state_.programIndex > index) {
        --state_.programIndex;
    }

    if (state_.previewIndex == index) {
        state_.previewIndex = -1;
    } else if (state_.previewIndex > index) {
        --state_.previewIndex;
    }

    return true;
}

bool SwitcherStateMachine::updateCamera(int index, const CameraSlot &slot)
{
    if (!isValidCameraIndex(index)) {
        return false;
    }
    config_.cameras[static_cast<size_t>(index)] = slot;
    return true;
}

bool SwitcherStateMachine::moveCamera(int fromIndex, int toIndex)
{
    if (!isValidCameraIndex(fromIndex) || !isValidCameraIndex(toIndex)) {
        return false;
    }
    if (fromIndex == toIndex) {
        return true;
    }

    CameraSlot moved = std::move(config_.cameras[static_cast<size_t>(fromIndex)]);
    config_.cameras.erase(config_.cameras.begin() + fromIndex);
    config_.cameras.insert(config_.cameras.begin() + toIndex, std::move(moved));

    auto adjustIndex = [fromIndex, toIndex](int &idx) {
        if (idx < 0) {
            return;
        }
        if (idx == fromIndex) {
            idx = toIndex;
        } else if (fromIndex < toIndex && idx > fromIndex && idx <= toIndex) {
            --idx;
        } else if (toIndex < fromIndex && idx >= toIndex && idx < fromIndex) {
            ++idx;
        }
    };

    adjustIndex(state_.programIndex);
    adjustIndex(state_.previewIndex);
    return true;
}

void SwitcherStateMachine::addOverlay(const OverlaySlot &slot)
{
    config_.overlays.push_back(slot);
    state_.overlayActive.push_back(false);
}

bool SwitcherStateMachine::removeOverlay(int index)
{
    if (!isValidOverlayIndex(index)) {
        return false;
    }
    config_.overlays.erase(config_.overlays.begin() + index);
    if (static_cast<size_t>(index) < state_.overlayActive.size()) {
        state_.overlayActive.erase(state_.overlayActive.begin() + index);
    }
    return true;
}

bool SwitcherStateMachine::updateOverlay(int index, const OverlaySlot &slot)
{
    if (!isValidOverlayIndex(index)) {
        return false;
    }
    config_.overlays[static_cast<size_t>(index)] = slot;
    return true;
}

bool SwitcherStateMachine::moveOverlay(int fromIndex, int toIndex)
{
    if (!isValidOverlayIndex(fromIndex) || !isValidOverlayIndex(toIndex)) {
        return false;
    }
    if (fromIndex == toIndex) {
        return true;
    }

    OverlaySlot movedSlot = std::move(config_.overlays[static_cast<size_t>(fromIndex)]);
    config_.overlays.erase(config_.overlays.begin() + fromIndex);
    config_.overlays.insert(config_.overlays.begin() + toIndex, std::move(movedSlot));

    if (state_.overlayActive.size() == config_.overlays.size()) {
        const bool movedActive = state_.overlayActive[static_cast<size_t>(fromIndex)];
        state_.overlayActive.erase(state_.overlayActive.begin() + fromIndex);
        state_.overlayActive.insert(state_.overlayActive.begin() + toIndex, movedActive);
    } else {
        state_.overlayActive.assign(config_.overlays.size(), false);
    }
    return true;
}

bool SwitcherStateMachine::setOverlayActive(int index, bool active)
{
    if (!isValidOverlayIndex(index)) {
        return false;
    }
    if (state_.overlayActive.size() != config_.overlays.size()) {
        state_.overlayActive.assign(config_.overlays.size(), false);
    }
    const size_t idx = static_cast<size_t>(index);
    if (state_.overlayActive[idx] == active) {
        return false;
    }
    state_.overlayActive[idx] = active;
    return true;
}

bool SwitcherStateMachine::clearAllOverlaysState()
{
    if (state_.overlayActive.size() != config_.overlays.size()) {
        state_.overlayActive.assign(config_.overlays.size(), false);
        return false;
    }
    bool changed = false;
    for (size_t i = 0; i < state_.overlayActive.size(); ++i) {
        if (state_.overlayActive[i]) {
            state_.overlayActive[i] = false;
            changed = true;
        }
    }
    return changed;
}

void SwitcherStateMachine::addTitleBar(const TitleBarSlot &slot)
{
    config_.titleBars.push_back(slot);
}

bool SwitcherStateMachine::removeTitleBar(int index)
{
    if (!isValidTitleBarIndex(index)) {
        return false;
    }
    config_.titleBars.erase(config_.titleBars.begin() + index);
    if (state_.activeTitleBarIndex == index) {
        state_.activeTitleBarIndex = -1;
    } else if (state_.activeTitleBarIndex > index) {
        --state_.activeTitleBarIndex;
    }
    return true;
}

bool SwitcherStateMachine::updateTitleBar(int index, const TitleBarSlot &slot)
{
    if (!isValidTitleBarIndex(index)) {
        return false;
    }
    config_.titleBars[static_cast<size_t>(index)] = slot;
    return true;
}

bool SwitcherStateMachine::moveTitleBar(int fromIndex, int toIndex)
{
    if (!isValidTitleBarIndex(fromIndex) || !isValidTitleBarIndex(toIndex)) {
        return false;
    }
    if (fromIndex == toIndex) {
        return true;
    }

    TitleBarSlot moved = std::move(config_.titleBars[static_cast<size_t>(fromIndex)]);
    config_.titleBars.erase(config_.titleBars.begin() + fromIndex);
    config_.titleBars.insert(config_.titleBars.begin() + toIndex, std::move(moved));

    int &idx = state_.activeTitleBarIndex;
    if (idx >= 0) {
        if (idx == fromIndex) {
            idx = toIndex;
        } else if (fromIndex < toIndex && idx > fromIndex && idx <= toIndex) {
            --idx;
        } else if (toIndex < fromIndex && idx >= toIndex && idx < fromIndex) {
            ++idx;
        }
    }
    return true;
}

bool SwitcherStateMachine::setActiveTitleBar(int index)
{
    if (index != -1 && !isValidTitleBarIndex(index)) {
        return false;
    }
    if (state_.activeTitleBarIndex == index) {
        return false;
    }
    state_.activeTitleBarIndex = index;
    return true;
}

SwitchAction SwitcherStateMachine::selectPreview(int index)
{
    if (!isValidCameraIndex(index)) {
        return {};
    }

    state_.previewIndex = index;

    if (config_.mode == SwitcherMode::Scene && state_.studioModeEnabled) {
        const std::string &targetScene = config_.cameras[static_cast<size_t>(index)].targetName;
        if (targetScene.empty()) {
            return {};
        }
        SwitchAction action;
        action.kind = SwitchAction::Kind::SetScenePreview;
        action.transitionKind = TransitionKind::Cut;
        action.sceneName = targetScene;
        action.requiresStudioMode = true;
        return action;
    }

    // In non-Studio Scene Mode or Source Mode, preview is tracked in software.
    return {};
}

SwitchAction SwitcherStateMachine::cutToProgram(int index)
{
    if (!isValidCameraIndex(index)) {
        return {};
    }

    const CameraSlot &slot = config_.cameras[static_cast<size_t>(index)];
    if (slot.targetName.empty()) {
        return {};
    }
    if (config_.mode == SwitcherMode::Source && config_.targetSceneName.empty()) {
        return {};
    }

    const int oldProgram = state_.programIndex;
    state_.programIndex = index;
    if (config_.autoSwapPreviewOnCut && oldProgram >= 0 && oldProgram != index &&
        state_.previewIndex == index) {
        state_.previewIndex = oldProgram;
    }

    if (config_.mode == SwitcherMode::Scene) {
        SwitchAction action;
        action.kind = SwitchAction::Kind::SetSceneProgram;
        action.transitionKind = TransitionKind::Cut;
        action.sceneName = slot.targetName;
        action.transitionName = "Cut";
        action.transitionDurationMs = 0;
        action.requiresStudioMode = state_.studioModeEnabled;
        return action;
    }

    return buildSourceVisibilityAction(index, TransitionKind::Cut);
}

SwitchAction SwitcherStateMachine::executeCut()
{
    if (!isValidCameraIndex(state_.previewIndex)) {
        return {};
    }
    if (state_.previewIndex == state_.programIndex) {
        return {};
    }

    const int targetIndex = state_.previewIndex;
    const CameraSlot &slot = config_.cameras[static_cast<size_t>(targetIndex)];
    if (slot.targetName.empty()) {
        return {};
    }
    if (config_.mode == SwitcherMode::Source && config_.targetSceneName.empty()) {
        return {};
    }

    const int oldProgram = state_.programIndex;
    state_.programIndex = targetIndex;
    if (config_.autoSwapPreviewOnCut && oldProgram >= 0 && oldProgram != targetIndex) {
        state_.previewIndex = oldProgram;
    }

    if (config_.mode == SwitcherMode::Scene) {
        SwitchAction action;
        action.kind = SwitchAction::Kind::SetSceneProgram;
        action.transitionKind = TransitionKind::Cut;
        action.sceneName = slot.targetName;
        action.transitionName = "Cut";
        action.transitionDurationMs = 0;
        action.requiresStudioMode = state_.studioModeEnabled;
        return action;
    }

    return buildSourceVisibilityAction(targetIndex, TransitionKind::Cut);
}

SwitchAction SwitcherStateMachine::executeAuto()
{
    if (!isValidCameraIndex(state_.previewIndex)) {
        return {};
    }
    if (state_.previewIndex == state_.programIndex) {
        return {};
    }

    const int targetIndex = state_.previewIndex;
    const CameraSlot &slot = config_.cameras[static_cast<size_t>(targetIndex)];
    if (slot.targetName.empty()) {
        return {};
    }
    if (config_.mode == SwitcherMode::Source && config_.targetSceneName.empty()) {
        return {};
    }

    const int oldProgram = state_.programIndex;
    state_.programIndex = targetIndex;
    if (config_.autoSwapPreviewOnCut && oldProgram >= 0 && oldProgram != targetIndex) {
        state_.previewIndex = oldProgram;
    }

    if (config_.mode == SwitcherMode::Scene) {
        SwitchAction action;
        action.kind = SwitchAction::Kind::TriggerSceneTransition;
        action.transitionKind = TransitionKind::Auto;
        action.sceneName = slot.targetName;
        action.transitionName = config_.transitionName;
        action.transitionDurationMs = config_.transitionDurationMs;
        action.requiresStudioMode = state_.studioModeEnabled;
        return action;
    }

    return buildSourceVisibilityAction(targetIndex, TransitionKind::Auto);
}

bool SwitcherStateMachine::setStudioMode(bool enabled)
{
    if (state_.studioModeEnabled == enabled) {
        return false;
    }
    state_.studioModeEnabled = enabled;
    return true;
}

bool SwitcherStateMachine::syncExternalProgramScene(const std::string &sceneName)
{
    if (config_.mode != SwitcherMode::Scene) {
        return false;
    }
    const int idx = findCameraByTarget(sceneName);
    if (state_.programIndex == idx) {
        return false;
    }
    state_.programIndex = idx;
    return true;
}

bool SwitcherStateMachine::syncExternalPreviewScene(const std::string &sceneName)
{
    if (config_.mode != SwitcherMode::Scene) {
        return false;
    }
    const int idx = findCameraByTarget(sceneName);
    if (state_.previewIndex == idx) {
        return false;
    }
    state_.previewIndex = idx;
    return true;
}

bool SwitcherStateMachine::syncExternalSourceVisibility(const std::string &visibleSourceName)
{
    if (config_.mode != SwitcherMode::Source) {
        return false;
    }
    const int idx = findCameraByTarget(visibleSourceName);
    if (state_.programIndex == idx) {
        return false;
    }
    state_.programIndex = idx;
    return true;
}

bool SwitcherStateMachine::isValidCameraIndex(int index) const
{
    return index >= 0 && static_cast<size_t>(index) < config_.cameras.size();
}

bool SwitcherStateMachine::isValidOverlayIndex(int index) const
{
    return index >= 0 && static_cast<size_t>(index) < config_.overlays.size();
}

bool SwitcherStateMachine::isValidTitleBarIndex(int index) const
{
    return index >= 0 && static_cast<size_t>(index) < config_.titleBars.size();
}

int SwitcherStateMachine::findCameraByTarget(const std::string &targetName) const
{
    if (targetName.empty()) {
        return -1;
    }
    for (size_t i = 0; i < config_.cameras.size(); ++i) {
        if (config_.cameras[i].targetName == targetName) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

SwitchAction SwitcherStateMachine::buildSourceVisibilityAction(int targetIndex,
                                                               TransitionKind kind) const
{
    SwitchAction action;
    action.kind = SwitchAction::Kind::ApplySourceVisibility;
    action.transitionKind = kind;
    action.sceneName = config_.targetSceneName;

    const bool useTransition = (kind == TransitionKind::Auto);
    action.transitionName = useTransition ? config_.transitionName : "";
    action.transitionDurationMs = useTransition ? config_.transitionDurationMs : 0;

    const std::string &targetSource = config_.cameras[static_cast<size_t>(targetIndex)].targetName;

    // Enable target source first to prevent a black frame during atomic switch.
    SourceVisibilityOp showOp;
    showOp.sourceName = targetSource;
    showOp.visible = true;
    showOp.useTransition = useTransition;
    showOp.transitionName = action.transitionName;
    showOp.transitionDurationMs = action.transitionDurationMs;
    action.sourceOps.push_back(std::move(showOp));

    std::unordered_set<std::string> seen;
    seen.insert(targetSource);

    for (size_t i = 0; i < config_.cameras.size(); ++i) {
        const std::string &src = config_.cameras[i].targetName;
        if (src.empty() || !seen.insert(src).second) {
            continue;
        }
        SourceVisibilityOp hideOp;
        hideOp.sourceName = src;
        hideOp.visible = false;
        hideOp.useTransition = useTransition;
        hideOp.transitionName = action.transitionName;
        hideOp.transitionDurationMs = action.transitionDurationMs;
        action.sourceOps.push_back(std::move(hideOp));
    }

    return action;
}

void SwitcherStateMachine::clampStateIndices()
{
    if (!isValidCameraIndex(state_.programIndex)) {
        state_.programIndex = -1;
    }
    if (!isValidCameraIndex(state_.previewIndex)) {
        state_.previewIndex = -1;
    }
}

} // namespace obs_switcher
