#include "switcher-state-machine.hpp"
#include "switcher-types.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

using namespace obs_switcher;

namespace {

int g_testsRun = 0;
int g_testsFailed = 0;

void reportFailure(const char *expr, const char *file, int line, const std::string &detail = {})
{
    std::cerr << "[FAIL] " << file << ":" << line << " — " << expr;
    if (!detail.empty()) {
        std::cerr << " (" << detail << ")";
    }
    std::cerr << "\n";
    ++g_testsFailed;
}

#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            reportFailure(#cond, __FILE__, __LINE__);                   \
            return;                                                     \
        }                                                               \
    } while (0)

#define CHECK_EQ(actual, expected)                                      \
    do {                                                                \
        const auto &_a = (actual);                                      \
        const auto &_e = (expected);                                    \
        if (!(_a == _e)) {                                              \
            reportFailure(#actual " == " #expected, __FILE__, __LINE__); \
            return;                                                     \
        }                                                               \
    } while (0)

#define RUN_TEST(fn)                                                    \
    do {                                                                \
        ++g_testsRun;                                                   \
        const int before = g_testsFailed;                               \
        fn();                                                           \
        if (g_testsFailed == before) {                                  \
            std::cout << "[PASS] " << #fn << "\n";                      \
        }                                                               \
    } while (0)

SwitcherConfig makeSceneConfig()
{
    SwitcherConfig cfg;
    cfg.mode = SwitcherMode::Scene;
    cfg.transitionName = "Fade";
    cfg.transitionDurationMs = 450;
    cfg.autoSwapPreviewOnCut = true;
    cfg.cameras = {
        {"cam-1", "Cam 1 - Wide", "Scene Cam 1", "#E53935"},
        {"cam-2", "Cam 2 - Close", "Scene Cam 2", "#43A047"},
        {"cam-3", "Cam 3 - Side", "Scene Cam 3", "#1E88E5"},
    };
    return cfg;
}

SwitcherConfig makeSourceConfig()
{
    SwitcherConfig cfg;
    cfg.mode = SwitcherMode::Source;
    cfg.targetSceneName = "MultiCam Studio";
    cfg.transitionName = "Fade";
    cfg.transitionDurationMs = 350;
    cfg.autoSwapPreviewOnCut = true;
    cfg.cameras = {
        {"src-1", "Cam A", "Capture Card A", ""},
        {"src-2", "Cam B", "Capture Card B", ""},
        {"src-3", "Cam C", "Capture Card C", ""},
    };
    return cfg;
}

// ============================================================================
// Scene Mode Tests
// ============================================================================

void testSceneModePreviewSelectionStudioOffAndOn()
{
    SwitcherStateMachine sm(makeSceneConfig());
    CHECK_EQ(sm.state().programIndex, -1);
    CHECK_EQ(sm.state().previewIndex, -1);
    CHECK(!sm.state().studioModeEnabled);

    // Studio Mode OFF: preview tracked in software only (no-op OBS action)
    SwitchAction a1 = sm.selectPreview(1);
    CHECK(a1.isNoOp());
    CHECK_EQ(sm.state().previewIndex, 1);

    // Invalid preview index does not mutate previewIndex
    SwitchAction aInvalid = sm.selectPreview(99);
    CHECK(aInvalid.isNoOp());
    CHECK_EQ(sm.state().previewIndex, 1);

    SwitchAction aNeg = sm.selectPreview(-1);
    CHECK(aNeg.isNoOp());
    CHECK_EQ(sm.state().previewIndex, 1);

    // Enable Studio Mode
    CHECK(sm.setStudioMode(true));
    CHECK(!sm.setStudioMode(true)); // idempotent
    CHECK(sm.state().studioModeEnabled);

    // Studio Mode ON: emits SetScenePreview
    SwitchAction a2 = sm.selectPreview(2);
    CHECK(!a2.isNoOp());
    CHECK_EQ(a2.kind, SwitchAction::Kind::SetScenePreview);
    CHECK_EQ(a2.transitionKind, TransitionKind::Cut);
    CHECK_EQ(a2.sceneName, std::string("Scene Cam 3"));
    CHECK(a2.requiresStudioMode);
    CHECK_EQ(sm.state().previewIndex, 2);

    // Slot with empty targetName updates software previewIndex but returns no-op
    sm.addCamera({"cam-empty", "Unmapped", "", ""});
    SwitchAction aEmpty = sm.selectPreview(3);
    CHECK(aEmpty.isNoOp());
    CHECK_EQ(sm.state().previewIndex, 3);
}

void testSceneModeProgramDirectCutAndAutoSwap()
{
    SwitcherStateMachine sm(makeSceneConfig());

    // Direct cut to Cam 1 (index 0)
    SwitchAction a1 = sm.cutToProgram(0);
    CHECK_EQ(a1.kind, SwitchAction::Kind::SetSceneProgram);
    CHECK_EQ(a1.transitionKind, TransitionKind::Cut);
    CHECK_EQ(a1.sceneName, std::string("Scene Cam 1"));
    CHECK_EQ(a1.transitionName, std::string("Cut"));
    CHECK_EQ(a1.transitionDurationMs, 0);
    CHECK(!a1.requiresStudioMode);
    CHECK_EQ(sm.state().programIndex, 0);
    CHECK_EQ(sm.state().previewIndex, -1);

    // Queue Cam 2 in preview, then direct cut to Cam 2 -> autoSwap moves old PGM (0) to PVW
    sm.selectPreview(1);
    CHECK_EQ(sm.state().previewIndex, 1);

    sm.setStudioMode(true);
    SwitchAction a2 = sm.cutToProgram(1);
    CHECK_EQ(a2.kind, SwitchAction::Kind::SetSceneProgram);
    CHECK_EQ(a2.sceneName, std::string("Scene Cam 2"));
    CHECK(a2.requiresStudioMode);
    CHECK_EQ(sm.state().programIndex, 1);
    CHECK_EQ(sm.state().previewIndex, 0);

    // Direct cut to Cam 3 while PVW is Cam 1 (0 != 2) -> PVW stays 0
    SwitchAction a3 = sm.cutToProgram(2);
    CHECK_EQ(a3.kind, SwitchAction::Kind::SetSceneProgram);
    CHECK_EQ(sm.state().programIndex, 2);
    CHECK_EQ(sm.state().previewIndex, 0);

    // With autoSwapPreviewOnCut = false, direct cut to previewed Cam 1 keeps PVW at 0
    sm.setAutoSwapPreviewOnCut(false);
    SwitchAction a4 = sm.cutToProgram(0);
    CHECK_EQ(a4.kind, SwitchAction::Kind::SetSceneProgram);
    CHECK_EQ(sm.state().programIndex, 0);
    CHECK_EQ(sm.state().previewIndex, 0);

    // Invalid index or empty targetName returns no-op without changing programIndex
    CHECK(sm.cutToProgram(-1).isNoOp());
    CHECK(sm.cutToProgram(10).isNoOp());
    CHECK_EQ(sm.state().programIndex, 0);

    sm.addCamera({"cam-empty", "Empty", "", ""});
    CHECK(sm.cutToProgram(3).isNoOp());
    CHECK_EQ(sm.state().programIndex, 0);
}

void testSceneModeExecuteCutSwapsPvwToPgm()
{
    SwitcherStateMachine sm(makeSceneConfig());

    // No preview selected -> no-op
    CHECK(sm.executeCut().isNoOp());

    // Select preview 0 with no prior program -> cuts to 0, preview remains 0 (oldProgram == -1)
    sm.selectPreview(0);
    SwitchAction a1 = sm.executeCut();
    CHECK_EQ(a1.kind, SwitchAction::Kind::SetSceneProgram);
    CHECK_EQ(a1.transitionKind, TransitionKind::Cut);
    CHECK_EQ(a1.sceneName, std::string("Scene Cam 1"));
    CHECK_EQ(a1.transitionName, std::string("Cut"));
    CHECK_EQ(a1.transitionDurationMs, 0);
    CHECK_EQ(sm.state().programIndex, 0);
    CHECK_EQ(sm.state().previewIndex, 0);

    // Execute CUT when preview == program -> no-op
    CHECK(sm.executeCut().isNoOp());

    // Select preview 2, execute CUT -> PGM=2, PVW swaps to 0
    sm.selectPreview(2);
    SwitchAction a2 = sm.executeCut();
    CHECK_EQ(a2.kind, SwitchAction::Kind::SetSceneProgram);
    CHECK_EQ(a2.sceneName, std::string("Scene Cam 3"));
    CHECK_EQ(sm.state().programIndex, 2);
    CHECK_EQ(sm.state().previewIndex, 0);

    // Execute CUT again immediately -> swaps back PGM=0, PVW=2
    SwitchAction a3 = sm.executeCut();
    CHECK_EQ(a3.kind, SwitchAction::Kind::SetSceneProgram);
    CHECK_EQ(a3.sceneName, std::string("Scene Cam 1"));
    CHECK_EQ(sm.state().programIndex, 0);
    CHECK_EQ(sm.state().previewIndex, 2);

    // Disable autoSwapPreviewOnCut -> PVW stays on targetIndex
    sm.setAutoSwapPreviewOnCut(false);
    SwitchAction a4 = sm.executeCut();
    CHECK_EQ(a4.kind, SwitchAction::Kind::SetSceneProgram);
    CHECK_EQ(sm.state().programIndex, 2);
    CHECK_EQ(sm.state().previewIndex, 2);
}

void testSceneModeExecuteAutoTransitionsPvwToPgm()
{
    SwitcherStateMachine sm(makeSceneConfig());
    sm.setTransitionName("Stinger");
    sm.setTransitionDurationMs(750);
    sm.setStudioMode(true);

    // No preview -> no-op
    CHECK(sm.executeAuto().isNoOp());

    sm.cutToProgram(0);
    sm.selectPreview(1);

    SwitchAction a1 = sm.executeAuto();
    CHECK_EQ(a1.kind, SwitchAction::Kind::TriggerSceneTransition);
    CHECK_EQ(a1.transitionKind, TransitionKind::Auto);
    CHECK_EQ(a1.sceneName, std::string("Scene Cam 2"));
    CHECK_EQ(a1.transitionName, std::string("Stinger"));
    CHECK_EQ(a1.transitionDurationMs, 750);
    CHECK(a1.requiresStudioMode);
    CHECK_EQ(sm.state().programIndex, 1);
    CHECK_EQ(sm.state().previewIndex, 0);

    // Studio Mode OFF: still triggers scene transition, requiresStudioMode == false
    sm.setStudioMode(false);
    SwitchAction a2 = sm.executeAuto();
    CHECK_EQ(a2.kind, SwitchAction::Kind::TriggerSceneTransition);
    CHECK_EQ(a2.sceneName, std::string("Scene Cam 1"));
    CHECK(!a2.requiresStudioMode);
    CHECK_EQ(sm.state().programIndex, 0);
    CHECK_EQ(sm.state().previewIndex, 1);

    // Preview == Program -> no-op
    sm.selectPreview(0);
    CHECK(sm.executeAuto().isNoOp());
}

void testSceneModeExternalSync()
{
    SwitcherStateMachine sm(makeSceneConfig());

    // Sync known program scene
    CHECK(sm.syncExternalProgramScene("Scene Cam 2"));
    CHECK_EQ(sm.state().programIndex, 1);
    CHECK(!sm.syncExternalProgramScene("Scene Cam 2")); // unchanged

    // Sync known preview scene
    CHECK(sm.syncExternalPreviewScene("Scene Cam 3"));
    CHECK_EQ(sm.state().previewIndex, 2);
    CHECK(!sm.syncExternalPreviewScene("Scene Cam 3")); // unchanged

    // Sync unknown / unmapped scene -> index becomes -1
    CHECK(sm.syncExternalProgramScene("Some Other Scene"));
    CHECK_EQ(sm.state().programIndex, -1);
    CHECK(!sm.syncExternalProgramScene("")); // already -1

    CHECK(sm.syncExternalPreviewScene("Unknown"));
    CHECK_EQ(sm.state().previewIndex, -1);

    // Source visibility sync is ignored in Scene Mode
    CHECK(!sm.syncExternalSourceVisibility("Scene Cam 1"));
    CHECK_EQ(sm.state().programIndex, -1);
}

// ============================================================================
// Source Mode Tests
// ============================================================================

void testSourceModeAtomicVisibilityCutAndAuto()
{
    SwitcherStateMachine sm(makeSourceConfig());

    // Preview queuing in Source Mode is software-only even when Studio Mode is ON
    sm.setStudioMode(true);
    SwitchAction pvw = sm.selectPreview(1);
    CHECK(pvw.isNoOp());
    CHECK_EQ(sm.state().previewIndex, 1);

    // Direct cut to Cam A (index 0)
    SwitchAction cut0 = sm.cutToProgram(0);
    CHECK_EQ(cut0.kind, SwitchAction::Kind::ApplySourceVisibility);
    CHECK_EQ(cut0.transitionKind, TransitionKind::Cut);
    CHECK_EQ(cut0.sceneName, std::string("MultiCam Studio"));
    CHECK_EQ(cut0.transitionName, std::string(""));
    CHECK_EQ(cut0.transitionDurationMs, 0);
    CHECK_EQ(cut0.sourceOps.size(), static_cast<size_t>(3));

    // First op MUST enable target source (atomic no-black-frame ordering)
    CHECK_EQ(cut0.sourceOps[0].sourceName, std::string("Capture Card A"));
    CHECK(cut0.sourceOps[0].visible);
    CHECK(!cut0.sourceOps[0].useTransition);
    CHECK_EQ(cut0.sourceOps[0].transitionName, std::string(""));
    CHECK_EQ(cut0.sourceOps[0].transitionDurationMs, 0);

    // Remaining ops hide all other cameras
    CHECK_EQ(cut0.sourceOps[1].sourceName, std::string("Capture Card B"));
    CHECK(!cut0.sourceOps[1].visible);
    CHECK(!cut0.sourceOps[1].useTransition);

    CHECK_EQ(cut0.sourceOps[2].sourceName, std::string("Capture Card C"));
    CHECK(!cut0.sourceOps[2].visible);
    CHECK(!cut0.sourceOps[2].useTransition);

    CHECK_EQ(sm.state().programIndex, 0);
    CHECK_EQ(sm.state().previewIndex, 1);

    // Execute AUTO from preview (index 1 -> Capture Card B)
    SwitchAction auto1 = sm.executeAuto();
    CHECK_EQ(auto1.kind, SwitchAction::Kind::ApplySourceVisibility);
    CHECK_EQ(auto1.transitionKind, TransitionKind::Auto);
    CHECK_EQ(auto1.sceneName, std::string("MultiCam Studio"));
    CHECK_EQ(auto1.transitionName, std::string("Fade"));
    CHECK_EQ(auto1.transitionDurationMs, 350);
    CHECK_EQ(auto1.sourceOps.size(), static_cast<size_t>(3));

    CHECK_EQ(auto1.sourceOps[0].sourceName, std::string("Capture Card B"));
    CHECK(auto1.sourceOps[0].visible);
    CHECK(auto1.sourceOps[0].useTransition);
    CHECK_EQ(auto1.sourceOps[0].transitionName, std::string("Fade"));
    CHECK_EQ(auto1.sourceOps[0].transitionDurationMs, 350);

    CHECK_EQ(auto1.sourceOps[1].sourceName, std::string("Capture Card A"));
    CHECK(!auto1.sourceOps[1].visible);
    CHECK(auto1.sourceOps[1].useTransition);
    CHECK_EQ(auto1.sourceOps[1].transitionName, std::string("Fade"));
    CHECK_EQ(auto1.sourceOps[1].transitionDurationMs, 350);

    CHECK_EQ(auto1.sourceOps[2].sourceName, std::string("Capture Card C"));
    CHECK(!auto1.sourceOps[2].visible);
    CHECK(auto1.sourceOps[2].useTransition);

    // Auto-swap occurred: PGM=1, PVW=0
    CHECK_EQ(sm.state().programIndex, 1);
    CHECK_EQ(sm.state().previewIndex, 0);

    // Execute CUT back to PVW (index 0)
    SwitchAction cutBack = sm.executeCut();
    CHECK_EQ(cutBack.kind, SwitchAction::Kind::ApplySourceVisibility);
    CHECK_EQ(cutBack.transitionKind, TransitionKind::Cut);
    CHECK_EQ(cutBack.transitionDurationMs, 0);
    CHECK_EQ(cutBack.sourceOps[0].sourceName, std::string("Capture Card A"));
    CHECK(cutBack.sourceOps[0].visible);
    CHECK(!cutBack.sourceOps[0].useTransition);
    CHECK_EQ(sm.state().programIndex, 0);
    CHECK_EQ(sm.state().previewIndex, 1);
}

void testSourceModeDeduplicatesAndSkipsEmptySources()
{
    SwitcherConfig cfg = makeSourceConfig();
    cfg.cameras.push_back({"src-dup", "Cam A Dup", "Capture Card A", ""});
    cfg.cameras.push_back({"src-empty", "Unassigned", "", ""});

    SwitcherStateMachine sm(cfg);
    SwitchAction act = sm.cutToProgram(0);
    CHECK_EQ(act.kind, SwitchAction::Kind::ApplySourceVisibility);
    // Only 3 unique non-empty sources: A (visible), B (hidden), C (hidden)
    CHECK_EQ(act.sourceOps.size(), static_cast<size_t>(3));
    CHECK_EQ(act.sourceOps[0].sourceName, std::string("Capture Card A"));
    CHECK(act.sourceOps[0].visible);
    CHECK_EQ(act.sourceOps[1].sourceName, std::string("Capture Card B"));
    CHECK(!act.sourceOps[1].visible);
    CHECK_EQ(act.sourceOps[2].sourceName, std::string("Capture Card C"));
    CHECK(!act.sourceOps[2].visible);

    // Attempting to cut to empty-target slot is a no-op
    CHECK(sm.cutToProgram(4).isNoOp());
    CHECK_EQ(sm.state().programIndex, 0);
}

void testSourceModeTargetSceneSwitchAndEmptyGuards()
{
    SwitcherStateMachine sm(makeSourceConfig());
    sm.cutToProgram(0);
    sm.selectPreview(2);
    CHECK_EQ(sm.state().programIndex, 0);
    CHECK_EQ(sm.state().previewIndex, 2);

    // Setting same target scene does NOT reset state
    sm.setTargetSceneName("MultiCam Studio");
    CHECK_EQ(sm.state().programIndex, 0);
    CHECK_EQ(sm.state().previewIndex, 2);

    // Switching target scene in Source Mode resets PGM & PVW
    sm.setTargetSceneName("Stage B");
    CHECK_EQ(sm.state().programIndex, -1);
    CHECK_EQ(sm.state().previewIndex, -1);

    // Empty targetSceneName blocks CUT/AUTO/cutToProgram
    sm.setTargetSceneName("");
    sm.selectPreview(1);
    CHECK(sm.cutToProgram(0).isNoOp());
    CHECK(sm.executeCut().isNoOp());
    CHECK(sm.executeAuto().isNoOp());
    CHECK_EQ(sm.state().programIndex, -1);

    // External scene sync is ignored in Source Mode; source visibility sync works
    sm.setTargetSceneName("Stage B");
    CHECK(!sm.syncExternalProgramScene("Capture Card A"));
    CHECK(!sm.syncExternalPreviewScene("Capture Card B"));
    CHECK(sm.syncExternalSourceVisibility("Capture Card C"));
    CHECK_EQ(sm.state().programIndex, 2);
    CHECK(sm.syncExternalSourceVisibility("NonExistent"));
    CHECK_EQ(sm.state().programIndex, -1);
}

// ============================================================================
// Camera Slot Management & Config Tests
// ============================================================================

void testCameraSlotAddUpdateRemoveClamping()
{
    SwitcherStateMachine sm(makeSceneConfig());
    sm.cutToProgram(2);    // Cam 3
    sm.selectPreview(1);   // Cam 2

    // Add camera
    sm.addCamera({"cam-4", "Cam 4", "Scene Cam 4", ""});
    CHECK_EQ(sm.config().cameras.size(), static_cast<size_t>(4));

    // Update valid and invalid
    CHECK(sm.updateCamera(3, {"cam-4", "Cam 4 Updated", "Scene Cam 4B", "#FFFFFF"}));
    CHECK_EQ(sm.config().cameras[3].label, std::string("Cam 4 Updated"));
    CHECK(!sm.updateCamera(-1, {}));
    CHECK(!sm.updateCamera(4, {}));

    // Remove index 0 (before both PVW=1 and PGM=2) -> both decrement
    CHECK(sm.removeCamera(0));
    CHECK_EQ(sm.state().previewIndex, 0);
    CHECK_EQ(sm.state().programIndex, 1);

    // Remove active PGM (index 1) -> PGM becomes -1, PVW (0) unchanged
    CHECK(sm.removeCamera(1));
    CHECK_EQ(sm.state().programIndex, -1);
    CHECK_EQ(sm.state().previewIndex, 0);

    // Remove active PVW (index 0) -> PVW becomes -1
    CHECK(sm.removeCamera(0));
    CHECK_EQ(sm.state().previewIndex, -1);
    CHECK_EQ(sm.config().cameras.size(), static_cast<size_t>(1));

    // Invalid remove returns false
    CHECK(!sm.removeCamera(-1));
    CHECK(!sm.removeCamera(1));
}

void testCameraSlotMoveReorderingTracksIndices()
{
    SwitcherStateMachine sm(makeSceneConfig());
    sm.addCamera({"cam-4", "Cam 4", "Scene Cam 4", ""});
    // Order: [0:Cam1, 1:Cam2, 2:Cam3, 3:Cam4]
    sm.cutToProgram(1);  // Cam2
    sm.selectPreview(3); // Cam4

    // Invalid moves
    CHECK(!sm.moveCamera(-1, 0));
    CHECK(!sm.moveCamera(0, 4));
    CHECK(sm.moveCamera(1, 1)); // no-op returns true

    // Move Cam2 (index 1) forward to index 3 -> [Cam1, Cam3, Cam4, Cam2]
    // PGM was 1 -> becomes 3; PVW was 3 (in (1,3]) -> becomes 2
    CHECK(sm.moveCamera(1, 3));
    CHECK_EQ(sm.config().cameras[3].id, std::string("cam-2"));
    CHECK_EQ(sm.config().cameras[2].id, std::string("cam-4"));
    CHECK_EQ(sm.state().programIndex, 3);
    CHECK_EQ(sm.state().previewIndex, 2);

    // Move Cam2 (index 3) backward to index 0 -> [Cam2, Cam1, Cam3, Cam4]
    // PGM was 3 -> becomes 0; PVW was 2 (in [0,3)) -> becomes 3
    CHECK(sm.moveCamera(3, 0));
    CHECK_EQ(sm.config().cameras[0].id, std::string("cam-2"));
    CHECK_EQ(sm.config().cameras[3].id, std::string("cam-4"));
    CHECK_EQ(sm.state().programIndex, 0);
    CHECK_EQ(sm.state().previewIndex, 3);
}

void testConfigDurationClampingAndModeSwitch()
{
    CHECK_EQ(SwitcherStateMachine::clampDurationMs(-100), kMinTransitionDurationMs);
    CHECK_EQ(SwitcherStateMachine::clampDurationMs(0), kMinTransitionDurationMs);
    CHECK_EQ(SwitcherStateMachine::clampDurationMs(500), 500);
    CHECK_EQ(SwitcherStateMachine::clampDurationMs(99999), kMaxTransitionDurationMs);

    SwitcherConfig cfg = makeSceneConfig();
    cfg.transitionDurationMs = 5; // below min
    SwitcherStateMachine sm(cfg);
    CHECK_EQ(sm.config().transitionDurationMs, kMinTransitionDurationMs);

    sm.setTransitionDurationMs(20000);
    CHECK_EQ(sm.config().transitionDurationMs, kMaxTransitionDurationMs);

    // Mode switch resets indices; same mode preserves indices
    sm.cutToProgram(1);
    sm.selectPreview(2);
    sm.setMode(SwitcherMode::Scene);
    CHECK_EQ(sm.state().programIndex, 1);
    CHECK_EQ(sm.state().previewIndex, 2);

    // PreviewLayout default & mutator
    CHECK_EQ(sm.config().previewLayout, PreviewLayout::PvwPgm);
    sm.setPreviewLayout(PreviewLayout::Multiview);
    CHECK_EQ(sm.config().previewLayout, PreviewLayout::Multiview);
    sm.setPreviewLayout(PreviewLayout::Off);
    CHECK_EQ(sm.config().previewLayout, PreviewLayout::Off);
    CHECK_EQ(sm.state().programIndex, 1);
    CHECK_EQ(sm.state().previewIndex, 2);

    SwitcherConfig cmpA = sm.config();
    SwitcherConfig cmpB = cmpA;
    CHECK(cmpA == cmpB);
    cmpB.previewLayout = PreviewLayout::PvwPgm;
    CHECK(cmpA != cmpB);

    // Shrinking cameras via setConfig clamps out-of-range indices to -1
    SwitcherConfig smaller = sm.config();
    smaller.cameras.resize(2); // valid indices: 0, 1
    sm.setConfig(smaller);
    CHECK_EQ(sm.state().programIndex, 1);
    CHECK_EQ(sm.state().previewIndex, -1);

    // Switching mode resets indices
    sm.setMode(SwitcherMode::Source);
    CHECK_EQ(sm.state().programIndex, -1);
    CHECK_EQ(sm.state().previewIndex, -1);

    // Helper lookup checks
    CHECK_EQ(sm.findCameraByTarget("Scene Cam 2"), 1);
    CHECK_EQ(sm.findCameraByTarget("Missing"), -1);
    CHECK_EQ(sm.findCameraByTarget(""), -1);
    CHECK(sm.isValidCameraIndex(0));
    CHECK(sm.isValidCameraIndex(1));
    CHECK(!sm.isValidCameraIndex(2));
    CHECK(!sm.isValidCameraIndex(-1));
}

// ============================================================================
// DSK / Overlay Management Tests
// ============================================================================

void testOverlaySlotManagementAndActiveState()
{
    SwitcherConfig cfg = makeSceneConfig();
    cfg.overlays = {
        {"dsk-1", "Logo", "", "Station Logo", "#F59E0B"},
        {"dsk-2", "Lower Third", "Overlays Scene", "Guest L3", ""},
    };

    SwitcherStateMachine sm(cfg);
    CHECK_EQ(sm.config().overlays.size(), static_cast<size_t>(2));
    CHECK_EQ(sm.state().overlayActive.size(), static_cast<size_t>(2));
    CHECK(!sm.state().overlayActive[0]);
    CHECK(!sm.state().overlayActive[1]);
    CHECK(sm.isValidOverlayIndex(0));
    CHECK(sm.isValidOverlayIndex(1));
    CHECK(!sm.isValidOverlayIndex(-1));
    CHECK(!sm.isValidOverlayIndex(2));

    // Toggle active states
    CHECK(sm.setOverlayActive(0, true));
    CHECK(!sm.setOverlayActive(0, true)); // idempotent
    CHECK(!sm.setOverlayActive(5, true)); // out of bounds
    CHECK(sm.state().overlayActive[0]);
    CHECK(!sm.state().overlayActive[1]);

    // Add overlay -> overlayActive grows with false
    sm.addOverlay({"dsk-3", "Ticker", "", "News Ticker", "#10B981"});
    CHECK_EQ(sm.config().overlays.size(), static_cast<size_t>(3));
    CHECK_EQ(sm.state().overlayActive.size(), static_cast<size_t>(3));
    CHECK(!sm.state().overlayActive[2]);

    // Update overlay
    CHECK(sm.updateOverlay(1, {"dsk-2", "Guest Banner", "Overlays Scene", "Guest L3", "#3B82F6"}));
    CHECK_EQ(sm.config().overlays[1].label, std::string("Guest Banner"));
    CHECK(!sm.updateOverlay(-1, {}));
    CHECK(!sm.updateOverlay(3, {}));

    // Move overlay 0 (active=true) to index 2 -> active flag moves with it
    CHECK(sm.moveOverlay(0, 2));
    CHECK_EQ(sm.config().overlays[2].id, std::string("dsk-1"));
    CHECK(!sm.state().overlayActive[0]);
    CHECK(!sm.state().overlayActive[1]);
    CHECK(sm.state().overlayActive[2]);
    CHECK(sm.moveOverlay(1, 1));  // same index no-op
    CHECK(!sm.moveOverlay(-1, 0));
    CHECK(!sm.moveOverlay(0, 3));

    // Remove overlay 1 -> active vector shrinks in lockstep
    CHECK(sm.removeOverlay(1));
    CHECK_EQ(sm.config().overlays.size(), static_cast<size_t>(2));
    CHECK_EQ(sm.state().overlayActive.size(), static_cast<size_t>(2));
    CHECK(!sm.state().overlayActive[0]);
    CHECK(sm.state().overlayActive[1]);
    CHECK(!sm.removeOverlay(-1));
    CHECK(!sm.removeOverlay(2));

    // Clear all overlays state
    CHECK(sm.clearAllOverlaysState());
    CHECK(!sm.state().overlayActive[0]);
    CHECK(!sm.state().overlayActive[1]);
    CHECK(!sm.clearAllOverlaysState()); // already all false

    // SwitcherConfig::operator== includes overlays
    SwitcherConfig cmpA = sm.config();
    SwitcherConfig cmpB = cmpA;
    CHECK(cmpA == cmpB);
    cmpB.overlays[0].sourceName = "Changed Source";
    CHECK(cmpA != cmpB);
}

// ============================================================================
// Title Bar (VDO) Management Tests
// ============================================================================

void testTitleBarSlotManagementAndActiveTracking()
{
    SwitcherConfig cfg = makeSceneConfig();
    cfg.titleBars = {
        {"tb-1", "Intro Bumper", "C:/videos/intro.mp4", "Welcome!", TitleBarPosition::Fullscreen, false, "#06B6D4"},
        {"tb-2", "Breaking News", "C:/videos/l3.webm", "Live Update", TitleBarPosition::LowerThird, true, ""},
    };

    SwitcherStateMachine sm(cfg);
    CHECK_EQ(sm.config().titleBars.size(), static_cast<size_t>(2));
    CHECK_EQ(sm.state().activeTitleBarIndex, -1);
    CHECK(sm.isValidTitleBarIndex(0));
    CHECK(sm.isValidTitleBarIndex(1));
    CHECK(!sm.isValidTitleBarIndex(-1));
    CHECK(!sm.isValidTitleBarIndex(2));

    // Set active title bar
    CHECK(sm.setActiveTitleBar(1));
    CHECK(!sm.setActiveTitleBar(1));  // idempotent
    CHECK(!sm.setActiveTitleBar(5));  // invalid
    CHECK_EQ(sm.state().activeTitleBarIndex, 1);

    // Add title bar
    sm.addTitleBar({"tb-3", "Top Ticker", "C:/videos/top.mov", "", TitleBarPosition::TopBar, true, "#10B981"});
    CHECK_EQ(sm.config().titleBars.size(), static_cast<size_t>(3));

    // Update title bar
    CHECK(sm.updateTitleBar(2, {"tb-3", "Top Banner", "C:/videos/top2.mov", "Breaking", TitleBarPosition::TopBar, false, "#3B82F6"}));
    CHECK_EQ(sm.config().titleBars[2].label, std::string("Top Banner"));
    CHECK_EQ(sm.config().titleBars[2].position, TitleBarPosition::TopBar);
    CHECK(!sm.updateTitleBar(-1, {}));
    CHECK(!sm.updateTitleBar(3, {}));

    // Move active title bar (1 -> 2) -> activeTitleBarIndex follows to 2
    CHECK(sm.moveTitleBar(1, 2));
    CHECK_EQ(sm.config().titleBars[2].id, std::string("tb-2"));
    CHECK_EQ(sm.state().activeTitleBarIndex, 2);

    // Move slot 2 backward to 0 -> activeTitleBarIndex follows to 0
    CHECK(sm.moveTitleBar(2, 0));
    CHECK_EQ(sm.config().titleBars[0].id, std::string("tb-2"));
    CHECK_EQ(sm.state().activeTitleBarIndex, 0);
    CHECK(sm.moveTitleBar(0, 0)); // no-op
    CHECK(!sm.moveTitleBar(-1, 0));
    CHECK(!sm.moveTitleBar(0, 3));

    // Remove slot after active (index 2) -> active stays 0
    CHECK(sm.removeTitleBar(2));
    CHECK_EQ(sm.state().activeTitleBarIndex, 0);

    // Remove active slot (index 0) -> active resets to -1
    CHECK(sm.removeTitleBar(0));
    CHECK_EQ(sm.state().activeTitleBarIndex, -1);
    CHECK(!sm.removeTitleBar(-1));
    CHECK(!sm.removeTitleBar(1));

    // setActiveTitleBar(-1) when already -1 returns false
    CHECK(!sm.setActiveTitleBar(-1));

    // setConfig shrinking titleBars clamps out-of-range activeTitleBarIndex to -1
    sm.setActiveTitleBar(0);
    CHECK_EQ(sm.state().activeTitleBarIndex, 0);
    SwitcherConfig emptyTb = sm.config();
    emptyTb.titleBars.clear();
    sm.setConfig(emptyTb);
    CHECK_EQ(sm.state().activeTitleBarIndex, -1);

    // SwitcherConfig::operator== includes titleBars
    SwitcherConfig cmpA = cfg;
    SwitcherConfig cmpB = cfg;
    CHECK(cmpA == cmpB);
    cmpB.titleBars[0].position = TitleBarPosition::TopBar;
    CHECK(cmpA != cmpB);
}

} // namespace

