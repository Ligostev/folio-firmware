#pragma once

#include "../Activity.h"
#include "util/ButtonNavigator.h"

#include "PetActionMenu.h"
#include "PetAnimationIcons.h"
#include "PetStatsPanel.h"

// Main virtual pet interaction screen.
// Sprite + status icons + scrollable action menu + extended stat bars.
// Up/Down = navigate menu | Confirm = execute action | Back = exit
//
// Animation: idle breathing (Y-offset bob) + egg wobble (X-offset) + action feedback icons.
// Hatch flow: keyboard entry for name → type selection screen → hatchNew().
class VirtualPetActivity final : public Activity {
 public:
  explicit VirtualPetActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("Virtual Pet", renderer, mappedInput) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;
  // Never spin the loop without its delay: waiting for an e-ink frame in a
  // tight loop starved the render task (froze after a few quick pats).
  bool skipLoopDelay() override { return false; }

 private:
  enum class ScreenMode { NORMAL, TYPE_SELECT, MORE, HALL };

  void renderNoPet() const;
  void renderDead() const;
  void renderRetired() const;
  void renderMore() const;
  void renderHall() const;
  void renderAlive() const;
  void renderTypeSelect() const;

  void executeSelectedAction();

  // Touch (X4 Pro): actions as a grid of buttons, type list rows tappable.
  static constexpr int GRID_COLS = 4;
  static constexpr int GRID_BTN_H = 50;
  static constexpr int GRID_GAP = 6;
  static int gridRows() { return (PetActionMenu::count() + GRID_COLS - 1) / GRID_COLS; }
  void renderActionGrid(int top) const;
  int hitActionGrid(int x, int y) const;
  bool handleTouch();
  uint32_t idleFrames = 0;
  mutable int touchGridTop = -1;
  mutable int typeListTop = 0;
  mutable int typeRowH = 0;
  mutable int typeListX = 0;

  // Hatch/customize helpers
  void startHatchFlow();
  void startRenameFlow();
  void startTypeSelectForHatch();
  void startTypeSelectForChange();
  void confirmTypeSelect();

  // Animation helpers
  void updateAnimation();
  void triggerActionIcon(PetAnimIcon icon);
  bool animActive() const;

  ButtonNavigator buttonNavigator;
  PetActionMenu actionMenu;
  PetStatsPanel statsPanel;

  ScreenMode screenMode = ScreenMode::NORMAL;
  char pendingName[20] = {};
  int typeSelectIndex = 0;
  bool hatchAfterTypeSelect = false;

  // Animation state
  uint8_t animFrame = 0;             // 0, 1, or 2 — cycles through 3 animation frames
  unsigned long lastAnimMs = 0;      // millis() of last frame toggle

  // Egg rocking: a quick 3-step tilt (left, right, centre). Happens on its own
  // more often as hatching nears, and right away on "pat".
  static constexpr unsigned long WOBBLE_STEP_MS = 280;
  static constexpr uint8_t WOBBLE_STEPS = 7;  // tilt angles: -9,+8,-6,+5,-3,+2,0 (damped sway)
  mutable bool wobbleFrameShown = false;      // set by render: advance only after a frame hit the screen
  uint8_t wobbleStep = 0;            // 0 = still, 1..WOBBLE_STEPS = frame of the rock
  mutable bool clearPreviewFirst = false;
  mutable bool secondPassPending = false;    // type select: blank the old pet before drawing the new one
  unsigned long wobbleStepMs = 0;    // when the current step was shown
  unsigned long nextWobbleMs = 0;    // when the next idle rock starts
  uint32_t wobbleCount = 0;
  // Idle animation (egg rocking, blinking) stops after this long without
  // input, so a pet screen left open costs no more than a book page.
  static constexpr unsigned long IDLE_ANIM_TIMEOUT_MS = 120000;
  unsigned long lastInputMs = 0;
  int eggCrackLevel() const;         // 0..2 from progress toward hatching
  void startWobble();
  PetAnimIcon actionIcon = PetAnimIcon::NONE;
  unsigned long actionIconEndMs = 0; // millis() when icon should disappear

  static constexpr unsigned long ANIM_INTERVAL_MS = 30000;  // idle blink period (was 4 s: constant e-ink refreshes made taps lag)
  static constexpr unsigned long ACTION_ICON_DURATION_MS = 1500;
};
