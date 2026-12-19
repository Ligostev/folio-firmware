#include "VirtualPetActivity.h"

#include <Arduino.h>
#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <cstdio>
#include <cstring>

#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "GameTouch.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/UITheme.h"
#include "pet/PetEvolution.h"
#include "pet/PetManager.h"
#include "pet/PetReadingStatsShim.h"
#include "pet/PetSpriteRenderer.h"
#include "pet/PetState.h"

// ---- Lifecycle ----------------------------------------------------------

void VirtualPetActivity::onEnter() {
  Activity::onEnter();
  PET_MANAGER.load();
  PET_MANAGER.setFeedback(nullptr);  // fresh visit: show the reading greeting or the growth hint
  PET_MANAGER.syncFromReadingStats();
  PET_MANAGER.tick();  // saves if anything changed; sync saved the rest
  lastAnimMs = millis();
  lastInputMs = millis();
  requestUpdate();
}

int VirtualPetActivity::hitActionGrid(const int x, const int y) const {
  if (touchGridTop < 0 || y < touchGridTop) return -1;
  const int bw = gametouch::buttonWidth(renderer, GRID_COLS);
  const int row = (y - touchGridTop) / (GRID_BTN_H + GRID_GAP);
  if (row >= gridRows()) return -1;
  const int col = (x - gametouch::BAR_SIDE + GRID_GAP / 2) / (bw + gametouch::BAR_GAP);
  if (col < 0 || col >= GRID_COLS) return -1;
  const int idx = row * GRID_COLS + col;
  return idx <= PetActionMenu::count() ? idx : -1;  // == count(): the "More" cell
}

// Returns true when a tap was consumed.
bool VirtualPetActivity::handleTouch() {
  if (!mappedInput.hasTouch() || mappedInput.wasReleased(MappedInputManager::Button::Back)) return false;
  int tx = 0, ty = 0;
  if (!mappedInput.wasScreenTapped(tx, ty)) return false;
  lastInputMs = millis();
  const auto& metrics = UITheme::getInstance().getMetrics();
  if (ty < metrics.topPadding + metrics.headerHeight) return false;  // header

  if (screenMode == ScreenMode::TYPE_SELECT) {
    if (gametouch::hitBar(renderer, tx, ty, 1) == 0) {
      confirmTypeSelect();
      return true;
    }
    if (typeRowH > 0 && tx >= typeListX - 8 && ty >= typeListTop) {
      const int i = (ty - typeListTop) / typeRowH;
      if (i >= 0 && i < static_cast<int>(PetTypeNames::COUNT)) {
        typeSelectIndex = i;
        clearPreviewFirst = true;  // blank-then-draw: no ghost and no black flash
        requestUpdate();
      }
    }
    return true;
  }

  if (screenMode == ScreenMode::MORE) {
    const int i = gametouch::hitChoices(renderer, tx, ty, MORE_COUNT);
    if (i == 0) screenMode = ScreenMode::HALL;
    if (i == 1) screenMode = ScreenMode::ACHIEVE;
    if (i == 2) screenMode = ScreenMode::DIARY;
    if (i == 3) PET_MANAGER.setNoAging(!PET_MANAGER.getState().noAging);
    if (i == 4) toggleSleepScreen();
    if (i >= 0) requestUpdate();
    return true;
  }
  if (screenMode == ScreenMode::CUPS) return handleCupsTouch(tx, ty);
  // Read-only pages; Back leaves.
  if (screenMode == ScreenMode::HALL || screenMode == ScreenMode::ACHIEVE || screenMode == ScreenMode::DIARY) {
    return true;
  }

  if (!PET_MANAGER.exists() || !PET_MANAGER.isAlive()) {
    const int b = gametouch::hitBar(renderer, tx, ty, 2);
    if (b == 0) startHatchFlow();
    if (b == 1) {
      screenMode = ScreenMode::HALL;
      requestUpdate();
    }
    return true;
  }

  // Tapping the pet itself pats it (same as the "Pat" button).
  {
    const int petSize = PetSpriteRenderer::displaySize(3);
    const int px = (renderer.getScreenWidth() - petSize) / 2;
    const int py = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
    if (tx >= px - 20 && tx < px + petSize + 20 && ty >= py && ty < py + petSize) {
      if (actionMenu.isActionAvailable(PetAction::PET_PET, PET_MANAGER.getState())) {
        actionMenu.select(static_cast<int>(PetAction::PET_PET));
        executeSelectedAction();
        requestUpdate();
      } else if (const char* why = unavailableReason(PetAction::PET_PET)) {
        PET_MANAGER.setFeedback(why);  // e.g. asleep: say so instead of ignoring the tap
        requestUpdate();
      }
      return true;
    }
  }

  const int idx = hitActionGrid(tx, ty);
  if (idx == PetActionMenu::count()) {  // the 12th cell: "More"
    screenMode = ScreenMode::MORE;
    requestUpdate();
    return true;
  }
  if (idx >= 0) {
    if (!actionMenu.isActionAvailable(static_cast<PetAction>(idx), PET_MANAGER.getState())) {
      // Say why the button is greyed out instead of ignoring the tap.
      const char* why = unavailableReason(static_cast<PetAction>(idx));
      if (why) {
        PET_MANAGER.setFeedback(why);
        requestUpdate();
      }
      return true;
    }
    actionMenu.select(idx);
    executeSelectedAction();
    requestUpdate();
  }
  return true;
}

