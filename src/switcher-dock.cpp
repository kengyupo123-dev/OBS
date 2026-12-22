#include "switcher-dock.hpp"
#include "obs-preview-widget.hpp"
#include "settings-dialog.hpp"
#include "switcher-controller.hpp"

#include <QColor>
#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QSlider>
#include <QSpinBox>
#include <QUuid>
#include <QVBoxLayout>

#include <algorithm>

namespace obs_switcher {

namespace {

constexpr int kMinButtonWidth = 108;
constexpr int kMinColumns = 2;
constexpr int kMaxColumns = 8;

constexpr int kMinMultiviewCardWidth = 176;
constexpr int kMinMultiviewColumns = 1;
constexpr int kMaxMultiviewColumns = 4;

constexpr int kTBarEndStopThreshold = 1010;

QString buildDockStylesheet() {
    return QStringLiteral(
        "QFrame#SwitcherDockRoot {"
        "  background-color: #181a1f;"
        "  color: #e6e8ec;"
        "}"
        "QFrame#HeaderBar, QFrame#BusSection, QFrame#TransitionBar {"
        "  background-color: #21242b;"
        "  border: 1px solid #303540;"
        "  border-radius: 6px;"
        "}"
        "QFrame#PvwMonitorFrame {"
        "  background-color: #14161a;"
        "  border: 2px solid #2e7d32;"
        "  border-radius: 6px;"
        "}"
        "QFrame#PgmMonitorFrame {"
        "  background-color: #14161a;"
        "  border: 2px solid #c62828;"
        "  border-radius: 6px;"
        "}"
        "QLabel#MonitorTitle {"
        "  color: #dfe3ea;"
        "  font-size: 11px;"
        "  font-weight: 600;"
        "}"
        "QLabel#BusBadgePgm {"
        "  background-color: #b71c1c;"
        "  color: #ffffff;"
        "  border-radius: 4px;"
        "  padding: 2px 8px;"
        "  font-weight: 800;"
        "  font-size: 11px;"
        "  letter-spacing: 1px;"
        "}"
        "QLabel#BusBadgePvw {"
        "  background-color: #1b5e20;"
        "  color: #ffffff;"
        "  border-radius: 4px;"
        "  padding: 2px 8px;"
        "  font-weight: 800;"
        "  font-size: 11px;"
        "  letter-spacing: 1px;"
        "}"
        "QLabel#BusBadgeDsk {"
        "  background-color: #b45309;"
        "  color: #ffffff;"
        "  border-radius: 4px;"
        "  padding: 2px 8px;"
        "  font-weight: 800;"
        "  font-size: 11px;"
        "  letter-spacing: 1px;"
        "}"
        "QLabel#BusBadgeTitleBar {"
        "  background-color: #0e7490;"
        "  color: #ffffff;"
        "  border-radius: 4px;"
        "  padding: 2px 8px;"
        "  font-weight: 800;"
        "  font-size: 11px;"
        "  letter-spacing: 1px;"
        "}"
        "QLabel#TBarBadge {"
        "  background-color: #2d323e;"
        "  color: #cfd5df;"
        "  border: 1px solid #454d5e;"
        "  border-radius: 4px;"
        "  padding: 2px 6px;"
        "  font-weight: 800;"
        "  font-size: 10px;"
        "  letter-spacing: 0.8px;"
        "}"
        "QLabel#TBarPercent {"
        "  color: #e6e8ec;"
        "  font-weight: 700;"
        "  font-size: 11px;"
        "}"
        "QLabel#BusStatusLabel {"
        "  color: #9aa3b2;"
        "  font-size: 11px;"
        "  font-weight: 600;"
        "}"
        "QLabel#FieldLabel {"
        "  color: #a9b2c0;"
        "  font-size: 11px;"
        "  font-weight: 600;"
        "}"
        "QLabel#DskEmptyLabel {"
        "  color: #7c8596;"
        "  font-size: 11px;"
        "  font-style: italic;"
        "  padding: 2px 0;"
        "}"
        "QComboBox, QSpinBox {"
        "  background-color: #2a2e37;"
        "  color: #f0f2f5;"
        "  border: 1px solid #3d4350;"
        "  border-radius: 4px;"
        "  padding: 3px 7px;"
        "  min-height: 22px;"
        "  font-size: 12px;"
        "}"
        "QComboBox:hover, QSpinBox:hover {"
        "  border-color: #555e70;"
        "}"
        "QComboBox:focus, QSpinBox:focus {"
        "  border-color: #5b9bd5;"
        "}"
        "QSlider#TBarSlider::groove:horizontal {"
        "  height: 10px;"
        "  background-color: #14161a;"
        "  border: 1px solid #3c4250;"
        "  border-radius: 5px;"
        "}"
        "QSlider#TBarSlider::handle:horizontal {"
        "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1, "
        "    stop:0 #f1f5f9, stop:0.45 #94a3b8, stop:0.5 #dc2626, stop:1 #64748b);"
        "  border: 1px solid #e2e8f0;"
        "  width: 24px;"
        "  height: 22px;"
        "  margin: -7px 0;"
        "  border-radius: 4px;"
        "}"
        "QSlider#TBarSlider::handle:horizontal:hover {"
        "  border-color: #f87171;"
        "}"
        "QSlider#TBarSlider::handle:horizontal:disabled {"
        "  background-color: #3a3f4b;"
        "  border-color: #4b5263;"
        "}"
        "QPushButton#SettingsButton, QPushButton#ClearAllDskButton {"
        "  background-color: #2b303a;"
        "  color: #dfe3ea;"
        "  border: 1px solid #3f4654;"
        "  border-radius: 4px;"
        "  padding: 3px 9px;"
        "  font-weight: 600;"
        "  font-size: 11px;"
        "}"
        "QPushButton#SettingsButton:hover, QPushButton#ClearAllDskButton:hover {"
        "  background-color: #363c49;"
        "  border-color: #566073;"
        "}"
        "QPushButton#ClearAllDskButton:disabled {"
        "  background-color: #22252c;"
        "  color: #5b6373;"
        "  border-color: #2e323b;"
        "}"
        "QPushButton#CutButton {"
        "  background-color: #3a3f4b;"
        "  color: #ffffff;"
        "  border: 2px solid #5a6375;"
        "  border-radius: 6px;"
        "  font-weight: 800;"
        "  font-size: 14px;"
        "  letter-spacing: 1px;"
        "  min-height: 38px;"
        "  min-width: 78px;"
        "}"
        "QPushButton#CutButton:hover {"
        "  background-color: #484f5e;"
        "  border-color: #f59e0b;"
        "}"
        "QPushButton#CutButton:pressed {"
        "  background-color: #d97706;"
        "  border-color: #fbbf24;"
        "}"
        "QPushButton#AutoButton {"
        "  background-color: #991b1b;"
        "  color: #ffffff;"
        "  border: 2px solid #dc2626;"
        "  border-radius: 6px;"
        "  font-weight: 800;"
        "  font-size: 14px;"
        "  letter-spacing: 1px;"
        "  min-height: 38px;"
        "  min-width: 78px;"
        "}"
        "QPushButton#AutoButton:hover {"
        "  background-color: #b91c1c;"
        "  border-color: #ef4444;"
        "}"
        "QPushButton#AutoButton:pressed {"
        "  background-color: #7f1d1d;"
        "  border-color: #f87171;"
        "}"
        "QPushButton#EmptyStateButton {"
        "  background-color: #252932;"
        "  color: #a9b2c0;"
        "  border: 1px dashed #4a5263;"
        "  border-radius: 6px;"
        "  padding: 18px 12px;"
        "  font-size: 12px;"
        "}"
        "QPushButton#EmptyStateButton:hover {"
        "  background-color: #2d323e;"
        "  color: #ffffff;"
        "  border-color: #5b9bd5;"
        "}"
        "QScrollArea {"
        "  background: transparent;"
        "  border: none;"
        "}"
    );
}

} // namespace

SwitcherDock::SwitcherDock(SwitcherController *controller, QWidget *parent)
    : QFrame(parent), controller_(controller) {
    setObjectName(QStringLiteral("SwitcherDockRoot"));
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(300, 300);

    setupUi();
    setupShortcuts();
    connectControllerSignals();
    refreshAllFromController();
}

SwitcherDock::~SwitcherDock() {
    onShuttingDown();
}

void SwitcherDock::setupUi() {
    setStyleSheet(buildDockStylesheet());

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(8, 8, 8, 8);
    rootLayout->setSpacing(8);

    // -------------------------------------------------------------------------
    // Header Bar: Mode toggle, Preview layout, Target Scene, Studio badge, Settings
    // -------------------------------------------------------------------------
    auto *headerBar = new QFrame(this);
    headerBar->setObjectName(QStringLiteral("HeaderBar"));
    auto *headerVBox = new QVBoxLayout(headerBar);
    headerVBox->setContentsMargins(8, 6, 8, 6);
    headerVBox->setSpacing(6);

    auto *headerTopRow = new QHBoxLayout();
    headerTopRow->setSpacing(6);

    modeCombo_ = new QComboBox(headerBar);
    modeCombo_->addItem(tr("Scene Mode"), static_cast<int>(SwitcherMode::Scene));
    modeCombo_->addItem(tr("Source Mode"), static_cast<int>(SwitcherMode::Source));
    modeCombo_->setToolTip(tr("Switch between Scene Mode and Source Mode"));
    modeCombo_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    previewLayoutCombo_ = new QComboBox(headerBar);
    previewLayoutCombo_->addItem(tr("PVW + PGM"),
                                 static_cast<int>(PreviewLayout::PvwPgm));
    previewLayoutCombo_->addItem(tr("Multiview"),
                                 static_cast<int>(PreviewLayout::Multiview));
    previewLayoutCombo_->addItem(tr("Preview Off"),
                                 static_cast<int>(PreviewLayout::Off));
    previewLayoutCombo_->setToolTip(
        tr("Live video preview layout (PVW + PGM, Multiview grid, or Off)"));
    previewLayoutCombo_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);

