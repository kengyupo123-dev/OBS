#pragma once

#include "switcher-types.hpp"

#include <string>

namespace obs_switcher {

// Pure C++17 switching state machine with ZERO OBS or Qt dependencies.
// Translates operator actions and external OBS state changes into deterministic
// SwitchAction commands and updated PVW/PGM tally state.
class SwitcherStateMachine {
public:
    SwitcherStateMachine() = default;
    explicit SwitcherStateMachine(const SwitcherConfig &initialConfig);

    // Configuration management
    void setConfig(const SwitcherConfig &config);
    const SwitcherConfig &config() const { return config_; }
    const SwitcherState &state() const { return state_; }

    void setMode(SwitcherMode mode);
    void setTargetSceneName(const std::string &sceneName);
    void setTransitionName(const std::string &transitionName);
    void setTransitionDurationMs(int durationMs);
    void setAutoSwapPreviewOnCut(bool enabled);
    void setPreviewLayout(PreviewLayout layout);

    // Camera slot management (preserves/adjusts PGM & PVW indices safely)
    void addCamera(const CameraSlot &slot);
    bool removeCamera(int index);
    bool updateCamera(int index, const CameraSlot &slot);
    bool moveCamera(int fromIndex, int toIndex);

    // DSK / Overlay slot management (keeps state_.overlayActive sized to config_.overlays)
    void addOverlay(const OverlaySlot &slot);
    bool removeOverlay(int index);
    bool updateOverlay(int index, const OverlaySlot &slot);
    bool moveOverlay(int fromIndex, int toIndex);
    bool setOverlayActive(int index, bool active);
    bool clearAllOverlaysState();

    // Title Bar (VDO) slot management (preserves/adjusts activeTitleBarIndex safely)
    void addTitleBar(const TitleBarSlot &slot);
    bool removeTitleBar(int index);
    bool updateTitleBar(int index, const TitleBarSlot &slot);
    bool moveTitleBar(int fromIndex, int toIndex);
    bool setActiveTitleBar(int index);

    // Operator actions
    SwitchAction selectPreview(int index);
    SwitchAction cutToProgram(int index);
    SwitchAction executeCut();
    SwitchAction executeAuto();

    // External OBS state synchronization (returns true if state changed)
    bool setStudioMode(bool enabled);
    bool syncExternalProgramScene(const std::string &sceneName);
    bool syncExternalPreviewScene(const std::string &sceneName);
    bool syncExternalSourceVisibility(const std::string &visibleSourceName);

    // Helpers
    bool isValidCameraIndex(int index) const;
    bool isValidOverlayIndex(int index) const;
    bool isValidTitleBarIndex(int index) const;
    int findCameraByTarget(const std::string &targetName) const;
    static int clampDurationMs(int durationMs);

private:
    SwitchAction buildSourceVisibilityAction(int targetIndex, TransitionKind kind) const;
    void clampStateIndices();

    SwitcherConfig config_;
    SwitcherState state_;
};

} // namespace obs_switcher
