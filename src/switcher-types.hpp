#pragma once

#include <string>
#include <vector>

namespace obs_switcher {

constexpr int kMinTransitionDurationMs = 50;
constexpr int kMaxTransitionDurationMs = 10000;
constexpr int kDefaultTransitionDurationMs = 300;

enum class SwitcherMode {
    Scene = 0,
    Source = 1
};

enum class TransitionKind {
    Cut = 0,
    Auto = 1
};

enum class PreviewLayout {
    Off = 0,
    PvwPgm = 1,
    Multiview = 2
};

struct CameraSlot {
    std::string id;
    std::string label;
    std::string targetName;  // OBS Scene name (Scene Mode) or Source name (Source Mode)
    std::string accentColor; // Optional hex color string, e.g. "#E53935" (empty = default)

    bool operator==(const CameraSlot &other) const {
        return id == other.id &&
               label == other.label &&
               targetName == other.targetName &&
               accentColor == other.accentColor;
    }

    bool operator!=(const CameraSlot &other) const {
        return !(*this == other);
    }
};

struct SwitcherConfig {
    SwitcherMode mode = SwitcherMode::Scene;
    std::string targetSceneName; // Used in Source Mode: OBS Scene holding camera sources
    std::vector<CameraSlot> cameras;
    std::string transitionName = "Fade";
    int transitionDurationMs = kDefaultTransitionDurationMs;
    bool autoSwapPreviewOnCut = true;
    PreviewLayout previewLayout = PreviewLayout::PvwPgm;

    bool operator==(const SwitcherConfig &other) const {
        return mode == other.mode &&
               targetSceneName == other.targetSceneName &&
               cameras == other.cameras &&
               transitionName == other.transitionName &&
               transitionDurationMs == other.transitionDurationMs &&
               autoSwapPreviewOnCut == other.autoSwapPreviewOnCut &&
               previewLayout == other.previewLayout;
    }

    bool operator!=(const SwitcherConfig &other) const {
        return !(*this == other);
    }
};

struct SwitcherState {
    int programIndex = -1; // Index into SwitcherConfig::cameras, or -1 if none/unmapped
    int previewIndex = -1; // Index into SwitcherConfig::cameras, or -1 if none/unmapped
    bool studioModeEnabled = false;

    bool operator==(const SwitcherState &other) const {
        return programIndex == other.programIndex &&
               previewIndex == other.previewIndex &&
               studioModeEnabled == other.studioModeEnabled;
    }

    bool operator!=(const SwitcherState &other) const {
        return !(*this == other);
    }
};

struct SourceVisibilityOp {
    std::string sourceName;
    bool visible = false;
    bool useTransition = false;
    std::string transitionName;
    int transitionDurationMs = kDefaultTransitionDurationMs;

    bool operator==(const SourceVisibilityOp &other) const {
        return sourceName == other.sourceName &&
               visible == other.visible &&
               useTransition == other.useTransition &&
               transitionName == other.transitionName &&
               transitionDurationMs == other.transitionDurationMs;
    }

    bool operator!=(const SourceVisibilityOp &other) const {
        return !(*this == other);
    }
};

struct SwitchAction {
    enum class Kind {
        None = 0,
        SetSceneProgram,
        SetScenePreview,
        TriggerSceneTransition,
        ApplySourceVisibility
    };

    Kind kind = Kind::None;
    TransitionKind transitionKind = TransitionKind::Cut;
    std::string sceneName;      // Target scene (Scene Mode) or container scene (Source Mode)
    std::string transitionName; // Transition name (for AUTO)
    int transitionDurationMs = 0;
    bool requiresStudioMode = false;
    std::vector<SourceVisibilityOp> sourceOps; // Ordered visibility ops for Source Mode

    bool isNoOp() const {
        return kind == Kind::None;
    }
};

} // namespace obs_switcher