    studioBadgeLabel_ = new QLabel(tr("STUDIO OFF"), headerBar);
    studioBadgeLabel_->setAlignment(Qt::AlignCenter);
    studioBadgeLabel_->setToolTip(tr("OBS Studio Mode status"));

    settingsButton_ =
        new QPushButton(QString::fromUtf8("\xE2\x9A\x99 ") + tr("Settings"), headerBar);
    settingsButton_->setObjectName(QStringLiteral("SettingsButton"));
    settingsButton_->setToolTip(tr("Configure camera slots, overlays, and settings (Ctrl+,)"));
    settingsButton_->setCursor(Qt::PointingHandCursor);

    headerTopRow->addWidget(modeCombo_, 1);
    headerTopRow->addWidget(previewLayoutCombo_);
    headerTopRow->addWidget(studioBadgeLabel_);
    headerTopRow->addWidget(settingsButton_);
    headerVBox->addLayout(headerTopRow);

    auto *targetRow = new QHBoxLayout();
    targetRow->setSpacing(6);
    targetSceneLabel_ = new QLabel(tr("Target Scene:"), headerBar);
    targetSceneLabel_->setObjectName(QStringLiteral("FieldLabel"));
    targetSceneCombo_ = new QComboBox(headerBar);
    targetSceneCombo_->setToolTip(tr("OBS Scene containing the camera sources (Source Mode)"));
    targetSceneCombo_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    targetRow->addWidget(targetSceneLabel_);
    targetRow->addWidget(targetSceneCombo_, 1);
    headerVBox->addLayout(targetRow);

    rootLayout->addWidget(headerBar);

    // -------------------------------------------------------------------------
    // Scrollable Body: Live Video Preview + Camera Buses + DSK / Overlays
    // -------------------------------------------------------------------------
    auto *scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto *busesHost = new QWidget(scrollArea);
    busesHost->setStyleSheet(QStringLiteral("background: transparent;"));
    auto *busesLayout = new QVBoxLayout(busesHost);
    busesLayout->setContentsMargins(0, 0, 0, 0);
    busesLayout->setSpacing(8);

    // Live Video Preview Host (PVW+PGM monitors OR Multiview grid)
    previewHost_ = new QWidget(busesHost);
    auto *previewHostLayout = new QVBoxLayout(previewHost_);
    previewHostLayout->setContentsMargins(0, 0, 0, 0);
    previewHostLayout->setSpacing(6);

    // 1) PVW + PGM side-by-side monitors
    pvwPgmContainer_ = new QWidget(previewHost_);
    auto *pvwPgmLayout = new QHBoxLayout(pvwPgmContainer_);
    pvwPgmLayout->setContentsMargins(0, 0, 0, 0);
    pvwPgmLayout->setSpacing(8);

    pvwMonitorFrame_ = new QFrame(pvwPgmContainer_);
    pvwMonitorFrame_->setObjectName(QStringLiteral("PvwMonitorFrame"));
    auto *pvwMonVBox = new QVBoxLayout(pvwMonitorFrame_);
    pvwMonVBox->setContentsMargins(4, 4, 4, 4);
    pvwMonVBox->setSpacing(4);

    auto *pvwMonHeader = new QHBoxLayout();
    pvwMonHeader->setSpacing(6);
    auto *pvwMonBadge = new QLabel(tr("PREVIEW"), pvwMonitorFrame_);
    pvwMonBadge->setObjectName(QStringLiteral("BusBadgePvw"));
    pvwMonitorLabel_ = new QLabel(QString::fromUtf8("\xE2\x80\x94"), pvwMonitorFrame_);
    pvwMonitorLabel_->setObjectName(QStringLiteral("MonitorTitle"));
    pvwMonHeader->addWidget(pvwMonBadge);
    pvwMonHeader->addWidget(pvwMonitorLabel_, 1);
    pvwMonVBox->addLayout(pvwMonHeader);

    pvwPreviewWidget_ = new ObsPreviewWidget(pvwMonitorFrame_);
    pvwPreviewWidget_->setToolTip(tr("Live Preview monitor"));
    pvwMonVBox->addWidget(pvwPreviewWidget_, 1);

    pgmMonitorFrame_ = new QFrame(pvwPgmContainer_);
    pgmMonitorFrame_->setObjectName(QStringLiteral("PgmMonitorFrame"));
    auto *pgmMonVBox = new QVBoxLayout(pgmMonitorFrame_);
    pgmMonVBox->setContentsMargins(4, 4, 4, 4);
    pgmMonVBox->setSpacing(4);

    auto *pgmMonHeader = new QHBoxLayout();
    pgmMonHeader->setSpacing(6);
    auto *pgmMonBadge = new QLabel(tr("PROGRAM"), pgmMonitorFrame_);
    pgmMonBadge->setObjectName(QStringLiteral("BusBadgePgm"));
    pgmMonitorLabel_ = new QLabel(QString::fromUtf8("\xE2\x80\x94"), pgmMonitorFrame_);
    pgmMonitorLabel_->setObjectName(QStringLiteral("MonitorTitle"));
    pgmMonHeader->addWidget(pgmMonBadge);
    pgmMonHeader->addWidget(pgmMonitorLabel_, 1);
    pgmMonVBox->addLayout(pgmMonHeader);

    pgmPreviewWidget_ = new ObsPreviewWidget(pgmMonitorFrame_);
    pgmPreviewWidget_->setToolTip(tr("Live Program (On Air) monitor"));
    pgmMonVBox->addWidget(pgmPreviewWidget_, 1);

    pvwPgmLayout->addWidget(pvwMonitorFrame_, 1);
    pvwPgmLayout->addWidget(pgmMonitorFrame_, 1);
    previewHostLayout->addWidget(pvwPgmContainer_);

    // 2) Multiview grid container
    multiviewContainer_ = new QWidget(previewHost_);
    multiviewGridLayout_ = new QGridLayout(multiviewContainer_);
    multiviewGridLayout_->setContentsMargins(0, 0, 0, 0);
    multiviewGridLayout_->setSpacing(6);
    previewHostLayout->addWidget(multiviewContainer_);

    busesLayout->addWidget(previewHost_);

    // Empty state prompt (shown when 0 cameras configured)
    emptyStateButton_ = new QPushButton(
        tr("No cameras configured — Click here or Settings to add cameras"),
        busesHost);
    emptyStateButton_->setObjectName(QStringLiteral("EmptyStateButton"));
    emptyStateButton_->setCursor(Qt::PointingHandCursor);
    emptyStateButton_->setVisible(false);
    busesLayout->addWidget(emptyStateButton_);

    // Program (PGM) Bus Section
    pgmSection_ = new QFrame(busesHost);
    pgmSection_->setObjectName(QStringLiteral("BusSection"));
    auto *pgmVBox = new QVBoxLayout(pgmSection_);
    pgmVBox->setContentsMargins(8, 6, 8, 8);
    pgmVBox->setSpacing(6);

    auto *pgmHeader = new QHBoxLayout();
    auto *pgmBadge = new QLabel(tr("PGM"), pgmSection_);
    pgmBadge->setObjectName(QStringLiteral("BusBadgePgm"));
    pgmActiveLabel_ =
        new QLabel(tr("ON AIR: ") + QString::fromUtf8("\xE2\x80\x94"), pgmSection_);
    pgmActiveLabel_->setObjectName(QStringLiteral("BusStatusLabel"));
    pgmHeader->addWidget(pgmBadge);
    pgmHeader->addWidget(pgmActiveLabel_, 1);
    pgmVBox->addLayout(pgmHeader);

    pgmGridContainer_ = new QWidget(pgmSection_);
    pgmGridLayout_ = new QGridLayout(pgmGridContainer_);
    pgmGridLayout_->setContentsMargins(0, 0, 0, 0);
    pgmGridLayout_->setSpacing(6);
    pgmVBox->addWidget(pgmGridContainer_);

    busesLayout->addWidget(pgmSection_);

    // Preview (PVW) Bus Section
    pvwSection_ = new QFrame(busesHost);
    pvwSection_->setObjectName(QStringLiteral("BusSection"));
    auto *pvwVBox = new QVBoxLayout(pvwSection_);
    pvwVBox->setContentsMargins(8, 6, 8, 8);
    pvwVBox->setSpacing(6);