void VirtualPetActivity::loop() {
  // While the screen stays open, keep sleep and calls in step with the clock.
  if (millis() - lastClockCheckMs >= CLOCK_CHECK_MS) {
    RenderLock lock(*this);  // the render task reads the pet state
    lastClockCheckMs = millis();
    auto& pm = PET_MANAGER;
    const bool wasSleeping = pm.getState().isSleeping, wasCalling = pm.getState().attentionCall;
    pm.tick();
    if (screenMode == ScreenMode::NORMAL &&
        (pm.getState().isSleeping != wasSleeping || pm.getState().attentionCall != wasCalling))
      requestUpdate();
  }
  if (secondPassPending) {
    secondPassPending = false;
    requestUpdate();  // pass 2 of a pet switch: draw the new pet
  }
  // Taps are hit-tested against layout fields that render() writes on the
  // render task: read them under its lock. Buttons stay outside it, so a
  // press is never held up behind a slow e-ink refresh and seen as a hold.
  bool touched;
  {
    RenderLock lock(*this);
    touched = handleTouch();
  }
  if (touched) {
    updateAnimation();
    return;
  }
  if (screenMode == ScreenMode::CUPS) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) leaveCups();
    idleRefresh();
    return;
  }
  if (screenMode == ScreenMode::MORE || screenMode == ScreenMode::HALL || screenMode == ScreenMode::ACHIEVE ||
      screenMode == ScreenMode::DIARY) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      // Pages opened from "More" go back there; "More" itself and the hall without a pet go to the pet.
      const bool fromMore = screenMode != ScreenMode::MORE && PET_MANAGER.exists() && PET_MANAGER.isAlive();
      screenMode = fromMore ? ScreenMode::MORE : ScreenMode::NORMAL;
      requestUpdate();
    }
    idleRefresh();
    return;
  }
  // Type selection mode: handle Up/Down/Confirm/Back inline
  if (screenMode == ScreenMode::TYPE_SELECT) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      screenMode = ScreenMode::NORMAL;
      requestUpdate();
      return;
    }
    // One step per press, no auto-repeat: a pet switch is a slow two-pass e-ink
    // redraw, and during it a short press reads as a hold and keeps scrolling.
    buttonNavigator.onPreviousPress([this] {
      typeSelectIndex = (typeSelectIndex > 0) ? typeSelectIndex - 1 : PetTypeNames::COUNT - 1;
      clearPreviewFirst = true;
      requestUpdate();
    });
    buttonNavigator.onNextPress([this] {
      typeSelectIndex = (typeSelectIndex + 1) % PetTypeNames::COUNT;
      clearPreviewFirst = true;
      requestUpdate();
    });
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      confirmTypeSelect();
    }
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    PET_MANAGER.save();
    finish();
    return;
  }

  if (!PET_MANAGER.exists() || !PET_MANAGER.isAlive()) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      startHatchFlow();
    }
    return;
  }

  bool changed = false;
  buttonNavigator.onPreviousPress([&] {
    actionMenu.moveUp();
    changed = true;
  });
  buttonNavigator.onNextPress([&] {
    actionMenu.moveDown();
    changed = true;
  });
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    executeSelectedAction();
    changed = true;
  }

  // Animation timer: idle breathing + action icon expiry
  updateAnimation();

  if (changed) requestUpdate();
}

