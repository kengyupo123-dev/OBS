#include "settings-dialog.hpp"
#include "switcher-controller.hpp"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QColor>
#include <QColorDialog>
#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QTableWidget>
#include <QUuid>
#include <QVBoxLayout>
#include <QWidget>

#include <utility>

namespace obs_switcher {

namespace {

constexpr int kCamColLabel = 0;
constexpr int kCamColTarget = 1;
constexpr int kCamColColor = 2;

constexpr int kOvlColLabel = 0;
constexpr int kOvlColScene = 1;
constexpr int kOvlColSource = 2;
constexpr int kOvlColColor = 3;

const char *kColorProp = "accentHexColor";
const char *kSlotIdProp = "slotStableId";

QString buildDialogStylesheet() {
    return QStringLiteral(
        "QDialog {"
        "  background-color: #1e2127;"
        "  color: #e6e8ec;"
        "}"
        "QTabWidget::pane {"
        "  border: 1px solid #343942;"
        "  border-radius: 6px;"
        "  background-color: #1e2127;"
        "}"
        "QTabBar::tab {"
        "  background-color: #252932;"
        "  color: #a9b2c0;"
        "  border: 1px solid #343942;"
        "  border-bottom: none;"
        "  border-top-left-radius: 5px;"
        "  border-top-right-radius: 5px;"
        "  padding: 6px 16px;"
        "  margin-right: 2px;"
        "  font-weight: 600;"
        "}"
        "QTabBar::tab:selected {"
        "  background-color: #2f3542;"
        "  color: #ffffff;"
        "  border-color: #4b5568;"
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
        "QTableWidget, QListWidget {"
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
    setMinimumSize(700, 500);
    resize(760, 560);
    setModal(true);

    setupUi();
    loadFromController();
}

void SettingsDialog::setupUi() {
    setStyleSheet(buildDialogStylesheet());

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(14, 14, 14, 14);
    rootLayout->setSpacing(12);

    tabWidget_ = new QTabWidget(this);
    tabWidget_->addTab(createCamerasTab(), tr("Cameras"));
    tabWidget_->addTab(createOverlaysTab(), tr("DSK / Overlays"));
    tabWidget_->addTab(createTitleBarsTab(), tr("Title Bar (VDO)"));
    rootLayout->addWidget(tabWidget_, 1);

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

    connect(saveButton_, &QPushButton::clicked, this, &SettingsDialog::onSave);
    connect(cancelButton_, &QPushButton::clicked, this, &QDialog::reject);
}

QWidget *SettingsDialog::createCamerasTab() {
    auto *tab = new QWidget(this);
    auto *layout = new QVBoxLayout(tab);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(10);

    // General switching mode settings
    auto *generalGroup = new QGroupBox(tr("Switcher Mode & Preview"), tab);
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

    previewLayoutCombo_ = new QComboBox(generalGroup);
    previewLayoutCombo_->addItem(tr("PVW + PGM (Dual Monitors)"),
                                 static_cast<int>(PreviewLayout::PvwPgm));
    previewLayoutCombo_->addItem(tr("Multiview (All Cameras Grid)"),
                                 static_cast<int>(PreviewLayout::Multiview));
    previewLayoutCombo_->addItem(tr("Off (No Live Preview)"),
                                 static_cast<int>(PreviewLayout::Off));
    formLayout->addRow(tr("Live Preview:"), previewLayoutCombo_);

    autoSwapCheck_ = new QCheckBox(
        tr("Auto-swap Preview and Program on CUT / AUTO"), generalGroup);
    formLayout->addRow(QString(), autoSwapCheck_);

    layout->addWidget(generalGroup);

    // Camera slots table + action buttons
    auto *camerasGroup = new QGroupBox(tr("Camera Slots"), tab);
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
        kCamColLabel, QHeaderView::Stretch);
    cameraTable_->horizontalHeader()->setSectionResizeMode(
        kCamColTarget, QHeaderView::Stretch);
    cameraTable_->horizontalHeader()->setSectionResizeMode(
        kCamColColor, QHeaderView::Fixed);
    cameraTable_->setColumnWidth(kCamColColor, 150);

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
    layout->addWidget(camerasGroup, 1);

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

    return tab;
}

QWidget *SettingsDialog::createOverlaysTab() {
    auto *tab = new QWidget(this);
    auto *layout = new QVBoxLayout(tab);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(10);

    auto *hintLabel = new QLabel(
        tr("Configure quick-toggle DSK / Overlay buttons (logos, lower thirds, bugs). "
           "Leave Target Scene as '(Active / Target Scene)' to toggle the source on "
           "the currently active Program scene (Scene Mode) or Target Scene (Source Mode)."),
        tab);
    hintLabel->setWordWrap(true);
    hintLabel->setStyleSheet(QStringLiteral("color: #9aa3b2; font-size: 11px;"));
    layout->addWidget(hintLabel);

    overlayTable_ = new QTableWidget(0, 4, tab);
    overlayTable_->setHorizontalHeaderLabels(
        {tr("Label"), tr("Target Scene"), tr("Source Name"), tr("Accent Color")});
    overlayTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    overlayTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    overlayTable_->setAlternatingRowColors(true);
    overlayTable_->verticalHeader()->setVisible(true);
    overlayTable_->verticalHeader()->setDefaultSectionSize(36);
    overlayTable_->horizontalHeader()->setStretchLastSection(false);
    overlayTable_->horizontalHeader()->setSectionResizeMode(
        kOvlColLabel, QHeaderView::Stretch);
    overlayTable_->horizontalHeader()->setSectionResizeMode(
        kOvlColScene, QHeaderView::Stretch);
    overlayTable_->horizontalHeader()->setSectionResizeMode(
        kOvlColSource, QHeaderView::Stretch);
    overlayTable_->horizontalHeader()->setSectionResizeMode(
        kOvlColColor, QHeaderView::Fixed);
    overlayTable_->setColumnWidth(kOvlColColor, 145);

    layout->addWidget(overlayTable_, 1);

    auto *toolbarLayout = new QHBoxLayout();
    toolbarLayout->setSpacing(8);

    addOverlayButton_ = new QPushButton(tr("+ Add Overlay"), tab);
    removeOverlayButton_ = new QPushButton(tr("Remove"), tab);
    moveOverlayUpButton_ = new QPushButton(tr("Move Up"), tab);
    moveOverlayDownButton_ = new QPushButton(tr("Move Down"), tab);

    toolbarLayout->addWidget(addOverlayButton_);
    toolbarLayout->addWidget(removeOverlayButton_);
    toolbarLayout->addStretch(1);
    toolbarLayout->addWidget(moveOverlayUpButton_);
    toolbarLayout->addWidget(moveOverlayDownButton_);

    layout->addLayout(toolbarLayout);

    connect(addOverlayButton_, &QPushButton::clicked,
            this, &SettingsDialog::onAddOverlay);
    connect(removeOverlayButton_, &QPushButton::clicked,
            this, &SettingsDialog::onRemoveOverlay);
    connect(moveOverlayUpButton_, &QPushButton::clicked,
            this, &SettingsDialog::onMoveOverlayUp);
    connect(moveOverlayDownButton_, &QPushButton::clicked,
            this, &SettingsDialog::onMoveOverlayDown);
    connect(overlayTable_, &QTableWidget::itemSelectionChanged,
            this, &SettingsDialog::updateOverlayButtonsState);
    connect(overlayTable_, &QTableWidget::currentCellChanged,
            this, [this](int, int, int, int) { updateOverlayButtonsState(); });

    return tab;
}

QWidget *SettingsDialog::createTitleBarsTab() {
    auto *tab = new QWidget(this);
    auto *layout = new QVBoxLayout(tab);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(10);

    auto *hintLabel = new QLabel(
        tr("Configure local video overlays (.mp4, .webm, .mov, .mkv, .avi, .gif) with "
           "position presets and optional headline text overlaid on top."),
        tab);
    hintLabel->setWordWrap(true);
    hintLabel->setStyleSheet(QStringLiteral("color: #9aa3b2; font-size: 11px;"));
    layout->addWidget(hintLabel);

    auto *bodyRow = new QHBoxLayout();
    bodyRow->setSpacing(12);

    // Left: list + CRUD buttons
    auto *leftVBox = new QVBoxLayout();
    leftVBox->setSpacing(6);

    titleBarList_ = new QListWidget(tab);
    titleBarList_->setMinimumWidth(210);
    leftVBox->addWidget(titleBarList_, 1);

    auto *listBtnsRow1 = new QHBoxLayout();
    listBtnsRow1->setSpacing(6);
    addTitleBarButton_ = new QPushButton(tr("+ Add"), tab);
    removeTitleBarButton_ = new QPushButton(tr("Remove"), tab);
    listBtnsRow1->addWidget(addTitleBarButton_, 1);
    listBtnsRow1->addWidget(removeTitleBarButton_, 1);
    leftVBox->addLayout(listBtnsRow1);

    auto *listBtnsRow2 = new QHBoxLayout();
    listBtnsRow2->setSpacing(6);
    moveTitleBarUpButton_ = new QPushButton(tr("Move Up"), tab);
    moveTitleBarDownButton_ = new QPushButton(tr("Move Down"), tab);
    listBtnsRow2->addWidget(moveTitleBarUpButton_, 1);
    listBtnsRow2->addWidget(moveTitleBarDownButton_, 1);
    leftVBox->addLayout(listBtnsRow2);

    bodyRow->addLayout(leftVBox, 1);

    // Right: slot editor form
    auto *editorGroup = new QGroupBox(tr("Title Bar Details"), tab);
    titleBarEditorHost_ = editorGroup;
    auto *form = new QFormLayout(editorGroup);
    form->setContentsMargins(12, 14, 12, 12);
    form->setSpacing(10);

    tbLabelEdit_ = new QLineEdit(editorGroup);
    tbLabelEdit_->setPlaceholderText(tr("e.g. News Intro, Guest Name"));
    form->addRow(tr("Label:"), tbLabelEdit_);

    auto *pathRow = new QHBoxLayout();
    pathRow->setSpacing(6);
    tbVideoPathEdit_ = new QLineEdit(editorGroup);
    tbVideoPathEdit_->setPlaceholderText(tr("Select local video file..."));
    tbBrowseButton_ = new QPushButton(tr("Browse..."), editorGroup);
    pathRow->addWidget(tbVideoPathEdit_, 1);
    pathRow->addWidget(tbBrowseButton_);
    form->addRow(tr("Video File:"), pathRow);

    tbTitleTextEdit_ = new QLineEdit(editorGroup);
    tbTitleTextEdit_->setPlaceholderText(tr("Optional headline text over video..."));
    form->addRow(tr("Title Text (Optional):"), tbTitleTextEdit_);

    tbPositionCombo_ = new QComboBox(editorGroup);
    tbPositionCombo_->addItem(tr("Lower Third"),
                              static_cast<int>(TitleBarPosition::LowerThird));
    tbPositionCombo_->addItem(tr("Fullscreen"),
                              static_cast<int>(TitleBarPosition::Fullscreen));
    tbPositionCombo_->addItem(tr("Top Bar"),
                              static_cast<int>(TitleBarPosition::TopBar));
    form->addRow(tr("Position:"), tbPositionCombo_);

    tbLoopCheck_ = new QCheckBox(
        tr("Loop video (uncheck to auto-hide when finished)"), editorGroup);
    form->addRow(QString(), tbLoopCheck_);

    auto *colorRow = new QHBoxLayout();
    colorRow->setSpacing(6);
    tbColorButton_ = new QPushButton(editorGroup);
    tbColorButton_->setCursor(Qt::PointingHandCursor);
    applyColorToButton(tbColorButton_, QString());
    tbClearColorButton_ = new QPushButton(QString::fromUtf8("\xC3\x97"), editorGroup);
    tbClearColorButton_->setFixedWidth(28);
    tbClearColorButton_->setToolTip(tr("Reset accent color to default"));
    colorRow->addWidget(tbColorButton_, 1);
    colorRow->addWidget(tbClearColorButton_);
    form->addRow(tr("Accent Color:"), colorRow);

    bodyRow->addWidget(editorGroup, 2);
    layout->addLayout(bodyRow, 1);

    // Signal connections
    connect(addTitleBarButton_, &QPushButton::clicked,
            this, &SettingsDialog::onAddTitleBar);
    connect(removeTitleBarButton_, &QPushButton::clicked,
            this, &SettingsDialog::onRemoveTitleBar);
    connect(moveTitleBarUpButton_, &QPushButton::clicked,
            this, &SettingsDialog::onMoveTitleBarUp);
    connect(moveTitleBarDownButton_, &QPushButton::clicked,
            this, &SettingsDialog::onMoveTitleBarDown);
    connect(titleBarList_, &QListWidget::currentRowChanged,
            this, &SettingsDialog::onTitleBarSelectionChanged);

    connect(tbLabelEdit_, &QLineEdit::textChanged,
            this, &SettingsDialog::onTitleBarEditorChanged);
    connect(tbVideoPathEdit_, &QLineEdit::textChanged,
            this, &SettingsDialog::onTitleBarEditorChanged);
    connect(tbTitleTextEdit_, &QLineEdit::textChanged,
            this, &SettingsDialog::onTitleBarEditorChanged);
    connect(tbPositionCombo_, &QComboBox::currentIndexChanged,
            this, [this](int) { onTitleBarEditorChanged(); });
    connect(tbLoopCheck_, &QCheckBox::toggled,
            this, [this](bool) { onTitleBarEditorChanged(); });
    connect(tbBrowseButton_, &QPushButton::clicked,
            this, &SettingsDialog::onBrowseTitleBarVideo);

    connect(tbColorButton_, &QPushButton::clicked, this, [this]() {
        const QString existingHex = tbColorButton_->property(kColorProp).toString();
        const QColor initial =
            QColor(existingHex).isValid() ? QColor(existingHex) : QColor("#06b6d4");
        const QColor chosen =
            QColorDialog::getColor(initial, this, tr("Select Title Bar Accent Color"));
        if (chosen.isValid()) {
            applyColorToButton(tbColorButton_, chosen.name(QColor::HexRgb));
            onTitleBarEditorChanged();
        }
    });

    connect(tbClearColorButton_, &QPushButton::clicked, this, [this]() {
        applyColorToButton(tbColorButton_, QString());
        onTitleBarEditorChanged();
    });

    return tab;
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
        QSignalBlocker previewBlocker(previewLayoutCombo_);
        const int prevIdx = previewLayoutCombo_->findData(
            static_cast<int>(workingConfig_.previewLayout));
        previewLayoutCombo_->setCurrentIndex(prevIdx >= 0 ? prevIdx : 0);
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

    overlayTable_->setRowCount(0);
    for (const OverlaySlot &slot : workingConfig_.overlays) {
        appendOverlayRow(slot);
    }
    if (overlayTable_->rowCount() > 0) {
        overlayTable_->selectRow(0);
    }
    updateOverlayButtonsState();

    workingTitleBars_ = workingConfig_.titleBars;
    {
        QSignalBlocker listBlocker(titleBarList_);
        titleBarList_->clear();
        for (size_t i = 0; i < workingTitleBars_.size(); ++i) {
            const QString lbl =
                !workingTitleBars_[i].label.empty()
                    ? QString::fromStdString(workingTitleBars_[i].label)
                    : tr("Title Bar %1").arg(static_cast<int>(i) + 1);
            titleBarList_->addItem(lbl);
        }
    }
    if (titleBarList_->count() > 0) {
        titleBarList_->setCurrentRow(0);
        loadTitleBarIntoEditor(0);
    } else {
        loadTitleBarIntoEditor(-1);
    }
    updateTitleBarButtonsState();
}

void SettingsDialog::onModeChanged(int) {
    updateModeVisibility();
    refreshTargetOptions();
    for (int row = 0; row < overlayTable_->rowCount(); ++row) {
        refreshOverlaySourceChoicesForRow(row);
    }
}

void SettingsDialog::onTargetSceneChanged(int) {
    const auto mode =
        static_cast<SwitcherMode>(modeCombo_->currentData().toInt());
    if (mode == SwitcherMode::Source) {
        refreshTargetOptions();
    }
    for (int row = 0; row < overlayTable_->rowCount(); ++row) {
        refreshOverlaySourceChoicesForRow(row);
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
            qobject_cast<QComboBox *>(cameraTable_->cellWidget(row, kCamColTarget));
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

QStringList SettingsDialog::overlaySourceChoicesForScene(
    const QString &sceneName) const {
    if (!controller_) {
        return {};
    }
    QString effectiveScene = sceneName.trimmed();
    if (effectiveScene.isEmpty()) {
        const auto mode =
            static_cast<SwitcherMode>(modeCombo_->currentData().toInt());
        if (mode == SwitcherMode::Source) {
            effectiveScene = targetSceneCombo_->currentText().trimmed();
        } else {
            effectiveScene = controller_->programSourceName();
            if (effectiveScene.isEmpty()) {
                const QStringList scenes = controller_->availableScenes();
                if (!scenes.isEmpty()) {
                    effectiveScene = scenes.first();
                }
            }
        }
    }
    if (effectiveScene.isEmpty()) {
        return {};
    }
    return controller_->availableSourcesInScene(effectiveScene);
}

void SettingsDialog::refreshOverlaySourceChoicesForRow(int row) {
    if (row < 0 || row >= overlayTable_->rowCount()) {
        return;
    }
    auto *sceneCombo =
        qobject_cast<QComboBox *>(overlayTable_->cellWidget(row, kOvlColScene));
    auto *sourceCombo =
        qobject_cast<QComboBox *>(overlayTable_->cellWidget(row, kOvlColSource));
    if (!sceneCombo || !sourceCombo) {
        return;
    }

    const QString selectedScene = sceneCombo->currentData().toString();
    const QString currentSource = sourceCombo->currentText();
    const QStringList choices = overlaySourceChoicesForScene(selectedScene);

    QSignalBlocker blocker(sourceCombo);
    sourceCombo->clear();
    sourceCombo->addItems(choices);
    if (!currentSource.isEmpty()) {
        const int idx = sourceCombo->findText(currentSource);
        if (idx >= 0) {
            sourceCombo->setCurrentIndex(idx);
        } else {
            sourceCombo->setCurrentText(currentSource);
        }
    }
}

void SettingsDialog::appendCameraRow(const CameraSlot &slot) {
    const int row = cameraTable_->rowCount();
    cameraTable_->insertRow(row);

    auto *labelEdit = new QLineEdit(QString::fromStdString(slot.label), cameraTable_);
    labelEdit->setPlaceholderText(tr("e.g. Cam %1 - Wide").arg(row + 1));
    labelEdit->setProperty(kSlotIdProp, QString::fromStdString(slot.id));
    cameraTable_->setCellWidget(row, kCamColLabel, labelEdit);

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
    cameraTable_->setCellWidget(row, kCamColTarget, targetCombo);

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

    cameraTable_->setCellWidget(row, kCamColColor, colorContainer);
}

void SettingsDialog::appendOverlayRow(const OverlaySlot &slot) {
    const int row = overlayTable_->rowCount();
    overlayTable_->insertRow(row);

    // Label
    auto *labelEdit = new QLineEdit(QString::fromStdString(slot.label), overlayTable_);
    labelEdit->setPlaceholderText(tr("e.g. Logo, Lower Third"));
    labelEdit->setProperty(kSlotIdProp, QString::fromStdString(slot.id));
    overlayTable_->setCellWidget(row, kOvlColLabel, labelEdit);

    // Target Scene dropdown (empty string = Active / Target Scene)
    auto *sceneCombo = new QComboBox(overlayTable_);
    sceneCombo->addItem(tr("(Active / Target Scene)"), QString());
    const QStringList scenes =
        controller_ ? controller_->availableScenes() : QStringList{};
    for (const QString &sc : scenes) {
        sceneCombo->addItem(sc, sc);
    }
    const QString currentScene = QString::fromStdString(slot.sceneName);
    if (!currentScene.isEmpty()) {
        int idx = sceneCombo->findData(currentScene);
        if (idx < 0) {
            sceneCombo->addItem(currentScene, currentScene);
            idx = sceneCombo->count() - 1;
        }
        sceneCombo->setCurrentIndex(idx);
    } else {
        sceneCombo->setCurrentIndex(0);
    }
    overlayTable_->setCellWidget(row, kOvlColScene, sceneCombo);

    // Source Name editable dropdown
    auto *sourceCombo = new QComboBox(overlayTable_);
    sourceCombo->setEditable(true);
    const QStringList sourceChoices = overlaySourceChoicesForScene(currentScene);
    sourceCombo->addItems(sourceChoices);
    const QString currentSource = QString::fromStdString(slot.sourceName);
    if (!currentSource.isEmpty()) {
        const int idx = sourceCombo->findText(currentSource);
        if (idx >= 0) {
            sourceCombo->setCurrentIndex(idx);
        } else {
            sourceCombo->setCurrentText(currentSource);
        }
    } else if (!sourceChoices.isEmpty()) {
        sourceCombo->setCurrentIndex(0);
    }
    overlayTable_->setCellWidget(row, kOvlColSource, sourceCombo);

    connect(sceneCombo, &QComboBox::currentIndexChanged, this, [this, sceneCombo](int) {
        for (int r = 0; r < overlayTable_->rowCount(); ++r) {
            if (overlayTable_->cellWidget(r, kOvlColScene) == sceneCombo) {
                refreshOverlaySourceChoicesForRow(r);
                break;
            }
        }
    });

    // Accent color picker + clear button
    auto *colorContainer = new QWidget(overlayTable_);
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
            QColor(existingHex).isValid() ? QColor(existingHex) : QColor("#f59e0b");
        const QColor chosen =
            QColorDialog::getColor(initial, this, tr("Select Overlay Accent Color"));
        if (chosen.isValid()) {
            applyColorToButton(colorBtn, chosen.name(QColor::HexRgb));
        }
    });

    connect(clearBtn, &QPushButton::clicked, this, [this, colorBtn]() {
        applyColorToButton(colorBtn, QString());
    });

    overlayTable_->setCellWidget(row, kOvlColColor, colorContainer);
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

CameraSlot SettingsDialog::readCameraRow(int row) const {
    CameraSlot slot;
    if (row < 0 || row >= cameraTable_->rowCount()) {
        return slot;
    }

    if (auto *labelEdit =
            qobject_cast<QLineEdit *>(cameraTable_->cellWidget(row, kCamColLabel))) {
        slot.id = labelEdit->property(kSlotIdProp).toString().toStdString();
        slot.label = labelEdit->text().trimmed().toStdString();
    }

    if (auto *targetCombo =
            qobject_cast<QComboBox *>(cameraTable_->cellWidget(row, kCamColTarget))) {
        slot.targetName = targetCombo->currentText().trimmed().toStdString();
    }

    if (auto *colorContainer = cameraTable_->cellWidget(row, kCamColColor)) {
        if (auto *colorBtn =
                colorContainer->findChild<QPushButton *>(QStringLiteral("colorPickerBtn"))) {
            const QString hex = colorBtn->property(kColorProp).toString().trimmed();
            if (QColor(hex).isValid()) {
                slot.accentColor = hex.toStdString();
            }
        }
    }

    if (slot.id.empty()) {
        slot.id = generateSlotId("cam_");
    }
    if (slot.label.empty()) {
        slot.label = !slot.targetName.empty()
                         ? slot.targetName
                         : ("Cam " + std::to_string(row + 1));
    }
    return slot;
}

OverlaySlot SettingsDialog::readOverlayRow(int row) const {
    OverlaySlot slot;
    if (row < 0 || row >= overlayTable_->rowCount()) {
        return slot;
    }

    if (auto *labelEdit =
            qobject_cast<QLineEdit *>(overlayTable_->cellWidget(row, kOvlColLabel))) {
        slot.id = labelEdit->property(kSlotIdProp).toString().toStdString();
        slot.label = labelEdit->text().trimmed().toStdString();
    }

    if (auto *sceneCombo =
            qobject_cast<QComboBox *>(overlayTable_->cellWidget(row, kOvlColScene))) {
        slot.sceneName = sceneCombo->currentData().toString().trimmed().toStdString();
    }

    if (auto *sourceCombo =
            qobject_cast<QComboBox *>(overlayTable_->cellWidget(row, kOvlColSource))) {
        slot.sourceName = sourceCombo->currentText().trimmed().toStdString();
    }

    if (auto *colorContainer = overlayTable_->cellWidget(row, kOvlColColor)) {
        if (auto *colorBtn =
                colorContainer->findChild<QPushButton *>(QStringLiteral("colorPickerBtn"))) {
            const QString hex = colorBtn->property(kColorProp).toString().trimmed();
            if (QColor(hex).isValid()) {
                slot.accentColor = hex.toStdString();
            }
        }
    }

    if (slot.id.empty()) {
        slot.id = generateSlotId("dsk_");
    }
    if (slot.label.empty()) {
        slot.label = !slot.sourceName.empty()
                         ? slot.sourceName
                         : ("DSK " + std::to_string(row + 1));
    }
    return slot;
}

void SettingsDialog::swapCameraRows(int rowA, int rowB) {
    if (rowA < 0 || rowB < 0 || rowA >= cameraTable_->rowCount() ||
        rowB >= cameraTable_->rowCount() || rowA == rowB) {
        return;
    }

    const CameraSlot slotA = readCameraRow(rowA);
    const CameraSlot slotB = readCameraRow(rowB);

    auto writeRow = [this](int row, const CameraSlot &slot) {
        if (auto *labelEdit =
                qobject_cast<QLineEdit *>(cameraTable_->cellWidget(row, kCamColLabel))) {
            labelEdit->setProperty(kSlotIdProp, QString::fromStdString(slot.id));
            labelEdit->setText(QString::fromStdString(slot.label));
        }
        if (auto *targetCombo =
                qobject_cast<QComboBox *>(cameraTable_->cellWidget(row, kCamColTarget))) {
            const QString target = QString::fromStdString(slot.targetName);
            const int idx = targetCombo->findText(target);
            if (idx >= 0) {
                targetCombo->setCurrentIndex(idx);
            } else {
                targetCombo->setCurrentText(target);
            }
        }
        if (auto *colorContainer = cameraTable_->cellWidget(row, kCamColColor)) {
            if (auto *colorBtn = colorContainer->findChild<QPushButton *>(
                    QStringLiteral("colorPickerBtn"))) {
                applyColorToButton(colorBtn, QString::fromStdString(slot.accentColor));
            }
        }
    };

    writeRow(rowA, slotB);
    writeRow(rowB, slotA);
}

void SettingsDialog::swapOverlayRows(int rowA, int rowB) {
    if (rowA < 0 || rowB < 0 || rowA >= overlayTable_->rowCount() ||
        rowB >= overlayTable_->rowCount() || rowA == rowB) {
        return;
    }

    const OverlaySlot slotA = readOverlayRow(rowA);
    const OverlaySlot slotB = readOverlayRow(rowB);

    auto writeRow = [this](int row, const OverlaySlot &slot) {
        if (auto *labelEdit =
                qobject_cast<QLineEdit *>(overlayTable_->cellWidget(row, kOvlColLabel))) {
            labelEdit->setProperty(kSlotIdProp, QString::fromStdString(slot.id));
            labelEdit->setText(QString::fromStdString(slot.label));
        }
        if (auto *sceneCombo =
                qobject_cast<QComboBox *>(overlayTable_->cellWidget(row, kOvlColScene))) {
            QSignalBlocker blocker(sceneCombo);
            const QString scene = QString::fromStdString(slot.sceneName);
            int idx = sceneCombo->findData(scene);
            if (idx < 0 && !scene.isEmpty()) {
                sceneCombo->addItem(scene, scene);
                idx = sceneCombo->count() - 1;
            }
            sceneCombo->setCurrentIndex(idx >= 0 ? idx : 0);
        }
        refreshOverlaySourceChoicesForRow(row);
        if (auto *sourceCombo =
                qobject_cast<QComboBox *>(overlayTable_->cellWidget(row, kOvlColSource))) {
            const QString source = QString::fromStdString(slot.sourceName);
            const int idx = sourceCombo->findText(source);
            if (idx >= 0) {
                sourceCombo->setCurrentIndex(idx);
            } else {
                sourceCombo->setCurrentText(source);
            }
        }
        if (auto *colorContainer = overlayTable_->cellWidget(row, kOvlColColor)) {
            if (auto *colorBtn = colorContainer->findChild<QPushButton *>(
                    QStringLiteral("colorPickerBtn"))) {
                applyColorToButton(colorBtn, QString::fromStdString(slot.accentColor));
            }
        }
    };

    writeRow(rowA, slotB);
    writeRow(rowB, slotA);
}

std::string SettingsDialog::generateSlotId(const char *prefix) const {
    return std::string(prefix) +
           QUuid::createUuid().toString(QUuid::WithoutBraces).left(8).toStdString();
}

void SettingsDialog::onAddCamera() {
    CameraSlot slot;
    slot.id = generateSlotId("cam_");
    const int nextNum = cameraTable_->rowCount() + 1;
    slot.label = "Cam " + std::to_string(nextNum);

    const QStringList choices = currentTargetChoices();
    for (const QString &candidate : choices) {
        bool used = false;
        for (int r = 0; r < cameraTable_->rowCount(); ++r) {
            if (auto *combo =
                    qobject_cast<QComboBox *>(cameraTable_->cellWidget(r, kCamColTarget))) {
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
    cameraTable_->setCurrentCell(newRow, kCamColLabel);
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
    swapCameraRows(row, row - 1);
    cameraTable_->selectRow(row - 1);
    cameraTable_->setCurrentCell(row - 1, kCamColLabel);
    updateRowButtonsState();
}

void SettingsDialog::onMoveDown() {
    const int row = cameraTable_->currentRow();
    if (row < 0 || row >= cameraTable_->rowCount() - 1) {
        return;
    }
    swapCameraRows(row, row + 1);
    cameraTable_->selectRow(row + 1);
    cameraTable_->setCurrentCell(row + 1, kCamColLabel);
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

void SettingsDialog::onAddOverlay() {
    OverlaySlot slot;
    slot.id = generateSlotId("dsk_");
    const int nextNum = overlayTable_->rowCount() + 1;
    slot.label = "DSK " + std::to_string(nextNum);

    appendOverlayRow(slot);
    const int newRow = overlayTable_->rowCount() - 1;
    overlayTable_->selectRow(newRow);
    overlayTable_->setCurrentCell(newRow, kOvlColLabel);
    updateOverlayButtonsState();
}

void SettingsDialog::onRemoveOverlay() {
    const int row = overlayTable_->currentRow();
    if (row < 0 || row >= overlayTable_->rowCount()) {
        return;
    }
    overlayTable_->removeRow(row);
    if (overlayTable_->rowCount() > 0) {
        const int nextRow = (row < overlayTable_->rowCount()) ? row : row - 1;
        overlayTable_->selectRow(nextRow);
    }
    updateOverlayButtonsState();
}

void SettingsDialog::onMoveOverlayUp() {
    const int row = overlayTable_->currentRow();
    if (row <= 0) {
        return;
    }
    swapOverlayRows(row, row - 1);
    overlayTable_->selectRow(row - 1);
    overlayTable_->setCurrentCell(row - 1, kOvlColLabel);
    updateOverlayButtonsState();
}

void SettingsDialog::onMoveOverlayDown() {
    const int row = overlayTable_->currentRow();
    if (row < 0 || row >= overlayTable_->rowCount() - 1) {
        return;
    }
    swapOverlayRows(row, row + 1);
    overlayTable_->selectRow(row + 1);
    overlayTable_->setCurrentCell(row + 1, kOvlColLabel);
    updateOverlayButtonsState();
}

void SettingsDialog::updateOverlayButtonsState() {
    const int count = overlayTable_->rowCount();
    const int row = overlayTable_->currentRow();
    const bool hasSelection = (row >= 0 && row < count);

    removeOverlayButton_->setEnabled(hasSelection);
    moveOverlayUpButton_->setEnabled(hasSelection && row > 0);
    moveOverlayDownButton_->setEnabled(hasSelection && row < count - 1);
}

void SettingsDialog::loadTitleBarIntoEditor(int row) {
    const bool valid =
        (row >= 0 && row < static_cast<int>(workingTitleBars_.size()));
    titleBarEditorHost_->setEnabled(valid);

    QSignalBlocker b1(tbLabelEdit_);
    QSignalBlocker b2(tbVideoPathEdit_);
    QSignalBlocker b3(tbTitleTextEdit_);
    QSignalBlocker b4(tbPositionCombo_);
    QSignalBlocker b5(tbLoopCheck_);

    if (!valid) {
        tbLabelEdit_->clear();
        tbVideoPathEdit_->clear();
        tbTitleTextEdit_->clear();
        tbPositionCombo_->setCurrentIndex(0);
        tbLoopCheck_->setChecked(false);
        applyColorToButton(tbColorButton_, QString());
        return;
    }

    const TitleBarSlot &slot = workingTitleBars_[static_cast<size_t>(row)];
    tbLabelEdit_->setText(QString::fromStdString(slot.label));
    tbVideoPathEdit_->setText(QString::fromStdString(slot.videoPath));
    tbTitleTextEdit_->setText(QString::fromStdString(slot.titleText));
    const int posIdx = tbPositionCombo_->findData(static_cast<int>(slot.position));
    tbPositionCombo_->setCurrentIndex(posIdx >= 0 ? posIdx : 0);
    tbLoopCheck_->setChecked(slot.loop);
    applyColorToButton(tbColorButton_, QString::fromStdString(slot.accentColor));
}

void SettingsDialog::onTitleBarSelectionChanged(int row) {
    loadTitleBarIntoEditor(row);
    updateTitleBarButtonsState();
}

void SettingsDialog::onTitleBarEditorChanged() {
    const int row = titleBarList_->currentRow();
    if (row < 0 || row >= static_cast<int>(workingTitleBars_.size())) {
        return;
    }

    TitleBarSlot &slot = workingTitleBars_[static_cast<size_t>(row)];
    slot.label = tbLabelEdit_->text().trimmed().toStdString();
    slot.videoPath = tbVideoPathEdit_->text().trimmed().toStdString();
    slot.titleText = tbTitleTextEdit_->text().trimmed().toStdString();
    slot.position =
        static_cast<TitleBarPosition>(tbPositionCombo_->currentData().toInt());
    slot.loop = tbLoopCheck_->isChecked();
    slot.accentColor = tbColorButton_->property(kColorProp).toString().trimmed().toStdString();

    if (auto *item = titleBarList_->item(row)) {
        item->setText(!slot.label.empty()
                          ? QString::fromStdString(slot.label)
                          : tr("Title Bar %1").arg(row + 1));
    }
}

void SettingsDialog::onBrowseTitleBarVideo() {
    const QString startDir = tbVideoPathEdit_->text().trimmed();
    const QString path = QFileDialog::getOpenFileName(
        this,
        tr("Select Title Bar Video"),
        startDir,
        tr("Video Files (*.mp4 *.webm *.mov *.mkv *.avi *.gif);;All Files (*)"));
    if (path.isEmpty()) {
        return;
    }
    tbVideoPathEdit_->setText(path);
    if (tbLabelEdit_->text().trimmed().isEmpty()) {
        const QFileInfo fi(path);
        if (!fi.completeBaseName().isEmpty()) {
            tbLabelEdit_->setText(fi.completeBaseName());
        }
    }
}

void SettingsDialog::onAddTitleBar() {
    TitleBarSlot slot;
    slot.id = generateSlotId("tb_");
    const int nextNum = static_cast<int>(workingTitleBars_.size()) + 1;
    slot.label = "Title Bar " + std::to_string(nextNum);
    slot.position = TitleBarPosition::LowerThird;
    slot.loop = false;

    workingTitleBars_.push_back(slot);
    {
        QSignalBlocker listBlocker(titleBarList_);
        titleBarList_->addItem(QString::fromStdString(slot.label));
        titleBarList_->setCurrentRow(titleBarList_->count() - 1);
    }
    const int newRow = titleBarList_->currentRow();
    loadTitleBarIntoEditor(newRow);
    updateTitleBarButtonsState();
}

void SettingsDialog::onRemoveTitleBar() {
    const int row = titleBarList_->currentRow();
    if (row < 0 || row >= static_cast<int>(workingTitleBars_.size())) {
        return;
    }
    workingTitleBars_.erase(workingTitleBars_.begin() + row);
    int nextRow = -1;
    {
        QSignalBlocker listBlocker(titleBarList_);
        delete titleBarList_->takeItem(row);
        const int count = titleBarList_->count();
        if (count > 0) {
            nextRow = (row < count) ? row : count - 1;
            titleBarList_->setCurrentRow(nextRow);
        }
    }
    loadTitleBarIntoEditor(nextRow);
    updateTitleBarButtonsState();
}

void SettingsDialog::onMoveTitleBarUp() {
    const int row = titleBarList_->currentRow();
    if (row <= 0 || row >= static_cast<int>(workingTitleBars_.size())) {
        return;
    }
    std::swap(workingTitleBars_[static_cast<size_t>(row)],
              workingTitleBars_[static_cast<size_t>(row - 1)]);
    {
        QSignalBlocker listBlocker(titleBarList_);
        QListWidgetItem *item = titleBarList_->takeItem(row);
        titleBarList_->insertItem(row - 1, item);
        titleBarList_->setCurrentRow(row - 1);
    }
    loadTitleBarIntoEditor(row - 1);
    updateTitleBarButtonsState();
}

void SettingsDialog::onMoveTitleBarDown() {
    const int row = titleBarList_->currentRow();
    if (row < 0 || row >= static_cast<int>(workingTitleBars_.size()) - 1) {
        return;
    }
    std::swap(workingTitleBars_[static_cast<size_t>(row)],
              workingTitleBars_[static_cast<size_t>(row + 1)]);
    {
        QSignalBlocker listBlocker(titleBarList_);
        QListWidgetItem *item = titleBarList_->takeItem(row);
        titleBarList_->insertItem(row + 1, item);
        titleBarList_->setCurrentRow(row + 1);
    }
    loadTitleBarIntoEditor(row + 1);
    updateTitleBarButtonsState();
}

void SettingsDialog::updateTitleBarButtonsState() {
    const int count = titleBarList_->count();
    const int row = titleBarList_->currentRow();
    const bool hasSelection = (row >= 0 && row < count);

    removeTitleBarButton_->setEnabled(hasSelection);
    moveTitleBarUpButton_->setEnabled(hasSelection && row > 0);
    moveTitleBarDownButton_->setEnabled(hasSelection && row < count - 1);
}

void SettingsDialog::onSave() {
    SwitcherConfig updated = workingConfig_;
    updated.mode = static_cast<SwitcherMode>(modeCombo_->currentData().toInt());
    updated.targetSceneName = targetSceneCombo_->currentText().trimmed().toStdString();
    updated.previewLayout =
        static_cast<PreviewLayout>(previewLayoutCombo_->currentData().toInt());
    updated.autoSwapPreviewOnCut = autoSwapCheck_->isChecked();

    updated.cameras.clear();
    updated.cameras.reserve(static_cast<size_t>(cameraTable_->rowCount()));
    for (int row = 0; row < cameraTable_->rowCount(); ++row) {
        updated.cameras.push_back(readCameraRow(row));
    }

    updated.overlays.clear();
    updated.overlays.reserve(static_cast<size_t>(overlayTable_->rowCount()));
    for (int row = 0; row < overlayTable_->rowCount(); ++row) {
        updated.overlays.push_back(readOverlayRow(row));
    }

    updated.titleBars.clear();
    updated.titleBars.reserve(workingTitleBars_.size());
    for (size_t i = 0; i < workingTitleBars_.size(); ++i) {
        TitleBarSlot slot = workingTitleBars_[i];
        if (slot.id.empty()) {
            slot.id = generateSlotId("tb_");
        }
        if (slot.label.empty()) {
            const QFileInfo fi(QString::fromStdString(slot.videoPath));
            slot.label = !fi.completeBaseName().isEmpty()
                             ? fi.completeBaseName().toStdString()
                             : ("Title Bar " + std::to_string(i + 1));
        }
        updated.titleBars.push_back(std::move(slot));
    }

    if (controller_) {
        controller_->applyConfig(updated);
    }
    accept();
}

} // namespace obs_switcher