    auto *pvwHeader = new QHBoxLayout();
    auto *pvwBadge = new QLabel(tr("PVW"), pvwSection_);
    pvwBadge->setObjectName(QStringLiteral("BusBadgePvw"));
    pvwActiveLabel_ =
        new QLabel(tr("NEXT: ") + QString::fromUtf8("\xE2\x80\x94"), pvwSection_);
    pvwActiveLabel_->setObjectName(QStringLiteral("BusStatusLabel"));
    pvwHeader->addWidget(pvwBadge);
    pvwHeader->addWidget(pvwActiveLabel_, 1);
    pvwVBox->addLayout(pvwHeader);

    pvwGridContainer_ = new QWidget(pvwSection_);
    pvwGridLayout_ = new QGridLayout(pvwGridContainer_);
    pvwGridLayout_->setContentsMargins(0, 0, 0, 0);
    pvwGridLayout_->setSpacing(6);
    pvwVBox->addWidget(pvwGridContainer_);

    busesLayout->addWidget(pvwSection_);

    // DSK / Overlays Quick-Toggle Section
    dskSection_ = new QFrame(busesHost);
    dskSection_->setObjectName(QStringLiteral("BusSection"));
    auto *dskVBox = new QVBoxLayout(dskSection_);
    dskVBox->setContentsMargins(8, 6, 8, 8);
    dskVBox->setSpacing(6);

    auto *dskHeader = new QHBoxLayout();
    auto *dskBadge = new QLabel(tr("DSK / OVERLAYS"), dskSection_);
    dskBadge->setObjectName(QStringLiteral("BusBadgeDsk"));
    dskClearAllButton_ = new QPushButton(tr("CLEAR ALL"), dskSection_);
    dskClearAllButton_->setObjectName(QStringLiteral("ClearAllDskButton"));
    dskClearAllButton_->setCursor(Qt::PointingHandCursor);
    dskClearAllButton_->setToolTip(tr("Hide all configured DSK / Overlay sources"));
    dskHeader->addWidget(dskBadge);
    dskHeader->addStretch(1);
    dskHeader->addWidget(dskClearAllButton_);
    dskVBox->addLayout(dskHeader);

    dskEmptyLabel_ = new QLabel(
        tr("No overlays configured — add in Settings -> DSK / Overlays"), dskSection_);
    dskEmptyLabel_->setObjectName(QStringLiteral("DskEmptyLabel"));
    dskVBox->addWidget(dskEmptyLabel_);

    dskGridContainer_ = new QWidget(dskSection_);
    dskGridLayout_ = new QGridLayout(dskGridContainer_);
    dskGridLayout_->setContentsMargins(0, 0, 0, 0);
    dskGridLayout_->setSpacing(6);
    dskVBox->addWidget(dskGridContainer_);

    busesLayout->addWidget(dskSection_);

    // Title Bar (VDO) Playback Section
    titleBarSection_ = new QFrame(busesHost);
    titleBarSection_->setObjectName(QStringLiteral("BusSection"));
    auto *tbVBox = new QVBoxLayout(titleBarSection_);
    tbVBox->setContentsMargins(8, 6, 8, 8);
    tbVBox->setSpacing(6);

    auto *tbHeader = new QHBoxLayout();
    tbHeader->setSpacing(6);
    auto *tbBadge = new QLabel(tr("TITLE BAR (VDO)"), titleBarSection_);
    tbBadge->setObjectName(QStringLiteral("BusBadgeTitleBar"));

    titleBarAddButton_ = new QPushButton(tr("+ Add VDO"), titleBarSection_);
    titleBarAddButton_->setObjectName(QStringLiteral("ClearAllDskButton"));
    titleBarAddButton_->setCursor(Qt::PointingHandCursor);
    titleBarAddButton_->setToolTip(
        tr("Pick a local video file (.mp4/.webm/.mov) to add as a Title Bar"));

    titleBarStopButton_ = new QPushButton(tr("STOP"), titleBarSection_);
    titleBarStopButton_->setObjectName(QStringLiteral("ClearAllDskButton"));
    titleBarStopButton_->setCursor(Qt::PointingHandCursor);
    titleBarStopButton_->setToolTip(tr("Stop and hide the currently playing Title Bar video"));

    tbHeader->addWidget(tbBadge);
    tbHeader->addStretch(1);
    tbHeader->addWidget(titleBarAddButton_);
    tbHeader->addWidget(titleBarStopButton_);
    tbVBox->addLayout(tbHeader);

    titleBarEmptyLabel_ = new QLabel(
        tr("No Title Bar videos — click \"+ Add VDO\" or Settings -> Title Bar (VDO)"),
        titleBarSection_);
    titleBarEmptyLabel_->setObjectName(QStringLiteral("DskEmptyLabel"));
    tbVBox->addWidget(titleBarEmptyLabel_);

    titleBarGridContainer_ = new QWidget(titleBarSection_);
    titleBarGridLayout_ = new QGridLayout(titleBarGridContainer_);
    titleBarGridLayout_->setContentsMargins(0, 0, 0, 0);
    titleBarGridLayout_->setSpacing(6);
    tbVBox->addWidget(titleBarGridContainer_);

    busesLayout->addWidget(titleBarSection_);
    busesLayout->addStretch(1);

    scrollArea->setWidget(busesHost);
    rootLayout->addWidget(scrollArea, 1);

    // -------------------------------------------------------------------------
    // Transition Controls Bar: CUT, AUTO, T-Bar Fader, Transition, Duration
    // -------------------------------------------------------------------------
    auto *transitionBar = new QFrame(this);
    transitionBar->setObjectName(QStringLiteral("TransitionBar"));
    auto *transVBox = new QVBoxLayout(transitionBar);
    transVBox->setContentsMargins(8, 8, 8, 8);
    transVBox->setSpacing(8);

    auto *actionButtonsRow = new QHBoxLayout();
    actionButtonsRow->setSpacing(8);

    cutButton_ = new QPushButton(tr("CUT"), transitionBar);
    cutButton_->setObjectName(QStringLiteral("CutButton"));
    cutButton_->setCursor(Qt::PointingHandCursor);
    cutButton_->setToolTip(tr("Instant cut from Preview to Program (Space)"));

    autoButton_ = new QPushButton(tr("AUTO"), transitionBar);
    autoButton_->setObjectName(QStringLiteral("AutoButton"));
    autoButton_->setCursor(Qt::PointingHandCursor);
    autoButton_->setToolTip(
        tr("Transition Preview to Program using selected transition (Ctrl+Space)"));

    actionButtonsRow->addWidget(cutButton_, 1);
    actionButtonsRow->addWidget(autoButton_, 1);
    transVBox->addLayout(actionButtonsRow);

    // T-Bar Manual Transition Fader row
    auto *tbarRow = new QHBoxLayout();
    tbarRow->setSpacing(8);

    auto *tbarBadge = new QLabel(tr("T-BAR"), transitionBar);
    tbarBadge->setObjectName(QStringLiteral("TBarBadge"));

    tbarSlider_ = new QSlider(Qt::Horizontal, transitionBar);
    tbarSlider_->setObjectName(QStringLiteral("TBarSlider"));
    tbarSlider_->setRange(0, SwitcherController::kTBarMax);
    tbarSlider_->setValue(0);
    tbarSlider_->setTracking(true);
    tbarSlider_->setCursor(Qt::OpenHandCursor);

    tbarPercentLabel_ = new QLabel(QStringLiteral("0%"), transitionBar);
    tbarPercentLabel_->setObjectName(QStringLiteral("TBarPercent"));
    tbarPercentLabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    tbarPercentLabel_->setFixedWidth(36);

    tbarRow->addWidget(tbarBadge);
    tbarRow->addWidget(tbarSlider_, 1);
    tbarRow->addWidget(tbarPercentLabel_);
    transVBox->addLayout(tbarRow);

    auto *transSettingsRow = new QHBoxLayout();
    transSettingsRow->setSpacing(6);

    auto *transLabel = new QLabel(tr("Transition:"), transitionBar);
    transLabel->setObjectName(QStringLiteral("FieldLabel"));

    transitionCombo_ = new QComboBox(transitionBar);
    transitionCombo_->setToolTip(tr("Transition effect used by AUTO and T-Bar"));
    transitionCombo_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    durationSpin_ = new QSpinBox(transitionBar);
    durationSpin_->setRange(kMinTransitionDurationMs, kMaxTransitionDurationMs);
    durationSpin_->setSingleStep(50);
    durationSpin_->setValue(kDefaultTransitionDurationMs);
    durationSpin_->setSuffix(tr(" ms"));
    durationSpin_->setToolTip(tr("Transition duration in milliseconds"));
    durationSpin_->setFixedWidth(94);

    transSettingsRow->addWidget(transLabel);
    transSettingsRow->addWidget(transitionCombo_, 1);
    transSettingsRow->addWidget(durationSpin_);
    transVBox->addLayout(transSettingsRow);

    rootLayout->addWidget(transitionBar);

