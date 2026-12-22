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
class QPushButton;
class QTableWidget;

namespace obs_switcher {

class SwitcherController;

// Modal configuration dialog for managing camera slots, switching mode,
// target scene (Source Mode), and per-camera accent colors.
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
    void onSave();

private:
    void setupUi();
    void loadFromController();
    void refreshTargetOptions();
    void updateModeVisibility();
    void updateRowButtonsState();

    void appendCameraRow(const CameraSlot &slot);
    CameraSlot readRow(int row) const;
    void swapRows(int rowA, int rowB);
    QStringList currentTargetChoices() const;
    void applyColorToButton(QPushButton *button, const QString &hexColor) const;
    std::string generateSlotId() const;

    SwitcherController *controller_ = nullptr;
    SwitcherConfig workingConfig_;

    QComboBox *modeCombo_ = nullptr;
    QLabel *targetSceneLabel_ = nullptr;
    QComboBox *targetSceneCombo_ = nullptr;
    QCheckBox *autoSwapCheck_ = nullptr;
    QTableWidget *cameraTable_ = nullptr;

    QPushButton *addButton_ = nullptr;
    QPushButton *removeButton_ = nullptr;
    QPushButton *moveUpButton_ = nullptr;
    QPushButton *moveDownButton_ = nullptr;
    QPushButton *saveButton_ = nullptr;
    QPushButton *cancelButton_ = nullptr;
};

} // namespace obs_switcher