void VirtualPetActivity::executeSelectedAction() {
  const PetAction action = actionMenu.getSelected();
  auto& pm = PET_MANAGER;
  // Icon and reaction only when the action really happened.
  switch (action) {
    case PetAction::FEED_MEAL:
      if (pm.feedMeal()) {
        triggerActionIcon(PetAnimIcon::FOOD);
        startReaction(React::DIP);
      }
      break;
    case PetAction::FEED_SNACK:
      if (pm.feedSnack()) {
        triggerActionIcon(PetAnimIcon::SNACK);
        startReaction(React::HOP);
      }
      break;
    case PetAction::MEDICINE:
      if (pm.giveMedicine()) {
        triggerActionIcon(PetAnimIcon::MEDICINE);
        startReaction(React::SQUINT);
      }
      break;
    case PetAction::EXERCISE: {
      const auto& st = pm.getState();
      // Can't play now: exercise() explains why (asleep, sick, minutes to wait).
      if (st.isSleeping || st.isSick || pm.exerciseWaitMin() > 0) {
        pm.exercise();
      } else {
        startCups();
      }
      break;
    }
    case PetAction::CLEAN:
      if (pm.cleanBathroom()) {
        triggerActionIcon(PetAnimIcon::CLEAN);
        startReaction(React::HOP);
      }
      break;
    case PetAction::SCOLD:
      if (pm.disciplinePet()) {
        triggerActionIcon(PetAnimIcon::SCOLD);
        startReaction(React::SHAKE);
      }
      break;
    case PetAction::IGNORE_CRY:
      pm.ignoreCry();
      break;
    case PetAction::TOGGLE_LIGHTS:
      if (pm.toggleLights()) triggerActionIcon(PetAnimIcon::SLEEP);
      break;
    case PetAction::PET_PET:
      if (pm.pet()) {
        triggerActionIcon(PetAnimIcon::HEART);
        // Don't restart a rock that is already running (rapid pats).
        if (pm.getState().stage == PetStage::EGG) {
          if (wobbleStep == 0) startWobble();
        } else {
          startReaction(React::SQUINT);
        }
      }
      break;
    case PetAction::RENAME:
      startRenameFlow();
      return;
    case PetAction::CHANGE_TYPE:
      startTypeSelectForChange();
      return;
    default:
      break;
  }
}

void VirtualPetActivity::startReaction(React kind) { react = kind; }

// ---- Cups mini-game ------------------------------------------------------

int VirtualPetActivity::cupTop() const { return renderer.getScreenHeight() / 2 + 70; }  // below the pet

int VirtualPetActivity::cupX(const int i) const {
  const int total = 3 * CUP_W + 2 * CUP_GAP;
  return (renderer.getScreenWidth() - total) / 2 + i * (CUP_W + CUP_GAP);
}

void VirtualPetActivity::startCups() {
  screenMode = ScreenMode::CUPS;
  cupBall = static_cast<int8_t>(random(3));
  cupPick = -1;
  requestUpdate();
}