    // Local UI signal wiring
    connect(modeCombo_, &QComboBox::currentIndexChanged,
            this, &SwitcherDock::onModeComboChanged);
    connect(previewLayoutCombo_, &QComboBox::currentIndexChanged,
            this, &SwitcherDock::onPreviewLayoutComboChanged);
    connect(targetSceneCombo_, &QComboBox::currentIndexChanged,
            this, &SwitcherDock::onTargetSceneComboChanged);
    connect(settingsButton_, &QPushButton::clicked,
            this, &SwitcherDock::onOpenSettings);
    connect(emptyStateButton_, &QPushButton::clicked,
            this, &SwitcherDock::onOpenSettings);
    connect(transitionCombo_, &QComboBox::currentIndexChanged,
            this, &SwitcherDock::onTransitionComboChanged);
    connect(durationSpin_, &QSpinBox::valueChanged,
            this, &SwitcherDock::onDurationChanged);
    connect(tbarSlider_, &QSlider::sliderPressed,
            this, &SwitcherDock::onTBarPressed);
    connect(tbarSlider_, &QSlider::valueChanged,
            this, &SwitcherDock::onTBarValueChanged);
    connect(tbarSlider_, &QSlider::sliderReleased,
            this, &SwitcherDock::onTBarReleased);

    connect(dskClearAllButton_, &QPushButton::clicked, this, [this]() {
        if (controller_) {
            controller_->clearAllOverlays();
        }
    });
    connect(titleBarAddButton_, &QPushButton::clicked,
            this, &SwitcherDock::onQuickAddTitleBar);
    connect(titleBarStopButton_, &QPushButton::clicked, this, [this]() {
        if (controller_) {
            controller_->stopTitleBar();
        }
    });

    connect(cutButton_, &QPushButton::clicked, this, [this]() {
        if (controller_) {
            controller_->executeCut();
        }
    });
    connect(autoButton_, &QPushButton::clicked, this, [this]() {
        if (controller_) {
            controller_->executeAuto();
        }
    });
}

void SwitcherDock::setupShortcuts() {
    auto addDockShortcut = [this](const QKeySequence &seq, auto handler) {
        auto *sc = new QShortcut(seq, this);
        sc->setContext(Qt::WidgetWithChildrenShortcut);
        connect(sc, &QShortcut::activated, this, handler);
        shortcuts_.push_back(sc);
    };

    // Keys 1..9 -> Queue camera 1..9 in Preview (PVW)
    // Alt+1..Alt+9 -> Immediate cut camera 1..9 to Program (PGM)
    for (int i = 0; i < 9; ++i) {
        const int idx = i;
        addDockShortcut(QKeySequence(QStringLiteral("%1").arg(i + 1)), [this, idx]() {
            if (controller_ &&
                idx < static_cast<int>(controller_->config().cameras.size())) {
                controller_->selectPreview(idx);
            }
        });
        addDockShortcut(QKeySequence(QStringLiteral("Alt+%1").arg(i + 1)), [this, idx]() {
            if (controller_ &&
                idx < static_cast<int>(controller_->config().cameras.size())) {
                controller_->cutToProgram(idx);
            }
        });
    }

    // Space -> CUT, Ctrl+Space -> AUTO, Ctrl+, -> Settings
    addDockShortcut(QKeySequence(Qt::Key_Space), [this]() {
        if (controller_) {
            controller_->executeCut();
        }
    });
    addDockShortcut(QKeySequence(QStringLiteral("Ctrl+Space")), [this]() {
        if (controller_) {
            controller_->executeAuto();
        }
    });
    addDockShortcut(QKeySequence(QStringLiteral("Ctrl+,")), [this]() {
        onOpenSettings();
    });
}

void SwitcherDock::connectControllerSignals() {
    if (!controller_) {
        return;
    }
    connect(controller_, &SwitcherController::stateChanged,
            this, &SwitcherDock::onStateChanged);
    connect(controller_, &SwitcherController::configChanged,
            this, &SwitcherDock::onConfigChanged);
    connect(controller_, &SwitcherController::obsListsChanged,
            this, &SwitcherDock::onObsListsChanged);
    connect(controller_, &SwitcherController::studioModeChanged,
            this, &SwitcherDock::onStudioModeChanged);
    connect(controller_, &SwitcherController::shuttingDown,
            this, &SwitcherDock::onShuttingDown);
}

void SwitcherDock::onShuttingDown() {
    if (shuttingDown_) {
        return;
    }
    shuttingDown_ = true;

    if (pvwPreviewWidget_) {
        pvwPreviewWidget_->shutdownDisplay();
    }
    if (pgmPreviewWidget_) {
        pgmPreviewWidget_->shutdownDisplay();
    }
    for (const MultiviewCard &card : multiviewCards_) {
        if (card.preview) {
            card.preview->shutdownDisplay();
        }
    }
}

void SwitcherDock::resizeEvent(QResizeEvent *event) {
    QFrame::resizeEvent(event);
    const int availWidth = event->size().width() - 36;
    const int cols = computeColumnCount(availWidth);
    if (cols != currentColumns_) {
        currentColumns_ = cols;
        reflowBusGrids(currentColumns_);
        reflowDskGrid(currentColumns_);
        reflowTitleBarGrid(currentColumns_);
    }
    const int mvCols = computeMultiviewColumnCount(availWidth);
    if (mvCols != currentMultiviewColumns_) {
        currentMultiviewColumns_ = mvCols;
        reflowMultiviewGrid(currentMultiviewColumns_);
    }
}

int SwitcherDock::computeColumnCount(int availableWidth) const {
    if (availableWidth <= 0) {
        return currentColumns_;
    }
    const int rawCols = availableWidth / kMinButtonWidth;
    return std::clamp(rawCols, kMinColumns, kMaxColumns);
}

int SwitcherDock::computeMultiviewColumnCount(int availableWidth) const {
    if (availableWidth <= 0) {
        return currentMultiviewColumns_;
    }
    const int rawCols = availableWidth / kMinMultiviewCardWidth;
    return std::clamp(rawCols, kMinMultiviewColumns, kMaxMultiviewColumns);
}

void SwitcherDock::refreshAllFromController() {
    refreshObsDropdowns();
    updateHeaderControls();
    updateTransitionControls();
    rebuildCameraBuses();
    rebuildDskButtons();
    rebuildTitleBarButtons();
    rebuildMultiviewCards();
    updatePreviewLayoutVisibility();
    updateStudioModeBadge(controller_ ? controller_->isStudioModeEnabled() : false);
    updateTBarTooltip();
    updatePreviewSources();
    updateTallyHighlights();
    updateDskHighlights();
    updateTitleBarHighlights();
}

void SwitcherDock::onStateChanged(const SwitcherState &state) {
    if (shuttingDown_) {
        return;
    }
    updateStudioModeBadge(state.studioModeEnabled);
    updateTBarTooltip();
    updatePreviewSources();
    updateTallyHighlights();
    updateDskHighlights();
    updateTitleBarHighlights();
}

void SwitcherDock::onConfigChanged(const SwitcherConfig &) {
    if (shuttingDown_) {
        return;
    }
    updateHeaderControls();
    updateTransitionControls();
    rebuildCameraBuses();
    rebuildDskButtons();
    rebuildTitleBarButtons();
    rebuildMultiviewCards();
    updatePreviewLayoutVisibility();
    updateTBarTooltip();
    updatePreviewSources();
    updateTallyHighlights();
    updateDskHighlights();
    updateTitleBarHighlights();
}

void SwitcherDock::onObsListsChanged() {
    if (shuttingDown_) {
        return;
    }
    refreshObsDropdowns();
    updateHeaderControls();
    updateTransitionControls();
    updatePreviewSources();
}

void SwitcherDock::onStudioModeChanged(bool enabled) {
    updateStudioModeBadge(enabled);
    updateTBarTooltip();
}

void SwitcherDock::refreshObsDropdowns() {
    if (!controller_) {
        return;
    }

    // Target scenes dropdown (Source Mode)
    {
        QSignalBlocker blocker(targetSceneCombo_);
        const QString desired =
            QString::fromStdString(controller_->config().targetSceneName);
        targetSceneCombo_->clear();
        const QStringList scenes = controller_->availableScenes();
        targetSceneCombo_->addItems(scenes);

        if (!desired.isEmpty()) {
            int idx = targetSceneCombo_->findText(desired);
            if (idx < 0) {
                targetSceneCombo_->addItem(desired);
                idx = targetSceneCombo_->count() - 1;
            }
            targetSceneCombo_->setCurrentIndex(idx);
        } else if (targetSceneCombo_->count() > 0) {
            targetSceneCombo_->setCurrentIndex(0);
        }
    }

    // Transitions dropdown
    {
        QSignalBlocker blocker(transitionCombo_);
        const QString desired =
            QString::fromStdString(controller_->config().transitionName);
        transitionCombo_->clear();
        QStringList transitions = controller_->availableTransitions();
        if (transitions.isEmpty()) {
            transitions.append(QStringLiteral("Fade"));
        }
        transitionCombo_->addItems(transitions);

        if (!desired.isEmpty()) {
            int idx = transitionCombo_->findText(desired);
            if (idx < 0) {
                transitionCombo_->addItem(desired);
                idx = transitionCombo_->count() - 1;
            }
            transitionCombo_->setCurrentIndex(idx);
        } else if (transitionCombo_->count() > 0) {
            transitionCombo_->setCurrentIndex(0);
        }
    }
}

