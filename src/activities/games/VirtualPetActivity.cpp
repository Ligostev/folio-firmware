#include "VirtualPetActivity.h"

#include <Arduino.h>
#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <I18n.h>

#include <cstring>

#include "components/UITheme.h"

#include "activities/util/KeyboardEntryActivity.h"
#include "pet/PetManager.h"
#include "pet/PetState.h"
#include "pet/PetReadingStatsShim.h"
#include "GameTouch.h"
#include "pet/PetSpriteRenderer.h"
#include "pet/PetEvolution.h"

// ---- Lifecycle ----------------------------------------------------------

void VirtualPetActivity::onEnter() {
  Activity::onEnter();
  PET_MANAGER.load();
  PET_MANAGER.syncFromReadingStats();
  PET_MANAGER.tick();
  PET_MANAGER.save();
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
    const int i = gametouch::hitChoices(renderer, tx, ty, 2);
    if (i == 0) {
      screenMode = ScreenMode::HALL;
      requestUpdate();
    } else if (i == 1) {
      PET_MANAGER.setNoAging(!PET_MANAGER.getState().noAging);
      requestUpdate();
    }
    return true;
  }
  if (screenMode == ScreenMode::HALL) return true;  // read-only list; Back leaves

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
    if (!actionMenu.isActionAvailable(static_cast<PetAction>(idx), PET_MANAGER.getState())) return true;
    actionMenu.select(idx);
    executeSelectedAction();
    requestUpdate();
  }
  return true;
}

void VirtualPetActivity::loop() {
  if (secondPassPending) {
    secondPassPending = false;
    requestUpdate();  // pass 2 of a pet switch: draw the new pet
  }
  if (handleTouch()) {
    updateAnimation();
    return;
  }
  if (screenMode == ScreenMode::MORE || screenMode == ScreenMode::HALL) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      // Hall opened from "More" goes back there; otherwise to the pet.
      const bool fromMore = screenMode == ScreenMode::HALL && PET_MANAGER.exists() && PET_MANAGER.isAlive();
      screenMode = fromMore ? ScreenMode::MORE : ScreenMode::NORMAL;
      requestUpdate();
    }
    return;
  }
  // Type selection mode: handle Up/Down/Confirm/Back inline
  if (screenMode == ScreenMode::TYPE_SELECT) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      screenMode = ScreenMode::NORMAL;
      requestUpdate();
      return;
    }
    buttonNavigator.onPrevious([this] {
      typeSelectIndex = (typeSelectIndex > 0) ? typeSelectIndex - 1 : PetTypeNames::COUNT - 1;
      clearPreviewFirst = true;
      requestUpdate();
    });
    buttonNavigator.onNext([this] {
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
  buttonNavigator.onPrevious([&] {
    actionMenu.moveUp();
    changed = true;
  });
  buttonNavigator.onNext([&] {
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
  switch (action) {
    case PetAction::FEED_MEAL:     PET_MANAGER.feedMeal();      triggerActionIcon(PetAnimIcon::FOOD);     break;
    case PetAction::FEED_SNACK:    PET_MANAGER.feedSnack();     triggerActionIcon(PetAnimIcon::SNACK);    break;
    case PetAction::MEDICINE:      PET_MANAGER.giveMedicine();  triggerActionIcon(PetAnimIcon::MEDICINE); break;
    case PetAction::EXERCISE:      PET_MANAGER.exercise();      triggerActionIcon(PetAnimIcon::EXERCISE); break;
    case PetAction::CLEAN:         PET_MANAGER.cleanBathroom(); triggerActionIcon(PetAnimIcon::CLEAN);    break;
    case PetAction::SCOLD:         PET_MANAGER.disciplinePet(); triggerActionIcon(PetAnimIcon::SCOLD);    break;
    case PetAction::IGNORE_CRY:    PET_MANAGER.ignoreCry();     break;
    case PetAction::TOGGLE_LIGHTS: PET_MANAGER.toggleLights();  triggerActionIcon(PetAnimIcon::SLEEP);    break;
    case PetAction::PET_PET:
      PET_MANAGER.pet();
      triggerActionIcon(PetAnimIcon::HEART);
      // Don't restart a rock that is already running (rapid pats).
      if (PET_MANAGER.getState().stage == PetStage::EGG && wobbleStep == 0) startWobble();
      break;
    case PetAction::RENAME:        startRenameFlow();           return;
    case PetAction::CHANGE_TYPE:   startTypeSelectForChange();  return;
    default: break;
  }
}

// ---- Animation helpers (render methods in VirtualPetActivityRender.cpp) ----

void VirtualPetActivity::updateAnimation() {
  const unsigned long now = millis();

  // Action icon expiry
  if (actionIcon != PetAnimIcon::NONE && now >= actionIconEndMs) {
    actionIcon = PetAnimIcon::NONE;
    requestUpdate();
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Up) ||
      mappedInput.wasReleased(MappedInputManager::Button::Down) ||
      mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    lastInputMs = now;
  }
  const bool idle = now - lastInputMs >= IDLE_ANIM_TIMEOUT_MS;

  const bool isEgg = PET_MANAGER.exists() && PET_MANAGER.getState().stage == PetStage::EGG &&
                     screenMode == ScreenMode::NORMAL;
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

int VirtualPetActivity::eggCrackLevel() const {
  const auto& state = PET_MANAGER.getState();
  const auto& req = PetConfig::EVOLUTION[0];
  const uint32_t pDays = req.minDays ? (uint32_t)state.daysAtStage * 100u / req.minDays : 100u;
  const uint32_t pPages = req.minPages ? (uint32_t)state.totalPagesRead * 100u / req.minPages : 100u;
  const uint32_t p = pDays < pPages ? pDays : pPages;
  return p >= 67 ? 2 : (p >= 34 ? 1 : 0);
}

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

bool VirtualPetActivity::animActive() const {
  return actionIcon != PetAnimIcon::NONE;
}

// ---- Hatch / rename / type-change flow ------------------------------------

void VirtualPetActivity::startHatchFlow() {
  // Step 1: ask for a name via keyboard
  const char* currentName = PET_MANAGER.exists() ? PET_MANAGER.getState().petName : "";
  startActivityForResult(
      std::make_unique<KeyboardEntryActivity>(renderer, mappedInput,
                                              tr(STR_PET_ENTER_NAME), currentName, 19, InputType::Text),
      [this](const ActivityResult& result) {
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
  startActivityForResult(
      std::make_unique<KeyboardEntryActivity>(renderer, mappedInput,
                                              tr(STR_PET_ENTER_NAME), currentName, 19, InputType::Text),
      [this](const ActivityResult& result) {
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