bool VirtualPetActivity::handleCupsTouch(const int x, const int y) {
  const int b = gametouch::hitBar(renderer, x, y, 2);
  if (b == 0) {  // another round (just for fun after the first)
    cupBall = static_cast<int8_t>(random(3));
    cupPick = -1;
    requestUpdate();
    return true;
  }
  if (b == 1) {
    leaveCups();
    return true;
  }
  if (cupPick >= 0) return true;
  if (y < cupTop() - CUP_LIFT || y > cupTop() + CUP_H + 20) return true;
  for (int i = 0; i < 3; i++) {
    if (x >= cupX(i) - CUP_GAP / 2 && x < cupX(i) + CUP_W + CUP_GAP / 2) {
      cupPick = static_cast<int8_t>(i);
      if (!cupsScored) {
        // The first guess is this hour's play: the usual exercise, plus joy for a hit.
        cupsScored = true;
        if (PET_MANAGER.exercise()) PET_MANAGER.cupsResult(cupPick == cupBall);
      }
      requestUpdate();
      break;
    }
  }
  return true;
}

void VirtualPetActivity::leaveCups() {
  screenMode = ScreenMode::NORMAL;
  if (cupsScored) {
    triggerActionIcon(PetAnimIcon::EXERCISE);
    startReaction(React::HOP);
  }
  cupsScored = false;
  requestUpdate();
}

const char* VirtualPetActivity::unavailableReason(PetAction action) const {
  const auto& st = PET_MANAGER.getState();
  if (st.stage == PetStage::EGG) return tr(STR_PET_WHY_EGG);
  switch (action) {
    case PetAction::FEED_MEAL:
    case PetAction::FEED_SNACK:
      return st.isSleeping ? tr(STR_PET_BLOCKED_SLEEPING) : tr(STR_PET_BLOCKED_SICK);
    case PetAction::EXERCISE:
      return st.isSleeping ? tr(STR_PET_BLOCKED_SLEEPING) : tr(STR_PET_BLOCKED_EXERCISE);
    case PetAction::MEDICINE:
      return st.isSleeping ? tr(STR_PET_BLOCKED_SLEEPING) : tr(STR_PET_WHY_HEALTHY);
    case PetAction::CLEAN:
      return tr(STR_PET_ALREADY_CLEAN);
    case PetAction::SCOLD:
    case PetAction::IGNORE_CRY:
      return tr(STR_PET_WHY_NO_CALL);
    case PetAction::PET_PET:
      return tr(STR_PET_BLOCKED_SLEEPING);
    default:
      return nullptr;
  }
}

// What is still missing for the next stage, e.g. "До взросления: 2 дн и 45 мин чтения".
void VirtualPetActivity::growthHint(char* buf, size_t len) const {
  buf[0] = '\0';
  const auto& st = PET_MANAGER.getState();
  const uint8_t idx = static_cast<uint8_t>(st.stage);
  if (st.stage == PetStage::EGG || idx >= static_cast<uint8_t>(PetStage::ELDER)) return;
  const auto& req = PetConfig::EVOLUTION[idx];
  const uint32_t needH = static_cast<uint32_t>(req.minDays) * 24u;
  const uint32_t haveH = static_cast<uint32_t>(st.daysAtStage) * 24u + st.hoursIntoDay;
  const uint32_t daysLeft = haveH >= needH ? 0 : (needH - haveH + 23u) / 24u;
  const uint32_t pagesLeft = st.totalPagesRead >= req.minPages ? 0 : req.minPages - st.totalPagesRead;
  const uint32_t minLeft = (pagesLeft * 90u + 59u) / 60u;
  if (daysLeft && minLeft) {
    snprintf(buf, len, tr(STR_PET_GROW_BOTH_FMT), (unsigned)daysLeft, (unsigned)minLeft);
  } else if (daysLeft) {
    snprintf(buf, len, tr(STR_PET_GROW_DAYS_FMT), (unsigned)daysLeft);
  } else if (minLeft) {
    snprintf(buf, len, tr(STR_PET_GROW_READ_FMT), (unsigned)minLeft);
  } else if (st.hunger < req.minAvgHunger) {
    snprintf(buf, len, "%s", tr(STR_PET_GROW_FEED));
  } else if (idx == 3 && (st.currentStreak < 7 || st.booksFinished < 1)) {
    snprintf(buf, len, "%s", tr(STR_PET_GROW_STREAK));
  } else {
    snprintf(buf, len, "%s", tr(STR_PET_GROW_SOON));
  }
}