void SwitcherDock::updateHeaderControls() {
    if (!controller_) {
        return;
    }
    const SwitcherConfig &cfg = controller_->config();

    {
        QSignalBlocker blocker(modeCombo_);
        const int idx = modeCombo_->findData(static_cast<int>(cfg.mode));
        if (idx >= 0) {
            modeCombo_->setCurrentIndex(idx);
        }
    }

    {
        QSignalBlocker blocker(previewLayoutCombo_);
        const int idx =
            previewLayoutCombo_->findData(static_cast<int>(cfg.previewLayout));
        if (idx >= 0) {
            previewLayoutCombo_->setCurrentIndex(idx);
        }
    }

    const bool isSourceMode = (cfg.mode == SwitcherMode::Source);
    targetSceneLabel_->setVisible(isSourceMode);
    targetSceneCombo_->setVisible(isSourceMode);
    targetSceneCombo_->setEnabled(isSourceMode);

    if (isSourceMode) {
        QSignalBlocker blocker(targetSceneCombo_);
        const QString desired = QString::fromStdString(cfg.targetSceneName);
        if (!desired.isEmpty()) {
            int idx = targetSceneCombo_->findText(desired);
            if (idx < 0) {
                targetSceneCombo_->addItem(desired);
                idx = targetSceneCombo_->count() - 1;
            }
            targetSceneCombo_->setCurrentIndex(idx);
        }
    }
}

void SwitcherDock::updateStudioModeBadge(bool enabled) {
    if (enabled) {
        studioBadgeLabel_->setText(tr("STUDIO ON"));
        studioBadgeLabel_->setStyleSheet(QStringLiteral(
            "QLabel {"
            "  background-color: #0e7490;"
            "  color: #ecfeff;"
            "  border: 1px solid #22d3ee;"
            "  border-radius: 4px;"
            "  padding: 2px 7px;"
            "  font-weight: 700;"
            "  font-size: 10px;"
            "  letter-spacing: 0.5px;"
            "}"));
    } else {
        studioBadgeLabel_->setText(tr("STUDIO OFF"));
        studioBadgeLabel_->setStyleSheet(QStringLiteral(
            "QLabel {"
            "  background-color: #2c313c;"
            "  color: #8b95a5;"
            "  border: 1px solid #3f4654;"
            "  border-radius: 4px;"
            "  padding: 2px 7px;"
            "  font-weight: 700;"
            "  font-size: 10px;"
            "  letter-spacing: 0.5px;"
            "}"));
    }
}

void SwitcherDock::updateTransitionControls() {
    if (!controller_) {
        return;
    }
    const SwitcherConfig &cfg = controller_->config();

    {
        QSignalBlocker blocker(transitionCombo_);
        const QString desired = QString::fromStdString(cfg.transitionName);
        if (!desired.isEmpty()) {
            int idx = transitionCombo_->findText(desired);
            if (idx < 0) {
                transitionCombo_->addItem(desired);
                idx = transitionCombo_->count() - 1;
            }
            transitionCombo_->setCurrentIndex(idx);
        }
    }

    {
        QSignalBlocker blocker(durationSpin_);
        durationSpin_->setValue(std::clamp(cfg.transitionDurationMs,
                                           kMinTransitionDurationMs,
                                           kMaxTransitionDurationMs));
    }

    const bool hasCameras = !cfg.cameras.empty();
    cutButton_->setEnabled(hasCameras);
    autoButton_->setEnabled(hasCameras);
    tbarSlider_->setEnabled(hasCameras);
}

void SwitcherDock::updateTBarTooltip() {
    if (!tbarSlider_) {
        return;
    }
    const bool isLiveStudioTBar =
        controller_ &&
        controller_->mode() == SwitcherMode::Scene &&
        controller_->isStudioModeEnabled();

    if (isLiveStudioTBar) {
        tbarSlider_->setToolTip(
            tr("Manual T-Bar Fader (Live Studio Mode): drag end-to-end to blend "
               "Preview into Program in real time; direction flips after each transition"));
    } else {
        tbarSlider_->setToolTip(
            tr("Manual T-Bar Fader (End-Stop Trigger): drag to the opposite end to "
               "trigger AUTO transition (enable OBS Studio Mode in Scene Mode for live scrub)"));
    }
}

void SwitcherDock::snapTBarToRestingEnd() {
    if (!tbarSlider_) {
        return;
    }
    QSignalBlocker blocker(tbarSlider_);
    tbarSlider_->setValue(tbarInverted_ ? SwitcherController::kTBarMax : 0);
    if (tbarPercentLabel_) {
        tbarPercentLabel_->setText(QStringLiteral("0%"));
    }
}

void SwitcherDock::onTBarPressed() {
    tbarCompletedThisDrag_ = false;
}

void SwitcherDock::onTBarValueChanged(int value) {
    if (!controller_ || shuttingDown_) {
        return;
    }

    const int effectivePos =
        tbarInverted_ ? (SwitcherController::kTBarMax - value) : value;
    const int clampedPos = std::clamp(effectivePos, 0, SwitcherController::kTBarMax);
    const int pct = (clampedPos * 100) / SwitcherController::kTBarMax;

    if (tbarPercentLabel_) {
        tbarPercentLabel_->setText(QStringLiteral("%1%").arg(pct));
    }

    const bool isLiveStudioTBar =
        (controller_->mode() == SwitcherMode::Scene &&
         controller_->isStudioModeEnabled());

    if (isLiveStudioTBar) {
        if (tbarCompletedThisDrag_) {
            return;
        }
        controller_->setTBarPosition(clampedPos);
        if (clampedPos >= SwitcherController::kTBarMax) {
            tbarCompletedThisDrag_ = true;
            tbarInverted_ = !tbarInverted_;
            if (tbarPercentLabel_) {
                tbarPercentLabel_->setText(QStringLiteral("0%"));
            }
        }
    } else {
        if (!tbarCompletedThisDrag_ && clampedPos >= kTBarEndStopThreshold) {
            tbarCompletedThisDrag_ = true;
            tbarInverted_ = !tbarInverted_;
            snapTBarToRestingEnd();
            controller_->triggerTBarComplete();
        }
    }
}

void SwitcherDock::onTBarReleased() {
    if (!controller_ || shuttingDown_) {
        return;
    }

    const bool isLiveStudioTBar =
        (controller_->mode() == SwitcherMode::Scene &&
         controller_->isStudioModeEnabled());

    if (isLiveStudioTBar) {
        controller_->releaseTBar();
    }

    if (!tbarCompletedThisDrag_) {
        snapTBarToRestingEnd();
    } else {
        // Ensure resting end matches the newly inverted direction cleanly
        snapTBarToRestingEnd();
    }

    tbarCompletedThisDrag_ = false;
}

void SwitcherDock::clearMultiviewCards() {
    for (MultiviewCard &card : multiviewCards_) {
        if (card.preview) {
            card.preview->destroyDisplay();
            card.preview->clearSource();
        }
        if (card.frame) {
            multiviewGridLayout_->removeWidget(card.frame);
            card.frame->hide();
            card.frame->deleteLater();
        }
    }
    multiviewCards_.clear();
}

void SwitcherDock::rebuildMultiviewCards() {
    clearMultiviewCards();

    if (!controller_ || shuttingDown_) {
        return;
    }

    const auto &cameras = controller_->config().cameras;
    if (cameras.empty() || controller_->previewLayout() != PreviewLayout::Multiview) {
        return;
    }

    multiviewCards_.reserve(cameras.size());

    for (size_t i = 0; i < cameras.size(); ++i) {
        const int idx = static_cast<int>(i);
        const CameraSlot &slot = cameras[i];
        const QString displayLabel =
            !slot.label.empty()
                ? QString::fromStdString(slot.label)
                : tr("Cam %1").arg(idx + 1);

        auto *cardFrame = new QFrame(multiviewContainer_);
        auto *cardLayout = new QVBoxLayout(cardFrame);
        cardLayout->setContentsMargins(4, 4, 4, 4);
        cardLayout->setSpacing(4);

        auto *preview = new ObsPreviewWidget(cardFrame);
        preview->setToolTip(
            tr("%1 — Click: Queue in Preview | Double-click: Cut to Program")
                .arg(displayLabel));
        connect(preview, &ObsPreviewWidget::clicked, this, [this, idx]() {
            if (controller_) {
                controller_->selectPreview(idx);
            }
        });
        connect(preview, &ObsPreviewWidget::doubleClicked, this, [this, idx]() {
            if (controller_) {
                controller_->cutToProgram(idx);
            }
        });

        auto *footerRow = new QHBoxLayout();
        footerRow->setSpacing(6);

        auto *tallyBadge = new QLabel(QString::number(idx + 1), cardFrame);
        tallyBadge->setAlignment(Qt::AlignCenter);

        auto *nameLabel = new QLabel(displayLabel, cardFrame);
        nameLabel->setObjectName(QStringLiteral("MonitorTitle"));

        footerRow->addWidget(tallyBadge);
        footerRow->addWidget(nameLabel, 1);

        cardLayout->addWidget(preview, 1);
        cardLayout->addLayout(footerRow);

        MultiviewCard card;
        card.frame = cardFrame;
        card.preview = preview;
        card.tallyBadge = tallyBadge;
        card.nameLabel = nameLabel;
        multiviewCards_.push_back(card);
    }

    currentMultiviewColumns_ = computeMultiviewColumnCount(width() - 36);
    reflowMultiviewGrid(currentMultiviewColumns_);
}

