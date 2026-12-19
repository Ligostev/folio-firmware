#pragma once

#include "../Activity.h"
#include "PetActionMenu.h"
#include "PetAnimationIcons.h"
#include "PetStatsPanel.h"
#include "util/ButtonNavigator.h"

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
  enum class ScreenMode { NORMAL, TYPE_SELECT, MORE, HALL, CUPS, ACHIEVE, DIARY };

  void renderNoPet() const;
  void renderDead() const;
  void renderRetired() const;
  void renderMore() const;
  void toggleSleepScreen();
  static constexpr int MORE_COUNT = 5;
  void renderHall() const;
  // "Play" mini-game: find the ball under one of three cups.
  void startCups();
  void renderCups() const;
  bool handleCupsTouch(int x, int y);
  void leaveCups();
  int8_t cupBall = 0;
  int8_t cupPick = -1;      // -1 until a cup is chosen
  bool cupsScored = false;  // first pick of a visit counts as the hour's play
  static constexpr int CUP_W = 96, CUP_H = 104, CUP_GAP = 44, CUP_LIFT = 44;
  int cupTop() const;
  int cupX(int i) const;
  // Badges and the reading diary, both derived from the reading journal.
  void renderAchievements() const;
  void renderDiary() const;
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
  // E-ink blacks fade when a fast-refreshed picture sits for long: repaint it cleanly
  // once the screen goes idle, then every IDLE_REFRESH_MS while it stays open.
  bool idleRefreshed = false;
  unsigned long lastIdleRefreshMs = 0;
  static constexpr unsigned long IDLE_REFRESH_MS = 30UL * 60UL * 1000UL;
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
  bool idleRefresh();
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
  uint8_t animFrame = 0;         // 0, 1, or 2 — cycles through 3 animation frames
  unsigned long lastAnimMs = 0;  // millis() of last frame toggle

  // Egg rocking: a quick 3-step tilt (left, right, centre). Happens on its own
  // more often as hatching nears, and right away on "pat".
  static constexpr unsigned long WOBBLE_STEP_MS = 280;
  static constexpr uint8_t WOBBLE_STEPS = 7;  // tilt angles: -9,+8,-6,+5,-3,+2,0 (damped sway)
  mutable bool wobbleFrameShown = false;      // set by render: advance only after a frame hit the screen
  uint8_t wobbleStep = 0;                     // 0 = still, 1..WOBBLE_STEPS = frame of the rock
  mutable bool clearPreviewFirst = false;
  unsigned long lastClockCheckMs = 0;
  static constexpr unsigned long CLOCK_CHECK_MS = 60000;
  mutable bool secondPassPending = false;  // type select: blank the old pet before drawing the new one
  unsigned long wobbleStepMs = 0;          // when the current step was shown
  unsigned long nextWobbleMs = 0;          // when the next idle rock starts
  uint32_t wobbleCount = 0;
  // Idle animation (egg rocking, blinking) stops after this long without
  // input, so a pet screen left open costs no more than a book page.
  static constexpr unsigned long IDLE_ANIM_TIMEOUT_MS = 120000;
  unsigned long lastInputMs = 0;
  int eggCrackLevel() const;  // 0..2 from progress toward hatching
  void startWobble();
  PetAnimIcon actionIcon = PetAnimIcon::NONE;
  unsigned long actionIconEndMs = 0;  // millis() when icon should disappear
  // Pose shown together with the action icon; reset when the icon goes away (no extra refresh).
  enum class React : uint8_t { NONE, HOP, DIP, SQUINT, SHAKE };
  React react = React::NONE;
  void startReaction(React kind);
  const char* unavailableReason(PetAction action) const;
  void growthHint(char* buf, size_t len) const;

  static constexpr unsigned long ANIM_INTERVAL_MS =
      30000;  // idle blink period (was 4 s: constant e-ink refreshes made taps lag)
  static constexpr unsigned long ACTION_ICON_DURATION_MS = 1500;
};
