#pragma once

#include "switcher-state-machine.hpp"
#include "switcher-types.hpp"

#include <QMetaType>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

#include <atomic>

namespace obs_switcher {

// Qt6 + OBS Studio frontend bridge for the camera switcher.
// Owns a SwitcherStateMachine, persists configuration as JSON via obs_data_t,
// listens to OBS frontend events (marshaling callbacks onto the Qt main thread),
// and executes SwitchAction commands against libobs / obs-frontend-api.
class SwitcherController : public QObject {
    Q_OBJECT

public:
    static constexpr int kTBarMax = 1023; // OBS_TRANSITION_TBAR_MAX (0..1023)

    explicit SwitcherController(QObject *parent = nullptr);
    ~SwitcherController() override;

    // Lifecycle (called from plugin-main.cpp)
    bool initialize();
    void shutdown();

    // Configuration persistence (obs_module_config_path("config.json"))
    bool loadConfig();
    bool saveConfig() const;

    // State & config accessors
    const SwitcherConfig &config() const { return machine_.config(); }
    const SwitcherState &state() const { return machine_.state(); }
    SwitcherMode mode() const { return machine_.config().mode; }
    PreviewLayout previewLayout() const { return machine_.config().previewLayout; }
    int programIndex() const { return machine_.state().programIndex; }
    int previewIndex() const { return machine_.state().previewIndex; }
    bool isStudioModeEnabled() const { return machine_.state().studioModeEnabled; }

    QString cameraTargetName(int index) const;
    QString previewSourceName() const;
    QString programSourceName() const;

    // DSK / Overlay state accessors
    bool isOverlayActive(int index) const;
    QVector<bool> overlayActiveStates() const;

    // OBS object enumeration helpers for UI dropdowns
    QStringList availableScenes() const;
    QStringList availableSourcesInScene(const QString &sceneName) const;
    QStringList availableTransitions() const;

    // Internal trampoline entry point called from OBS frontend callback
    void dispatchFrontendEvent(int event);

public slots:
    // Operator actions
    void selectPreview(int index);
    void cutToProgram(int index);
    void executeCut();
    void executeAuto();

    // T-Bar manual transition controls
    void setTBarPosition(int position);
    void releaseTBar();
    void triggerTBarComplete();

    // DSK / Overlay quick toggles
    void toggleOverlay(int index);
    void setOverlayVisible(int index, bool visible);
    void clearAllOverlays();

    // Configuration mutators (persist automatically and emit configChanged/stateChanged)
    void setMode(obs_switcher::SwitcherMode mode);
    void setPreviewLayout(obs_switcher::PreviewLayout layout);
    void setTargetScene(const QString &sceneName);
    void setTransitionName(const QString &transitionName);
    void setTransitionDurationMs(int durationMs);
    void applyConfig(const obs_switcher::SwitcherConfig &newConfig);

    // Force-sync internal state from current OBS frontend state
    void syncFromObs();

signals:
    void stateChanged(const obs_switcher::SwitcherState &state);
    void configChanged(const obs_switcher::SwitcherConfig &config);
    void obsListsChanged();
    void studioModeChanged(bool enabled);
    void shuttingDown();

private:
    void handleFrontendEventOnMainThread(int event);

    void executeAction(const SwitchAction &action);
    void executeSceneProgram(const SwitchAction &action);
    void executeScenePreview(const SwitchAction &action);
    void executeSceneTransition(const SwitchAction &action);
    void executeSourceVisibility(const SwitchAction &action);

    void syncObsPreviewFromState();
    void syncSourceModeVisibilityFromObs();
    void syncOverlaysFromObs();
    bool setObsTransitionByName(const std::string &transitionName, int durationMs);

    SwitcherStateMachine machine_;
    std::atomic<bool> initialized_{false};
    std::atomic<bool> shuttingDown_{false};
    std::atomic<bool> suppressObsEvents_{false};
};

} // namespace obs_switcher

Q_DECLARE_METATYPE(obs_switcher::SwitcherMode)
Q_DECLARE_METATYPE(obs_switcher::PreviewLayout)
Q_DECLARE_METATYPE(obs_switcher::SwitcherConfig)
Q_DECLARE_METATYPE(obs_switcher::SwitcherState)
