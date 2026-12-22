#pragma once

#include "switcher-types.hpp"

#include <QDialog>
#include <QString>
#include <QStringList>

#include <string>
#include <vector>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QTableWidget;
class QTabWidget;

namespace obs_switcher {

class SwitcherController;

// Modal configuration dialog with tabs for Cameras (mode, target scene,
// preview layout, camera slots) and DSK / Overlays (overlay toggle slots).
class SettingsDialog : public QDialog {
    Q_OBJECT

public:
    explicit SettingsDialog(SwitcherController *controller, QWidget *parent = nullptr);
    ~SettingsDialog() override = default;

private slots:
    void onModeChanged(int index);
    void onTargetSceneChanged(int index);
    void onAddCamera();
    void onRemoveCamera();
    void onMoveUp();
    void onMoveDown();

    void onAddOverlay();
    void onRemoveOverlay();
    void onMoveOverlayUp();
    void onMoveOverlayDown();

    void onAddTitleBar();
    void onRemoveTitleBar();
    void onMoveTitleBarUp();
    void onMoveTitleBarDown();
    void onTitleBarSelectionChanged(int row);
    void onTitleBarEditorChanged();
    void onBrowseTitleBarVideo();

    void onSave();

private:
    void setupUi();
    QWidget *createCamerasTab();
    QWidget *createOverlaysTab();
    QWidget *createTitleBarsTab();

    void loadFromController();
    void refreshTargetOptions();
    void refreshOverlaySourceChoicesForRow(int row);
    void updateModeVisibility();
    void updateRowButtonsState();
    void updateOverlayButtonsState();
    void updateTitleBarButtonsState();
    void loadTitleBarIntoEditor(int row);

    void appendCameraRow(const CameraSlot &slot);
    CameraSlot readCameraRow(int row) const;
    void swapCameraRows(int rowA, int rowB);
    QStringList currentTargetChoices() const;

    void appendOverlayRow(const OverlaySlot &slot);
    OverlaySlot readOverlayRow(int row) const;
    void swapOverlayRows(int rowA, int rowB);
    QStringList overlaySourceChoicesForScene(const QString &sceneName) const;

    void applyColorToButton(QPushButton *button, const QString &hexColor) const;
    std::string generateSlotId(const char *prefix) const;

    SwitcherController *controller_ = nullptr;
    SwitcherConfig workingConfig_;

    QTabWidget *tabWidget_ = nullptr;

    // Cameras tab widgets
    QComboBox *modeCombo_ = nullptr;
    QLabel *targetSceneLabel_ = nullptr;
    QComboBox *targetSceneCombo_ = nullptr;
    QComboBox *previewLayoutCombo_ = nullptr;
    QCheckBox *autoSwapCheck_ = nullptr;
    QTableWidget *cameraTable_ = nullptr;

    QPushButton *addButton_ = nullptr;
    QPushButton *removeButton_ = nullptr;
    QPushButton *moveUpButton_ = nullptr;
    QPushButton *moveDownButton_ = nullptr;

    // Overlays tab widgets
    QTableWidget *overlayTable_ = nullptr;
    QPushButton *addOverlayButton_ = nullptr;
    QPushButton *removeOverlayButton_ = nullptr;
    QPushButton *moveOverlayUpButton_ = nullptr;
    QPushButton *moveOverlayDownButton_ = nullptr;

    // Title Bar (VDO) tab widgets
    std::vector<TitleBarSlot> workingTitleBars_;
    QListWidget *titleBarList_ = nullptr;
    QPushButton *addTitleBarButton_ = nullptr;
    QPushButton *removeTitleBarButton_ = nullptr;
    QPushButton *moveTitleBarUpButton_ = nullptr;
    QPushButton *moveTitleBarDownButton_ = nullptr;
    QWidget *titleBarEditorHost_ = nullptr;
    QLineEdit *tbLabelEdit_ = nullptr;
    QLineEdit *tbVideoPathEdit_ = nullptr;
    QPushButton *tbBrowseButton_ = nullptr;
    QLineEdit *tbTitleTextEdit_ = nullptr;
    QComboBox *tbPositionCombo_ = nullptr;
    QCheckBox *tbLoopCheck_ = nullptr;
    QPushButton *tbColorButton_ = nullptr;
    QPushButton *tbClearColorButton_ = nullptr;

    // Dialog footer buttons
    QPushButton *saveButton_ = nullptr;
    QPushButton *cancelButton_ = nullptr;
};

} // namespace obs_switcher
