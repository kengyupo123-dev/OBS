#include "settings-dialog.hpp"
#include "switcher-controller.hpp"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QColor>
#include <QColorDialog>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QUuid>
#include <QVBoxLayout>
#include <QWidget>

namespace obs_switcher {

namespace {

constexpr int kColLabel = 0;
constexpr int kColTarget = 1;
constexpr int kColColor = 2;

const char *kColorProp = "accentHexColor";
const char *kSlotIdProp = "cameraSlotId";

QString buildDialogStylesheet() {
    return QStringLiteral(
        "QDialog {"
        "  background-color: #1e2127;"
        "  color: #e6e8ec;"
        "}"
        "QGroupBox {"
        "  border: 1px solid #343942;"
        "  border-radius: 6px;"
        "  margin-top: 10px;"
        "  padding-top: 10px;"
        "  font-weight: 600;"
        "  color: #cfd5df;"
        "}"
        "QGroupBox::title {"
        "  subcontrol-origin: margin;"
        "  left: 10px;"
        "  padding: 0 6px;"
        "}"
        "QLabel, QCheckBox {"
        "  color: #dfe3ea;"
        "}"
        "QComboBox, QLineEdit {"
        "  background-color: #272b33;"
        "  color: #f0f2f5;"
        "  border: 1px solid #3c424e;"
        "  border-radius: 4px;"
        "  padding: 4px 8px;"
        "  min-height: 22px;"
        "}"
        "QComboBox:focus, QLineEdit:focus {"
        "  border-color: #5b9bd5;"
        "}"
        "QTableWidget {"
        "  background-color: #181a1f;"
        "  alternate-background-color: #20232a;"
        "  color: #eceff4;"
        "  border: 1px solid #343942;"
        "  border-radius: 4px;"
        "  gridline-color: #2c3039;"
        "  selection-background-color: #2f435a;"
        "}"
        "QHeaderView::section {"
        "  background-color: #252932;"
        "  color: #c7cdd8;"
        "  border: none;"
        "  border-bottom: 1px solid #343942;"
        "  border-right: 1px solid #2e333d;"
        "  padding: 6px 8px;"
        "  font-weight: 600;"
        "}"
        "QPushButton {"
        "  background-color: #2d323c;"
        "  color: #e8ebf0;"
        "  border: 1px solid #414856;"
        "  border-radius: 4px;"
        "  padding: 5px 12px;"
        "  font-weight: 600;"
        "}"
        "QPushButton:hover {"
        "  background-color: #383e4b;"
        "  border-color: #566073;"
        "}"
        "QPushButton:pressed {"
        "  background-color: #232730;"
        "}"
        "QPushButton:disabled {"
        "  background-color: #22252c;"
        "  color: #6b7280;"
        "  border-color: #2e323b;"
        "}"
        "QPushButton#saveButton {"
        "  background-color: #2563eb;"
        "  border-color: #3b82f6;"
        "  color: #ffffff;"
        "}"
        "QPushButton#saveButton:hover {"
        "  background-color: #1d4ed8;"
        "}"
    );
}

} // namespace

SettingsDialog::SettingsDialog(SwitcherController *controller, QWidget *parent)
    : QDialog(parent), controller_(controller) {
    setWindowTitle(tr("Camera Switcher Settings"));
    setMinimumSize(640, 460);
    resize(700, 520);
    setModal(true);

    setupUi();
    loadFromController();
}

void SettingsDialog::setupUi() {
    setStyleSheet(buildDialogStylesheet());

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(14, 14, 14, 14);
    rootLayout->setSpacing(12);

    // General switching mode settings
    auto *generalGroup = new QGroupBox(tr("Switcher Mode"), this);
    auto *formLayout = new QFormLayout(generalGroup);
    formLayout->setContentsMargins(12, 12, 12, 12);
    formLayout->setSpacing(8);

    modeCombo_ = new QComboBox(generalGroup);
    modeCombo_->addItem(tr("Scene Mode (each camera is an OBS Scene)"),
                        static_cast<int>(SwitcherMode::Scene));
    modeCombo_->addItem(tr("Source Mode (camera sources inside one OBS Scene)"),
                        static_cast<int>(SwitcherMode::Source));
    formLayout->addRow(tr("Mode:"), modeCombo_);

    targetSceneLabel_ = new QLabel(tr("Target Scene:"), generalGroup);
    targetSceneCombo_ = new QComboBox(generalGroup);
    targetSceneCombo_->setEditable(false);
    formLayout->addRow(targetSceneLabel_, targetSceneCombo_);

    autoSwapCheck_ = new QCheckBox(
        tr("Auto-swap Preview and Program on CUT / AUTO"), generalGroup);
    formLayout->addRow(QString(), autoSwapCheck_);

    rootLayout->addWidget(generalGroup);

    // Camera slots table + action buttons
    auto *camerasGroup = new QGroupBox(tr("Camera Slots"), this);
    auto *camerasLayout = new QVBoxLayout(camerasGroup);
    camerasLayout->setContentsMargins(12, 12, 12, 12);
    camerasLayout->setSpacing(8);

    cameraTable_ = new QTableWidget(0, 3, camerasGroup);
    cameraTable_->setHorizontalHeaderLabels(
        {tr("Label"), tr("Scene / Source"), tr("Accent Color")});
    cameraTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    cameraTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    cameraTable_->setAlternatingRowColors(true);
    cameraTable_->verticalHeader()->setVisible(true);
    cameraTable_->verticalHeader()->setDefaultSectionSize(36);
    cameraTable_->horizontalHeader()->setStretchLastSection(false);
    cameraTable_->horizontalHeader()->setSectionResizeMode(
        kColLabel, QHeaderView::Stretch);
    cameraTable_->horizontalHeader()->setSectionResizeMode(
        kColTarget, QHeaderView::Stretch);
    cameraTable_->horizontalHeader()->setSectionResizeMode(
        kColColor, QHeaderView::Fixed);
    cameraTable_->setColumnWidth(kColColor, 150);

    camerasLayout->addWidget(cameraTable_, 1);

    auto *toolbarLayout = new QHBoxLayout();
    toolbarLayout->setSpacing(8);

    addButton_ = new QPushButton(tr("+ Add Camera"), camerasGroup);
    removeButton_ = new QPushButton(tr("Remove"), camerasGroup);
    moveUpButton_ = new QPushButton(tr("Move Up"), camerasGroup);
    moveDownButton_ = new QPushButton(tr("Move Down"), camerasGroup);

    toolbarLayout->addWidget(addButton_);
    toolbarLayout->addWidget(removeButton_);
    toolbarLayout->addStretch(1);
    toolbarLayout->addWidget(moveUpButton_);
    toolbarLayout->addWidget(moveDownButton_);

    camerasLayout->addLayout(toolbarLayout);
    rootLayout->addWidget(camerasGroup, 1);

    // Save / Cancel footer
    auto *footerLayout = new QHBoxLayout();
    footerLayout->setSpacing(8);
    footerLayout->addStretch(1);

    cancelButton_ = new QPushButton(tr("Cancel"), this);
    saveButton_ = new QPushButton(tr("Save"), this);
    saveButton_->setObjectName(QStringLiteral("saveButton"));
    saveButton_->setDefault(true);

    footerLayout->addWidget(cancelButton_);
    footerLayout->addWidget(saveButton_);
    rootLayout->addLayout(footerLayout);

    // Signal connections
    connect(modeCombo_, &QComboBox::currentIndexChanged,
            this, &SettingsDialog::onModeChanged);
    connect(targetSceneCombo_, &QComboBox::currentIndexChanged,
            this, &SettingsDialog::onTargetSceneChanged);
    connect(addButton_, &QPushButton::clicked,
            this, &SettingsDialog::onAddCamera);
    connect(removeButton_, &QPushButton::clicked,
            this, &SettingsDialog::onRemoveCamera);
    connect(moveUpButton_, &QPushButton::clicked,
            this, &SettingsDialog::onMoveUp);
    connect(moveDownButton_, &QPushButton::clicked,
            this, &SettingsDialog::onMoveDown);
    connect(cameraTable_, &QTableWidget::itemSelectionChanged,
            this, &SettingsDialog::updateRowButtonsState);
    connect(cameraTable_, &QTableWidget::currentCellChanged,
            this, [this](int, int, int, int) { updateRowButtonsState(); });
    connect(saveButton_, &QPushButton::clicked,
            this, &SettingsDialog::onSave);
    connect(cancelButton_, &QPushButton::clicked,
            this, &QDialog::reject);
}

void SettingsDialog::loadFromController() {
    if (controller_) {
        workingConfig_ = controller_->config();
    } else {
        workingConfig_ = SwitcherConfig{};
    }

    {
        QSignalBlocker modeBlocker(modeCombo_);
        const int modeIdx = modeCombo_->findData(static_cast<int>(workingConfig_.mode));
        modeCombo_->setCurrentIndex(modeIdx >= 0 ? modeIdx : 0);
    }

    {
        QSignalBlocker sceneBlocker(targetSceneCombo_);
        targetSceneCombo_->clear();
        const QStringList scenes =
            controller_ ? controller_->availableScenes() : QStringList{};
        targetSceneCombo_->addItems(scenes);

        const QString currentTarget =
            QString::fromStdString(workingConfig_.targetSceneName);
        if (!currentTarget.isEmpty()) {
            int idx = targetSceneCombo_->findText(currentTarget);
            if (idx < 0) {
                targetSceneCombo_->addItem(currentTarget);
                idx = targetSceneCombo_->count() - 1;
            }
            targetSceneCombo_->setCurrentIndex(idx);
        } else if (targetSceneCombo_->count() > 0) {
            targetSceneCombo_->setCurrentIndex(0);
        }
    }

    autoSwapCheck_->setChecked(workingConfig_.autoSwapPreviewOnCut);
    updateModeVisibility();

    cameraTable_->setRowCount(0);
    for (const CameraSlot &slot : workingConfig_.cameras) {
        appendCameraRow(slot);
    }

    if (cameraTable_->rowCount() > 0) {
        cameraTable_->selectRow(0);
    }
    updateRowButtonsState();
}

void SettingsDialog::onModeChanged(int) {
    updateModeVisibility();
    refreshTargetOptions();
}

void SettingsDialog::onTargetSceneChanged(int) {
    const auto mode =
        static_cast<SwitcherMode>(modeCombo_->currentData().toInt());
    if (mode == SwitcherMode::Source) {
        refreshTargetOptions();
    }
}

void SettingsDialog::updateModeVisibility() {
    const auto mode =
        static_cast<SwitcherMode>(modeCombo_->currentData().toInt());
    const bool isSourceMode = (mode == SwitcherMode::Source);

    targetSceneLabel_->setVisible(isSourceMode);
    targetSceneCombo_->setVisible(isSourceMode);
    targetSceneCombo_->setEnabled(isSourceMode);

    cameraTable_->setHorizontalHeaderLabels(
        {tr("Label"),
         isSourceMode ? tr("Source Name") : tr("Target Scene"),
         tr("Accent Color")});
}

QStringList SettingsDialog::currentTargetChoices() const {
    if (!controller_) {
        return {};
    }
    const auto mode =
        static_cast<SwitcherMode>(modeCombo_->currentData().toInt());
    if (mode == SwitcherMode::Source) {
        const QString sceneName = targetSceneCombo_->currentText().trimmed();
        if (sceneName.isEmpty()) {
            return {};
        }
        return controller_->availableSourcesInScene(sceneName);
    }
    return controller_->availableScenes();
}

void SettingsDialog::refreshTargetOptions() {
    const QStringList choices = currentTargetChoices();
    for (int row = 0; row < cameraTable_->rowCount(); ++row) {
        auto *combo =
            qobject_cast<QComboBox *>(cameraTable_->cellWidget(row, kColTarget));
        if (!combo) {
            continue;
        }
        const QString currentText = combo->currentText();
        QSignalBlocker blocker(combo);
        combo->clear();
        combo->addItems(choices);
        if (!currentText.isEmpty()) {
            const int idx = combo->findText(currentText);
            if (idx >= 0) {
                combo->setCurrentIndex(idx);
            } else {
                combo->setCurrentText(currentText);
            }
        }
    }
}

void SettingsDialog::appendCameraRow(const CameraSlot &slot) {
    const int row = cameraTable_->rowCount();
    cameraTable_->insertRow(row);

    // Label input (stores stable slot ID as dynamic property)
    auto *labelEdit = new QLineEdit(QString::fromStdString(slot.label), cameraTable_);
    labelEdit->setPlaceholderText(tr("e.g. Cam %1 - Wide").arg(row + 1));
    labelEdit->setProperty(kSlotIdProp, QString::fromStdString(slot.id));
    cameraTable_->setCellWidget(row, kColLabel, labelEdit);

    // Target scene/source selector (editable so offline/renamed targets are preserved)
    auto *targetCombo = new QComboBox(cameraTable_);
    targetCombo->setEditable(true);
    const QStringList choices = currentTargetChoices();
    targetCombo->addItems(choices);
    const QString currentTarget = QString::fromStdString(slot.targetName);
    if (!currentTarget.isEmpty()) {
        const int idx = targetCombo->findText(currentTarget);
        if (idx >= 0) {
            targetCombo->setCurrentIndex(idx);
        } else {
            targetCombo->setCurrentText(currentTarget);
        }
    } else if (!choices.isEmpty()) {
        targetCombo->setCurrentIndex(0);
    }
    cameraTable_->setCellWidget(row, kColTarget, targetCombo);

    // Accent color picker + clear button
    auto *colorContainer = new QWidget(cameraTable_);
    auto *colorLayout = new QHBoxLayout(colorContainer);
    colorLayout->setContentsMargins(4, 2, 4, 2);
    colorLayout->setSpacing(4);

    auto *colorBtn = new QPushButton(colorContainer);
    colorBtn->setObjectName(QStringLiteral("colorPickerBtn"));
    colorBtn->setCursor(Qt::PointingHandCursor);
    applyColorToButton(colorBtn, QString::fromStdString(slot.accentColor));

    auto *clearBtn = new QPushButton(QString::fromUtf8("\xC3\x97"), colorContainer);
    clearBtn->setFixedWidth(26);
    clearBtn->setToolTip(tr("Reset accent color to default"));

    colorLayout->addWidget(colorBtn, 1);
    colorLayout->addWidget(clearBtn);

    connect(colorBtn, &QPushButton::clicked, this, [this, colorBtn]() {
        const QString existingHex = colorBtn->property(kColorProp).toString();
        const QColor initial =
            QColor(existingHex).isValid() ? QColor(existingHex) : QColor("#3b82f6");
        const QColor chosen =
            QColorDialog::getColor(initial, this, tr("Select Camera Accent Color"));
        if (chosen.isValid()) {
            applyColorToButton(colorBtn, chosen.name(QColor::HexRgb));
        }
    });

    connect(clearBtn, &QPushButton::clicked, this, [this, colorBtn]() {
        applyColorToButton(colorBtn, QString());
    });

    cameraTable_->setCellWidget(row, kColColor, colorContainer);
}

void SettingsDialog::applyColorToButton(QPushButton *button,
                                        const QString &hexColor) const {
    if (!button) {
        return;
    }
    const QColor color(hexColor);
    if (color.isValid()) {
        const QString normalized = color.name(QColor::HexRgb).toUpper();
        button->setProperty(kColorProp, normalized);
        button->setText(normalized);
        const bool isLight = (color.lightness() > 145);
        button->setStyleSheet(QStringLiteral(
            "QPushButton { background-color: %1; color: %2; border: 1px solid #525968; "
            "border-radius: 4px; padding: 2px 6px; font-weight: 600; }")
                                  .arg(normalized,
                                       isLight ? QStringLiteral("#111317")
                                               : QStringLiteral("#ffffff")));
    } else {
        button->setProperty(kColorProp, QString());
        button->setText(tr("Default"));
        button->setStyleSheet(QString());
    }
}

CameraSlot SettingsDialog::readRow(int row) const {
    CameraSlot slot;
    if (row < 0 || row >= cameraTable_->rowCount()) {
        return slot;
    }

    if (auto *labelEdit =
            qobject_cast<QLineEdit *>(cameraTable_->cellWidget(row, kColLabel))) {
        slot.id = labelEdit->property(kSlotIdProp).toString().toStdString();
        slot.label = labelEdit->text().trimmed().toStdString();
    }

    if (auto *targetCombo =
            qobject_cast<QComboBox *>(cameraTable_->cellWidget(row, kColTarget))) {
        slot.targetName = targetCombo->currentText().trimmed().toStdString();
    }

    if (auto *colorContainer = cameraTable_->cellWidget(row, kColColor)) {
        if (auto *colorBtn =
                colorContainer->findChild<QPushButton *>(QStringLiteral("colorPickerBtn"))) {
            const QString hex = colorBtn->property(kColorProp).toString().trimmed();
            if (QColor(hex).isValid()) {
                slot.accentColor = hex.toStdString();
            }
        }
    }

    if (slot.id.empty()) {
        slot.id = generateSlotId();
    }
    if (slot.label.empty()) {
        slot.label = !slot.targetName.empty()
                         ? slot.targetName
                         : ("Cam " + std::to_string(row + 1));
    }
    return slot;
}

void SettingsDialog::swapRows(int rowA, int rowB) {
    if (rowA < 0 || rowB < 0 || rowA >= cameraTable_->rowCount() ||
        rowB >= cameraTable_->rowCount() || rowA == rowB) {
        return;
    }

    const CameraSlot slotA = readRow(rowA);
    const CameraSlot slotB = readRow(rowB);

    auto writeRow = [this](int row, const CameraSlot &slot) {
        if (auto *labelEdit =
                qobject_cast<QLineEdit *>(cameraTable_->cellWidget(row, kColLabel))) {
            labelEdit->setProperty(kSlotIdProp, QString::fromStdString(slot.id));
            labelEdit->setText(QString::fromStdString(slot.label));
        }
        if (auto *targetCombo =
                qobject_cast<QComboBox *>(cameraTable_->cellWidget(row, kColTarget))) {
            const QString target = QString::fromStdString(slot.targetName);
            const int idx = targetCombo->findText(target);
            if (idx >= 0) {
                targetCombo->setCurrentIndex(idx);
            } else {
                targetCombo->setCurrentText(target);
            }
        }
        if (auto *colorContainer = cameraTable_->cellWidget(row, kColColor)) {
            if (auto *colorBtn = colorContainer->findChild<QPushButton *>(
                    QStringLiteral("colorPickerBtn"))) {
                applyColorToButton(colorBtn, QString::fromStdString(slot.accentColor));
            }
        }
    };

    writeRow(rowA, slotB);
    writeRow(rowB, slotA);
}

std::string SettingsDialog::generateSlotId() const {
    return "cam_" +
           QUuid::createUuid().toString(QUuid::WithoutBraces).left(8).toStdString();
}

void SettingsDialog::onAddCamera() {
    CameraSlot slot;
    slot.id = generateSlotId();
    const int nextNum = cameraTable_->rowCount() + 1;
    slot.label = "Cam " + std::to_string(nextNum);

    // Pick the first unused scene/source if available
    const QStringList choices = currentTargetChoices();
    for (const QString &candidate : choices) {
        bool used = false;
        for (int r = 0; r < cameraTable_->rowCount(); ++r) {
            if (auto *combo =
                    qobject_cast<QComboBox *>(cameraTable_->cellWidget(r, kColTarget))) {
                if (combo->currentText().trimmed() == candidate) {
                    used = true;
                    break;
                }
            }
        }
        if (!used) {
            slot.targetName = candidate.toStdString();
            break;
        }
    }

    appendCameraRow(slot);
    const int newRow = cameraTable_->rowCount() - 1;
    cameraTable_->selectRow(newRow);
    cameraTable_->setCurrentCell(newRow, kColLabel);
    updateRowButtonsState();
}

void SettingsDialog::onRemoveCamera() {
    const int row = cameraTable_->currentRow();
    if (row < 0 || row >= cameraTable_->rowCount()) {
        return;
    }
    cameraTable_->removeRow(row);
    if (cameraTable_->rowCount() > 0) {
        const int nextRow = (row < cameraTable_->rowCount()) ? row : row - 1;
        cameraTable_->selectRow(nextRow);
    }
    updateRowButtonsState();
}

void SettingsDialog::onMoveUp() {
    const int row = cameraTable_->currentRow();
    if (row <= 0) {
        return;
    }
    swapRows(row, row - 1);
    cameraTable_->selectRow(row - 1);
    cameraTable_->setCurrentCell(row - 1, kColLabel);
    updateRowButtonsState();
}

void SettingsDialog::onMoveDown() {
    const int row = cameraTable_->currentRow();
    if (row < 0 || row >= cameraTable_->rowCount() - 1) {
        return;
    }
    swapRows(row, row + 1);
    cameraTable_->selectRow(row + 1);
    cameraTable_->setCurrentCell(row + 1, kColLabel);
    updateRowButtonsState();
}

void SettingsDialog::updateRowButtonsState() {
    const int count = cameraTable_->rowCount();
    const int row = cameraTable_->currentRow();
    const bool hasSelection = (row >= 0 && row < count);

    removeButton_->setEnabled(hasSelection);
    moveUpButton_->setEnabled(hasSelection && row > 0);
    moveDownButton_->setEnabled(hasSelection && row < count - 1);
}

void SettingsDialog::onSave() {
    SwitcherConfig updated = workingConfig_;
    updated.mode = static_cast<SwitcherMode>(modeCombo_->currentData().toInt());
    updated.targetSceneName = targetSceneCombo_->currentText().trimmed().toStdString();
    updated.autoSwapPreviewOnCut = autoSwapCheck_->isChecked();
    updated.cameras.clear();
    updated.cameras.reserve(static_cast<size_t>(cameraTable_->rowCount()));

    for (int row = 0; row < cameraTable_->rowCount(); ++row) {
        updated.cameras.push_back(readRow(row));
    }

    if (controller_) {
        controller_->applyConfig(updated);
    }
    accept();
}

} // namespace obs_switcher