void SwitcherDock::reflowMultiviewGrid(int columns) {
    const int cols = std::max(1, columns);
    for (const MultiviewCard &card : multiviewCards_) {
        if (card.frame) {
            multiviewGridLayout_->removeWidget(card.frame);
        }
    }
    for (size_t i = 0; i < multiviewCards_.size(); ++i) {
        if (multiviewCards_[i].frame) {
            const int row = static_cast<int>(i) / cols;
            const int col = static_cast<int>(i) % cols;
            multiviewGridLayout_->addWidget(multiviewCards_[i].frame, row, col);
        }
    }
}

void SwitcherDock::updatePreviewLayoutVisibility() {
    if (!controller_ || shuttingDown_) {
        previewHost_->setVisible(false);
        return;
    }

    const PreviewLayout layout = controller_->previewLayout();
    const bool hasCameras = !controller_->config().cameras.empty();

    if (layout == PreviewLayout::Off || !hasCameras) {
        previewHost_->setVisible(false);
        pvwPgmContainer_->setVisible(false);
        multiviewContainer_->setVisible(false);
        if (pvwPreviewWidget_) {
            pvwPreviewWidget_->destroyDisplay();
            pvwPreviewWidget_->clearSource();
        }
        if (pgmPreviewWidget_) {
            pgmPreviewWidget_->destroyDisplay();
            pgmPreviewWidget_->clearSource();
        }
        for (const MultiviewCard &card : multiviewCards_) {
            if (card.preview) {
                card.preview->destroyDisplay();
                card.preview->clearSource();
            }
        }
        return;
    }

    previewHost_->setVisible(true);

    if (layout == PreviewLayout::PvwPgm) {
        multiviewContainer_->setVisible(false);
        for (const MultiviewCard &card : multiviewCards_) {
            if (card.preview) {
                card.preview->destroyDisplay();
                card.preview->clearSource();
            }
        }
        pvwPgmContainer_->setVisible(true);
    } else if (layout == PreviewLayout::Multiview) {
        pvwPgmContainer_->setVisible(false);
        if (pvwPreviewWidget_) {
            pvwPreviewWidget_->destroyDisplay();
            pvwPreviewWidget_->clearSource();
        }
        if (pgmPreviewWidget_) {
            pgmPreviewWidget_->destroyDisplay();
            pgmPreviewWidget_->clearSource();
        }
        multiviewContainer_->setVisible(true);
    }
}

void SwitcherDock::updatePreviewSources() {
    if (!controller_ || shuttingDown_) {
        return;
    }

    const PreviewLayout layout = controller_->previewLayout();
    if (layout == PreviewLayout::Off) {
        return;
    }

    const auto &cameras = controller_->config().cameras;
    if (cameras.empty()) {
        return;
    }

    if (layout == PreviewLayout::PvwPgm) {
        if (pvwPreviewWidget_) {
            pvwPreviewWidget_->setSourceByName(controller_->previewSourceName());
        }
        if (pgmPreviewWidget_) {
            pgmPreviewWidget_->setSourceByName(controller_->programSourceName());
        }
    } else if (layout == PreviewLayout::Multiview) {
        for (size_t i = 0; i < multiviewCards_.size() && i < cameras.size(); ++i) {
            if (multiviewCards_[i].preview) {
                multiviewCards_[i].preview->setSourceByName(
                    controller_->cameraTargetName(static_cast<int>(i)));
            }
        }
    }
}

void SwitcherDock::rebuildCameraBuses() {
    auto clearButtons = [](QGridLayout *layout, std::vector<QPushButton *> &buttons) {
        for (QPushButton *btn : buttons) {
            layout->removeWidget(btn);
            btn->hide();
            btn->deleteLater();
        }
        buttons.clear();
    };

    clearButtons(pgmGridLayout_, pgmButtons_);
    clearButtons(pvwGridLayout_, pvwButtons_);

    if (!controller_) {
        emptyStateButton_->setVisible(true);
        pgmSection_->setVisible(false);
        pvwSection_->setVisible(false);
        return;
    }

    const auto &cameras = controller_->config().cameras;
    const bool isEmpty = cameras.empty();
    emptyStateButton_->setVisible(isEmpty);
    pgmSection_->setVisible(!isEmpty);
    pvwSection_->setVisible(!isEmpty);

    if (isEmpty) {
        return;
    }

    pgmButtons_.reserve(cameras.size());
    pvwButtons_.reserve(cameras.size());

    for (size_t i = 0; i < cameras.size(); ++i) {
        const int idx = static_cast<int>(i);
        const CameraSlot &slot = cameras[i];
        const QString displayLabel =
            !slot.label.empty()
                ? QString::fromStdString(slot.label)
                : tr("Cam %1").arg(idx + 1);
        const QString targetText = QString::fromStdString(slot.targetName);
        const QString shortcutPgm =
            (idx < 9) ? tr(" [Alt+%1]").arg(idx + 1) : QString();
        const QString shortcutPvw =
            (idx < 9) ? tr(" [%1]").arg(idx + 1) : QString();

        // PGM button
        auto *pgmBtn = new QPushButton(displayLabel, pgmGridContainer_);
        pgmBtn->setCursor(Qt::PointingHandCursor);
        pgmBtn->setMinimumHeight(40);
        pgmBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        pgmBtn->setToolTip(
            tr("CUT '%1' (%2) directly to Program%3")
                .arg(displayLabel,
                     targetText.isEmpty() ? tr("unassigned") : targetText,
                     shortcutPgm));
        connect(pgmBtn, &QPushButton::clicked, this, [this, idx]() {
            if (controller_) {
                controller_->cutToProgram(idx);
            }
        });
        pgmButtons_.push_back(pgmBtn);

        // PVW button
        auto *pvwBtn = new QPushButton(displayLabel, pvwGridContainer_);
        pvwBtn->setCursor(Qt::PointingHandCursor);
        pvwBtn->setMinimumHeight(40);
        pvwBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        pvwBtn->setToolTip(
            tr("Queue '%1' (%2) in Preview%3")
                .arg(displayLabel,
                     targetText.isEmpty() ? tr("unassigned") : targetText,
                     shortcutPvw));
        connect(pvwBtn, &QPushButton::clicked, this, [this, idx]() {
            if (controller_) {
                controller_->selectPreview(idx);
            }
        });
        pvwButtons_.push_back(pvwBtn);
    }

    currentColumns_ = computeColumnCount(width() - 36);
    reflowBusGrids(currentColumns_);
}

void SwitcherDock::rebuildDskButtons() {
    for (QPushButton *btn : dskButtons_) {
        dskGridLayout_->removeWidget(btn);
        btn->hide();
        btn->deleteLater();
    }
    dskButtons_.clear();

    if (!controller_) {
        dskEmptyLabel_->setVisible(true);
        dskGridContainer_->setVisible(false);
        dskClearAllButton_->setEnabled(false);
        return;
    }

    const auto &overlays = controller_->config().overlays;
    const bool isEmpty = overlays.empty();
    dskEmptyLabel_->setVisible(isEmpty);
    dskGridContainer_->setVisible(!isEmpty);
    dskClearAllButton_->setEnabled(!isEmpty);

    if (isEmpty) {
        return;
    }

    dskButtons_.reserve(overlays.size());
    for (size_t i = 0; i < overlays.size(); ++i) {
        const int idx = static_cast<int>(i);
        const OverlaySlot &slot = overlays[i];
        const QString displayLabel =
            !slot.label.empty()
                ? QString::fromStdString(slot.label)
                : tr("DSK %1").arg(idx + 1);
        const QString sourceText = QString::fromStdString(slot.sourceName);
        const QString sceneText =
            slot.sceneName.empty()
                ? tr("Active / Target Scene")
                : QString::fromStdString(slot.sceneName);

        auto *dskBtn = new QPushButton(displayLabel, dskGridContainer_);
        dskBtn->setCheckable(true);
        dskBtn->setCursor(Qt::PointingHandCursor);
        dskBtn->setMinimumHeight(34);
        dskBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        dskBtn->setToolTip(
            tr("Toggle overlay '%1' (Source: %2 in %3)")
                .arg(displayLabel,
                     sourceText.isEmpty() ? tr("unassigned") : sourceText,
                     sceneText));
        connect(dskBtn, &QPushButton::clicked, this, [this, idx]() {
            if (controller_) {
                controller_->toggleOverlay(idx);
            }
        });
        dskButtons_.push_back(dskBtn);
    }

    currentColumns_ = computeColumnCount(width() - 36);
    reflowDskGrid(currentColumns_);
}