// ---- Animation helpers (render methods in VirtualPetActivityRender.cpp) ----

// Fast refreshes fade the panel: once input stops, and every IDLE_REFRESH_MS
// after, redraw with a deep (half) refresh. Returns true when one was requested.
bool VirtualPetActivity::idleRefresh() {
  const unsigned long now = millis();
  if (mappedInput.wasReleased(MappedInputManager::Button::Up) ||
      mappedInput.wasReleased(MappedInputManager::Button::Down) ||
      mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    lastInputMs = now;
  }
  if (now - lastInputMs < IDLE_ANIM_TIMEOUT_MS) {
    idleRefreshed = false;
    return false;
  }
  if (idleRefreshed && now - lastIdleRefreshMs < IDLE_REFRESH_MS) return false;
  idleRefreshed = true;
  lastIdleRefreshMs = now;
  renderer.promoteNextRefresh(HalDisplay::HALF_REFRESH);
  requestUpdate();
  return true;
}

void VirtualPetActivity::updateAnimation() {
  const unsigned long now = millis();

  // Action icon expiry
  if (actionIcon != PetAnimIcon::NONE && now >= actionIconEndMs) {
    actionIcon = PetAnimIcon::NONE;
    react = React::NONE;  // back to the normal pose in the same refresh
    requestUpdate();
  }

  if (idleRefresh()) return;
  const bool idle = now - lastInputMs >= IDLE_ANIM_TIMEOUT_MS;

  const bool isEgg =
      PET_MANAGER.exists() && PET_MANAGER.getState().stage == PetStage::EGG && screenMode == ScreenMode::NORMAL;
  if (isEgg) {
    if (wobbleStep != 0) {
      // Next tilt only once the current one was really drawn: e-ink refresh is
      // slower than the timer, and skipped frames made it lean one way only.
      // Safety: if a frame never got drawn, move on instead of waiting forever.
      const bool stale = now - wobbleStepMs >= 2000;
      if ((wobbleFrameShown || stale) && now - wobbleStepMs >= WOBBLE_STEP_MS) {
        wobbleFrameShown = false;
        wobbleStepMs = now;
        if (++wobbleStep > WOBBLE_STEPS) {
          wobbleStep = 0;
          // Clean refresh every few rocks so fast-refresh ghosts don't pile up.
          if (++wobbleCount % 5 == 0) renderer.promoteNextRefresh(HalDisplay::HALF_REFRESH);
        }
        requestUpdate();
      }
    } else {
      // Rocks more often as it gets closer to hatching: 30 s, 15 s, 10 s.
      static constexpr unsigned long kInterval[3] = {30000, 15000, 10000};
      if (nextWobbleMs == 0) nextWobbleMs = now + kInterval[eggCrackLevel()];
      if (!idle && (long)(now - nextWobbleMs) >= 0) {
        nextWobbleMs = now + kInterval[eggCrackLevel()];
        startWobble();
      }
    }
    return;  // an egg has no idle blink
  }

  // Idle breathing / wobble toggle
  if (!idle && now - lastAnimMs >= ANIM_INTERVAL_MS) {
    lastAnimMs = now;
    animFrame = (animFrame + 1) % 3;
    // Every few idle frames do a half refresh to wipe fast-refresh ghosting.
    if (++idleFrames % 6 == 0) renderer.promoteNextRefresh(HalDisplay::HALF_REFRESH);
    requestUpdate();
  }
}

