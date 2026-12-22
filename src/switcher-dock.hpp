#pragma once

#include "switcher-types.hpp"

#include <QFrame>
#include <QString>

#include <vector>

class QComboBox;
class QGridLayout;
class QLabel;
class QPushButton;
class QResizeEvent;
class QShortcut;
class QSlider;
class QSpinBox;
class QWidget;

namespace obs_switcher {

class ObsPreviewWidget;
class SwitcherController;

// Broadcast-style (ATEM-inspired) OBS Studio Custom Dock widget.
// Provides live OBS video previews (PVW+PGM monitors or Multiview grid),
// PGM (Program) and PVW (Preview) camera buses with tally highlights,
// DSK / Overlay quick-toggle buttons, CUT / AUTO / T-Bar transition controls,
// mode & target scene selectors, Studio Mode indicator, and SettingsDialog.
class SwitcherDock : public QFrame {
    Q_OBJECT

public:
    explicit SwitcherDock(SwitcherController *controller, QWidget *parent = nullptr);
    ~SwitcherDock() override;

protected:
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void onStateChanged(const obs_switcher::SwitcherState &state);
    void onConfigChanged(const obs_switcher::SwitcherConfig &config);
    void onObsListsChanged();
    void onStudioModeChanged(bool enabled);
    void onShuttingDown();

    void onModeComboChanged(int index);
    void onPreviewLayoutComboChanged(int index);
    void onTargetSceneComboChanged(int index);
    void onTransitionComboChanged(int index);
    void onDurationChanged(int value);
    void onTBarPressed();
    void onTBarValueChanged(int value);
    void onTBarReleased();
    void onQuickAddTitleBar();
    void onOpenSettings();

private:
    struct MultiviewCard {
        QFrame *frame = nullptr;
        ObsPreviewWidget *preview = nullptr;
        QLabel *tallyBadge = nullptr;
        QLabel *nameLabel = nullptr;
    };

    void setupUi();
    void setupShortcuts();
    void connectControllerSignals();

    void refreshAllFromController();
    void refreshObsDropdowns();
    void rebuildCameraBuses();
    void rebuildDskButtons();
    void rebuildTitleBarButtons();
    void rebuildMultiviewCards();
    void clearMultiviewCards();
    void reflowBusGrids(int columns);
    void reflowDskGrid(int columns);
    void reflowTitleBarGrid(int columns);
    void reflowMultiviewGrid(int columns);
    void updatePreviewLayoutVisibility();
    void updatePreviewSources();
    void updateTallyHighlights();
    void updateDskHighlights();
    void updateTitleBarHighlights();
    void updateHeaderControls();
    void updateStudioModeBadge(bool enabled);
    void updateTransitionControls();
    void updateTBarTooltip();
    void snapTBarToRestingEnd();

    int computeColumnCount(int availableWidth) const;
    int computeMultiviewColumnCount(int availableWidth) const;
    QString buildCameraButtonStyle(const CameraSlot &slot,
                                   bool isProgramActive,
                                   bool isPreviewActive) const;
    QString buildDskButtonStyle(const OverlaySlot &slot, bool isActive) const;
    QString buildTitleBarButtonStyle(const TitleBarSlot &slot, bool isPlaying) const;

    SwitcherController *controller_ = nullptr;

    // Header bar widgets
    QComboBox *modeCombo_ = nullptr;
    QComboBox *previewLayoutCombo_ = nullptr;
    QLabel *targetSceneLabel_ = nullptr;
    QComboBox *targetSceneCombo_ = nullptr;
    QLabel *studioBadgeLabel_ = nullptr;
    QPushButton *settingsButton_ = nullptr;

    // Live Video Preview widgets
    QWidget *previewHost_ = nullptr;
    QWidget *pvwPgmContainer_ = nullptr;
    QFrame *pvwMonitorFrame_ = nullptr;
    QLabel *pvwMonitorLabel_ = nullptr;
    ObsPreviewWidget *pvwPreviewWidget_ = nullptr;
    QFrame *pgmMonitorFrame_ = nullptr;
    QLabel *pgmMonitorLabel_ = nullptr;
    ObsPreviewWidget *pgmPreviewWidget_ = nullptr;

    QWidget *multiviewContainer_ = nullptr;
    QGridLayout *multiviewGridLayout_ = nullptr;
    std::vector<MultiviewCard> multiviewCards_;

    // Program (PGM) bus widgets
    QFrame *pgmSection_ = nullptr;
    QLabel *pgmActiveLabel_ = nullptr;
    QWidget *pgmGridContainer_ = nullptr;
    QGridLayout *pgmGridLayout_ = nullptr;
    std::vector<QPushButton *> pgmButtons_;

    // Preview (PVW) bus widgets
    QFrame *pvwSection_ = nullptr;
    QLabel *pvwActiveLabel_ = nullptr;
    QWidget *pvwGridContainer_ = nullptr;
    QGridLayout *pvwGridLayout_ = nullptr;
    std::vector<QPushButton *> pvwButtons_;

    // DSK / Overlays quick-toggle section
    QFrame *dskSection_ = nullptr;
    QPushButton *dskClearAllButton_ = nullptr;
    QLabel *dskEmptyLabel_ = nullptr;
    QWidget *dskGridContainer_ = nullptr;
    QGridLayout *dskGridLayout_ = nullptr;
    std::vector<QPushButton *> dskButtons_;

    // Title Bar (VDO) playback section
    QFrame *titleBarSection_ = nullptr;
    QPushButton *titleBarAddButton_ = nullptr;
    QPushButton *titleBarStopButton_ = nullptr;
    QLabel *titleBarEmptyLabel_ = nullptr;
    QWidget *titleBarGridContainer_ = nullptr;
    QGridLayout *titleBarGridLayout_ = nullptr;
    std::vector<QPushButton *> titleBarButtons_;

    // Empty-state prompt
    QPushButton *emptyStateButton_ = nullptr;

    // Transition controls (CUT, AUTO, T-Bar, Transition, Duration)
    QPushButton *cutButton_ = nullptr;
    QPushButton *autoButton_ = nullptr;
    QSlider *tbarSlider_ = nullptr;
    QLabel *tbarPercentLabel_ = nullptr;
    QComboBox *transitionCombo_ = nullptr;
    QSpinBox *durationSpin_ = nullptr;

    // Dock-scoped keyboard shortcuts
    std::vector<QShortcut *> shortcuts_;

    int currentColumns_ = 4;
    int currentMultiviewColumns_ = 2;
    bool tbarInverted_ = false;
    bool tbarCompletedThisDrag_ = false;
    bool shuttingDown_ = false;
};

} // namespace obs_switcher