void SwitcherDock::rebuildTitleBarButtons() {
    for (QPushButton *btn : titleBarButtons_) {
        titleBarGridLayout_->removeWidget(btn);
        btn->hide();
        btn->deleteLater();
    }
    titleBarButtons_.clear();

    if (!controller_) {
        titleBarEmptyLabel_->setVisible(true);
        titleBarGridContainer_->setVisible(false);
        return;
    }

    const auto &titleBars = controller_->config().titleBars;
    const bool isEmpty = titleBars.empty();
    titleBarEmptyLabel_->setVisible(isEmpty);
    titleBarGridContainer_->setVisible(!isEmpty);

    if (isEmpty) {
        return;
    }

    auto positionText = [this](TitleBarPosition pos) -> QString {
        switch (pos) {
        case TitleBarPosition::Fullscreen:
            return tr("Fullscreen");
        case TitleBarPosition::TopBar:
            return tr("Top Bar");
        case TitleBarPosition::LowerThird:
        default:
            return tr("Lower Third");
        }
    };

    titleBarButtons_.reserve(titleBars.size());
    for (size_t i = 0; i < titleBars.size(); ++i) {
        const int idx = static_cast<int>(i);
        const TitleBarSlot &slot = titleBars[i];
        const QString displayLabel =
            !slot.label.empty()
                ? QString::fromStdString(slot.label)
                : tr("VDO %1").arg(idx + 1);
        const QFileInfo fi(QString::fromStdString(slot.videoPath));
        const QString fileName = fi.fileName().isEmpty() ? tr("no file") : fi.fileName();
        const QString playbackMode = slot.loop ? tr("Loop") : tr("Play Once (Auto-Hide)");

        QString tip = tr("%1\nFile: %2\nPosition: %3 | Mode: %4")
                          .arg(displayLabel,
                               fileName,
                               positionText(slot.position),
                               playbackMode);
        if (!slot.titleText.empty()) {
            tip += tr("\nTitle: %1").arg(QString::fromStdString(slot.titleText));
        }

        auto *tbBtn = new QPushButton(displayLabel, titleBarGridContainer_);
        tbBtn->setCheckable(true);
        tbBtn->setCursor(Qt::PointingHandCursor);
        tbBtn->setMinimumHeight(34);
        tbBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        tbBtn->setToolTip(tip);
        connect(tbBtn, &QPushButton::clicked, this, [this, idx]() {
            if (controller_) {
                controller_->triggerTitleBar(idx);
            }
        });
        titleBarButtons_.push_back(tbBtn);
    }

    currentColumns_ = computeColumnCount(width() - 36);
    reflowTitleBarGrid(currentColumns_);
}

void SwitcherDock::reflowBusGrids(int columns) {
    const int cols = std::max(1, columns);

    auto reflow = [cols](QGridLayout *layout, const std::vector<QPushButton *> &buttons) {
        for (QPushButton *btn : buttons) {
            layout->removeWidget(btn);
        }
        for (size_t i = 0; i < buttons.size(); ++i) {
            const int row = static_cast<int>(i) / cols;
            const int col = static_cast<int>(i) % cols;
            layout->addWidget(buttons[i], row, col);
        }
    };

    reflow(pgmGridLayout_, pgmButtons_);
    reflow(pvwGridLayout_, pvwButtons_);
}

void SwitcherDock::reflowDskGrid(int columns) {
    const int cols = std::max(1, columns);
    for (QPushButton *btn : dskButtons_) {
        dskGridLayout_->removeWidget(btn);
    }
    for (size_t i = 0; i < dskButtons_.size(); ++i) {
        const int row = static_cast<int>(i) / cols;
        const int col = static_cast<int>(i) % cols;
        dskGridLayout_->addWidget(dskButtons_[i], row, col);
    }
}

void SwitcherDock::reflowTitleBarGrid(int columns) {
    const int cols = std::max(1, columns);
    for (QPushButton *btn : titleBarButtons_) {
        titleBarGridLayout_->removeWidget(btn);
    }
    for (size_t i = 0; i < titleBarButtons_.size(); ++i) {
        const int row = static_cast<int>(i) / cols;
        const int col = static_cast<int>(i) % cols;
        titleBarGridLayout_->addWidget(titleBarButtons_[i], row, col);
    }
}

QString SwitcherDock::buildCameraButtonStyle(const CameraSlot &slot,
                                             bool isProgramActive,
                                             bool isPreviewActive) const {
    if (isProgramActive) {
        return QStringLiteral(
            "QPushButton {"
            "  background-color: #d32f2f;"
            "  color: #ffffff;"
            "  border: 2px solid #ff6659;"
            "  border-radius: 5px;"
            "  padding: 6px 8px;"
            "  font-weight: 800;"
            "  font-size: 12px;"
            "}"
            "QPushButton:hover {"
            "  background-color: #e53935;"
            "}");
    }

    if (isPreviewActive) {
        return QStringLiteral(
            "QPushButton {"
            "  background-color: #2e7d32;"
            "  color: #ffffff;"
            "  border: 2px solid #66bb6a;"
            "  border-radius: 5px;"
            "  padding: 6px 8px;"
            "  font-weight: 800;"
            "  font-size: 12px;"
            "}"
            "QPushButton:hover {"
            "  background-color: #388e3c;"
            "}");
    }

    const QColor accent(QString::fromStdString(slot.accentColor));
    const QString accentRule =
        accent.isValid()
            ? QStringLiteral("border-top: 3px solid %1;")
                  .arg(accent.name(QColor::HexRgb))
            : QString();

    return QStringLiteral(
        "QPushButton {"
        "  background-color: #2a2e37;"
        "  color: #dce1ea;"
        "  border: 1px solid #3e4553;"
        "  %1"
        "  border-radius: 5px;"
        "  padding: 6px 8px;"
        "  font-weight: 600;"
        "  font-size: 12px;"
        "}"
        "QPushButton:hover {"
        "  background-color: #353b47;"
        "  border-color: #5b657a;"
        "  %1"
        "}"
        "QPushButton:pressed {"
        "  background-color: #20242c;"
        "}")
        .arg(accentRule);
}

QString SwitcherDock::buildDskButtonStyle(const OverlaySlot &slot,
                                          bool isActive) const {
    const QColor accent(QString::fromStdString(slot.accentColor));
    if (isActive) {
        const QString borderCol =
            accent.isValid() ? accent.name(QColor::HexRgb) : QStringLiteral("#fbbf24");
        return QStringLiteral(
            "QPushButton {"
            "  background-color: #d97706;"
            "  color: #ffffff;"
            "  border: 2px solid %1;"
            "  border-radius: 5px;"
            "  padding: 5px 8px;"
            "  font-weight: 800;"
            "  font-size: 11px;"
            "}"
            "QPushButton:hover {"
            "  background-color: #f59e0b;"
            "}")
            .arg(borderCol);
    }

    const QString accentRule =
        accent.isValid()
            ? QStringLiteral("border-top: 3px solid %1;")
                  .arg(accent.name(QColor::HexRgb))
            : QString();

    return QStringLiteral(
        "QPushButton {"
        "  background-color: #282c35;"
        "  color: #cbd2de;"
        "  border: 1px solid #3c4351;"
        "  %1"
        "  border-radius: 5px;"
        "  padding: 5px 8px;"
        "  font-weight: 600;"
        "  font-size: 11px;"
        "}"
        "QPushButton:hover {"
        "  background-color: #343a46;"
        "  border-color: #5a6478;"
        "  %1"
        "}")
        .arg(accentRule);
}

QString SwitcherDock::buildTitleBarButtonStyle(const TitleBarSlot &slot,
                                               bool isPlaying) const {
    const QColor accent(QString::fromStdString(slot.accentColor));
    if (isPlaying) {
        const QString borderCol =
            accent.isValid() ? accent.name(QColor::HexRgb) : QStringLiteral("#22d3ee");
        return QStringLiteral(
            "QPushButton {"
            "  background-color: #0891b2;"
            "  color: #ffffff;"
            "  border: 2px solid %1;"
            "  border-radius: 5px;"
            "  padding: 5px 8px;"
            "  font-weight: 800;"
            "  font-size: 11px;"
            "}"
            "QPushButton:hover {"
            "  background-color: #06b6d4;"
            "}")
            .arg(borderCol);
    }

    const QString accentRule =
        accent.isValid()
            ? QStringLiteral("border-top: 3px solid %1;")
                  .arg(accent.name(QColor::HexRgb))
            : QString();

    return QStringLiteral(
        "QPushButton {"
        "  background-color: #282c35;"
        "  color: #cbd2de;"
        "  border: 1px solid #3c4351;"
        "  %1"
        "  border-radius: 5px;"
        "  padding: 5px 8px;"
        "  font-weight: 600;"
        "  font-size: 11px;"
        "}"
        "QPushButton:hover {"
        "  background-color: #343a46;"
        "  border-color: #5a6478;"
        "  %1"
        "}")
        .arg(accentRule);
}