int main()
{
    RUN_TEST(testSceneModePreviewSelectionStudioOffAndOn);
    RUN_TEST(testSceneModeProgramDirectCutAndAutoSwap);
    RUN_TEST(testSceneModeExecuteCutSwapsPvwToPgm);
    RUN_TEST(testSceneModeExecuteAutoTransitionsPvwToPgm);
    RUN_TEST(testSceneModeExternalSync);

    RUN_TEST(testSourceModeAtomicVisibilityCutAndAuto);
    RUN_TEST(testSourceModeDeduplicatesAndSkipsEmptySources);
    RUN_TEST(testSourceModeTargetSceneSwitchAndEmptyGuards);

    RUN_TEST(testCameraSlotAddUpdateRemoveClamping);
    RUN_TEST(testCameraSlotMoveReorderingTracksIndices);
    RUN_TEST(testConfigDurationClampingAndModeSwitch);
    RUN_TEST(testOverlaySlotManagementAndActiveState);
    RUN_TEST(testTitleBarSlotManagementAndActiveTracking);

    std::cout << "\nSummary: " << (g_testsRun - g_testsFailed) << "/" << g_testsRun
              << " test suites passed.\n";

    if (g_testsFailed > 0) {
        std::cerr << g_testsFailed << " assertion(s) failed.\n";
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
