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
class QSpinBox;
class QWidget;

namespace obs_switcher {

class SwitcherController;

// Broadcast-style (ATEM-inspired) OBS Studio Custom Dock widget.
// Provides PGM (Program) and PVW (Preview) camera buses with tally highlights,
// CUT / AUTO transition controls, mode & target scene selectors, Studio Mode
// indicator, and quick access to SettingsDialog.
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

    void onModeComboChanged(int index);
    void onTargetSceneComboChanged(int index);
    void onTransitionComboChanged(int index);
    void onDurationChanged(int value);
    void onOpenSettings();

private:
    void setupUi();
    void setupShortcuts();
    void connectControllerSignals();

    void refreshAllFromController();
    void refreshObsDropdowns();
    void rebuildCameraBuses();
    void reflowBusGrids(int columns);
    void updateTallyHighlights();
    void updateHeaderControls();
    void updateStudioModeBadge(bool enabled);
    void updateTransitionControls();

    int computeColumnCount(int availableWidth) const;
    QString buildCameraButtonStyle(const CameraSlot &slot,
                                   bool isProgramActive,
                                   bool isPreviewActive) const;

    SwitcherController *controller_ = nullptr;

    // Header bar widgets
    QComboBox *modeCombo_ = nullptr;
    QLabel *targetSceneLabel_ = nullptr;
    QComboBox *targetSceneCombo_ = nullptr;
    QLabel *studioBadgeLabel_ = nullptr;
    QPushButton *settingsButton_ = nullptr;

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

    // Empty-state prompt
    QPushButton *emptyStateButton_ = nullptr;

    // Transition controls
    QPushButton *cutButton_ = nullptr;
    QPushButton *autoButton_ = nullptr;
    QComboBox *transitionCombo_ = nullptr;
    QSpinBox *durationSpin_ = nullptr;

    // Dock-scoped keyboard shortcuts
    std::vector<QShortcut *> shortcuts_;

    int currentColumns_ = 4;
};

} // namespace obs_switcher