// The switch swaps the device sleep screen to the pet and back to whatever was chosen before.
void VirtualPetActivity::toggleSleepScreen() {
  if (SETTINGS.sleepScreen == CrossPointSettings::PET) {
    uint8_t prev = APP_STATE.sleepScreenBeforePet;
    if (prev >= CrossPointSettings::SLEEP_SCREEN_MODE_COUNT || prev == CrossPointSettings::PET) {
      prev = CrossPointSettings::DARK;
    }
    SETTINGS.sleepScreen = prev;
  } else {
    APP_STATE.sleepScreenBeforePet = SETTINGS.sleepScreen;
    SETTINGS.sleepScreen = CrossPointSettings::PET;
    APP_STATE.saveToFile();
  }
  SETTINGS.saveToFile();
}

int VirtualPetActivity::eggCrackLevel() const { return PetEvolution::eggCrackLevel(PET_MANAGER.getState()); }

void VirtualPetActivity::startWobble() {
  wobbleStep = 1;
  wobbleFrameShown = false;
  wobbleStepMs = millis();
  requestUpdate();
}

void VirtualPetActivity::triggerActionIcon(PetAnimIcon icon) {
  actionIcon = icon;
  actionIconEndMs = millis() + ACTION_ICON_DURATION_MS;
}

bool VirtualPetActivity::animActive() const { return actionIcon != PetAnimIcon::NONE; }

// ---- Hatch / rename / type-change flow ------------------------------------

void VirtualPetActivity::startHatchFlow() {
  // Step 1: ask for a name via keyboard
  const char* currentName = PET_MANAGER.exists() ? PET_MANAGER.getState().petName : "";
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_PET_ENTER_NAME), currentName,
                                                           19, InputType::Text);
  if (!keyboard) {
    LOG_ERR("PET", "OOM: KeyboardEntryActivity");
    return;
  }
  startActivityForResult(std::move(keyboard), [this](const ActivityResult& result) {
    if (!result.isCancelled) {
      auto text = std::get<KeyboardResult>(result.data).text;
      strncpy(pendingName, text.c_str(), sizeof(pendingName) - 1);
      pendingName[sizeof(pendingName) - 1] = '\0';
    } else {
      pendingName[0] = '\0';
    }
    // Step 2: show type selection
    startTypeSelectForHatch();
  });
}

void VirtualPetActivity::startRenameFlow() {
  const char* currentName = PET_MANAGER.getState().petName;
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_PET_ENTER_NAME), currentName,
                                                           19, InputType::Text);
  if (!keyboard) {
    LOG_ERR("PET", "OOM: KeyboardEntryActivity");
    return;
  }
  startActivityForResult(std::move(keyboard), [this](const ActivityResult& result) {
    if (!result.isCancelled) {
      auto text = std::get<KeyboardResult>(result.data).text;
      PET_MANAGER.renamePet(text.c_str());
    }
    screenMode = ScreenMode::NORMAL;
    requestUpdate();
  });
}

void VirtualPetActivity::startTypeSelectForHatch() {
  hatchAfterTypeSelect = true;
  typeSelectIndex = 0;
  screenMode = ScreenMode::TYPE_SELECT;
  requestUpdate();
}

void VirtualPetActivity::startTypeSelectForChange() {
  hatchAfterTypeSelect = false;
  typeSelectIndex = static_cast<int>(PET_MANAGER.getState().petType);
  screenMode = ScreenMode::TYPE_SELECT;
  requestUpdate();
}

void VirtualPetActivity::confirmTypeSelect() {
  const uint8_t selectedType = static_cast<uint8_t>(typeSelectIndex);
  if (hatchAfterTypeSelect) {
    PET_MANAGER.hatchNew(pendingName, selectedType);
    pendingName[0] = '\0';
  } else {
    PET_MANAGER.changeType(selectedType);
  }
  screenMode = ScreenMode::NORMAL;
  requestUpdate();
}