void SwitcherDock::updateTitleBarHighlights() {
    if (!controller_) {
        return;
    }

    const auto &titleBars = controller_->config().titleBars;
    const int activeIdx = controller_->state().activeTitleBarIndex;
    const bool anyPlaying = (activeIdx >= 0 && activeIdx < static_cast<int>(titleBars.size()));

    for (size_t i = 0; i < titleBars.size() && i < titleBarButtons_.size(); ++i) {
        const bool isPlaying = (static_cast<int>(i) == activeIdx);
        const QString baseLabel =
            !titleBars[i].label.empty()
                ? QString::fromStdString(titleBars[i].label)
                : tr("VDO %1").arg(static_cast<int>(i) + 1);

        QSignalBlocker blocker(titleBarButtons_[i]);
        titleBarButtons_[i]->setChecked(isPlaying);
        titleBarButtons_[i]->setText(
            isPlaying ? (baseLabel + QStringLiteral("  PLAYING")) : baseLabel);
        titleBarButtons_[i]->setStyleSheet(
            buildTitleBarButtonStyle(titleBars[i], isPlaying));
    }

    if (titleBarStopButton_) {
        titleBarStopButton_->setEnabled(anyPlaying);
        if (anyPlaying) {
            titleBarStopButton_->setStyleSheet(QStringLiteral(
                "QPushButton {"
                "  background-color: #b91c1c;"
                "  color: #ffffff;"
                "  border: 1px solid #ef4444;"
                "  border-radius: 4px;"
                "  padding: 3px 9px;"
                "  font-weight: 700;"
                "  font-size: 11px;"
                "}"
                "QPushButton:hover {"
                "  background-color: #dc2626;"
                "}"));
        } else {
            titleBarStopButton_->setStyleSheet(QString());
        }
    }
}

void SwitcherDock::onQuickAddTitleBar() {
    if (!controller_) {
        return;
    }
    const QString path = QFileDialog::getOpenFileName(
        this,
        tr("Select Title Bar Video"),
        QString(),
        tr("Video Files (*.mp4 *.webm *.mov *.mkv *.avi *.gif);;All Files (*)"));
    if (path.isEmpty()) {
        return;
    }

    const QFileInfo fi(path);
    TitleBarSlot slot;
    slot.id = "tb_" +
              QUuid::createUuid().toString(QUuid::WithoutBraces).left(8).toStdString();
    slot.label = fi.completeBaseName().isEmpty()
                     ? "Title Bar"
                     : fi.completeBaseName().toStdString();
    slot.videoPath = path.toStdString();
    slot.position = TitleBarPosition::LowerThird;
    slot.loop = false;

    controller_->quickAddTitleBar(slot);
}

void SwitcherDock::updateDskHighlights() {
    if (!controller_) {
        return;
    }

    const auto &overlays = controller_->config().overlays;
    const auto &activeStates = controller_->state().overlayActive;

    for (size_t i = 0; i < overlays.size() && i < dskButtons_.size(); ++i) {
        const bool isActive = (i < activeStates.size()) ? activeStates[i] : false;
        const QString baseLabel =
            !overlays[i].label.empty()
                ? QString::fromStdString(overlays[i].label)
                : tr("DSK %1").arg(static_cast<int>(i) + 1);

        QSignalBlocker blocker(dskButtons_[i]);
        dskButtons_[i]->setChecked(isActive);
        dskButtons_[i]->setText(
            isActive ? (baseLabel + QStringLiteral("  ON")) : baseLabel);
        dskButtons_[i]->setStyleSheet(buildDskButtonStyle(overlays[i], isActive));
    }
}

void SwitcherDock::updateTallyHighlights() {
    if (!controller_) {
        return;
    }

    const auto &cameras = controller_->config().cameras;
    const SwitcherState &st = controller_->state();

    for (size_t i = 0; i < cameras.size(); ++i) {
        const int idx = static_cast<int>(i);
        const bool isPgm = (idx == st.programIndex);
        const bool isPvw = (idx == st.previewIndex);

        if (i < pgmButtons_.size()) {
            pgmButtons_[i]->setStyleSheet(
                buildCameraButtonStyle(cameras[i], isPgm, false));
        }
        if (i < pvwButtons_.size()) {
            pvwButtons_[i]->setStyleSheet(
                buildCameraButtonStyle(cameras[i], false, isPvw));
        }

        if (i < multiviewCards_.size()) {
            const MultiviewCard &card = multiviewCards_[i];
            if (isPgm) {
                card.frame->setStyleSheet(QStringLiteral(
                    "QFrame { background-color: #14161a; border: 2px solid #ef4444; "
                    "border-radius: 6px; }"));
                card.tallyBadge->setText(isPvw ? tr("PGM/PVW") : tr("PGM"));
                card.tallyBadge->setStyleSheet(QStringLiteral(
                    "QLabel { background-color: #c62828; color: #ffffff; "
                    "border-radius: 3px; padding: 1px 6px; font-weight: 800; "
                    "font-size: 10px; }"));
            } else if (isPvw) {
                card.frame->setStyleSheet(QStringLiteral(
                    "QFrame { background-color: #14161a; border: 2px solid #43a047; "
                    "border-radius: 6px; }"));
                card.tallyBadge->setText(tr("PVW"));
                card.tallyBadge->setStyleSheet(QStringLiteral(
                    "QLabel { background-color: #2e7d32; color: #ffffff; "
                    "border-radius: 3px; padding: 1px 6px; font-weight: 800; "
                    "font-size: 10px; }"));
            } else {
                const QColor accent(QString::fromStdString(cameras[i].accentColor));
                const QString topBorder =
                    accent.isValid()
                        ? QStringLiteral("border-top: 3px solid %1;")
                              .arg(accent.name(QColor::HexRgb))
                        : QString();
                card.frame->setStyleSheet(QStringLiteral(
                    "QFrame { background-color: #14161a; border: 1px solid #343942; "
                    "%1 border-radius: 6px; }")
                                              .arg(topBorder));
                card.tallyBadge->setText(QString::number(idx + 1));
                card.tallyBadge->setStyleSheet(QStringLiteral(
                    "QLabel { background-color: #2c313c; color: #9aa3b2; "
                    "border-radius: 3px; padding: 1px 6px; font-weight: 700; "
                    "font-size: 10px; }"));
            }
        }
    }

    if (st.programIndex >= 0 &&
        st.programIndex < static_cast<int>(cameras.size())) {
        const auto &cam = cameras[static_cast<size_t>(st.programIndex)];
        const QString name = QString::fromStdString(cam.label);
        pgmActiveLabel_->setText(tr("ON AIR: %1").arg(name));
        pgmActiveLabel_->setStyleSheet(
            QStringLiteral("color: #ff8a80; font-size: 11px; font-weight: 700;"));
        if (pgmMonitorLabel_) {
            pgmMonitorLabel_->setText(name);
        }
    } else {
        pgmActiveLabel_->setText(tr("ON AIR: ") + QString::fromUtf8("\xE2\x80\x94"));
        pgmActiveLabel_->setStyleSheet(QString());
        if (pgmMonitorLabel_) {
            pgmMonitorLabel_->setText(QString::fromUtf8("\xE2\x80\x94"));
        }
    }

    if (st.previewIndex >= 0 &&
        st.previewIndex < static_cast<int>(cameras.size())) {
        const auto &cam = cameras[static_cast<size_t>(st.previewIndex)];
        const QString name = QString::fromStdString(cam.label);
        pvwActiveLabel_->setText(tr("NEXT: %1").arg(name));
        pvwActiveLabel_->setStyleSheet(
            QStringLiteral("color: #81c784; font-size: 11px; font-weight: 700;"));
        if (pvwMonitorLabel_) {
            pvwMonitorLabel_->setText(name);
        }
    } else {
        pvwActiveLabel_->setText(tr("NEXT: ") + QString::fromUtf8("\xE2\x80\x94"));
        pvwActiveLabel_->setStyleSheet(QString());
        if (pvwMonitorLabel_) {
            pvwMonitorLabel_->setText(QString::fromUtf8("\xE2\x80\x94"));
        }
    }
}

void SwitcherDock::onModeComboChanged(int index) {
    if (!controller_ || index < 0) {
        return;
    }
    const auto mode = static_cast<SwitcherMode>(modeCombo_->itemData(index).toInt());
    controller_->setMode(mode);
}

void SwitcherDock::onPreviewLayoutComboChanged(int index) {
    if (!controller_ || index < 0) {
        return;
    }
    const auto layout =
        static_cast<PreviewLayout>(previewLayoutCombo_->itemData(index).toInt());
    controller_->setPreviewLayout(layout);
}

void SwitcherDock::onTargetSceneComboChanged(int index) {
    if (!controller_ || index < 0) {
        return;
    }
    controller_->setTargetScene(targetSceneCombo_->itemText(index));
}

void SwitcherDock::onTransitionComboChanged(int index) {
    if (!controller_ || index < 0) {
        return;
    }
    controller_->setTransitionName(transitionCombo_->itemText(index));
}

void SwitcherDock::onDurationChanged(int value) {
    if (!controller_) {
        return;
    }
    controller_->setTransitionDurationMs(value);
}

void SwitcherDock::onOpenSettings() {
    SettingsDialog dialog(controller_, this);
    dialog.exec();
}

} // namespace obs_switcher
