#include "PetSleepScreen.h"

#include <I18n.h>

#include <cstdio>

#include "PetEvolution.h"
#include "PetManager.h"
#include "PetSpriteRenderer.h"
#include "activities/games/PetAnimationIcons.h"
#include "activities/games/PetStatsPanel.h"
#include "fontIds.h"

namespace petsleep {
namespace {
constexpr int PET_SCALE = 5;  // 32 * 7 = 224 px
}  // namespace

bool available() {
  auto& pm = PET_MANAGER;
  pm.load();
  return pm.exists() && pm.isAlive();
}

bool render(GfxRenderer& renderer) {
  auto& pm = PET_MANAGER;
  pm.load();
  if (!pm.exists() || !pm.isAlive()) return false;
  pm.tick();  // the save may be hours old: sleep, hunger and calls follow the clock now
  const PetState& state = pm.getState();

  const int w = renderer.getScreenWidth();
  const int h = renderer.getScreenHeight();
  renderer.clearScreen();

  const char* who = state.petName[0] ? state.petName : PetEvolution::typeName(state.petType);
  const int petSize = PetSpriteRenderer::displaySize(PET_SCALE);
  const int lh = renderer.getLineHeight(UI_12_FONT_ID);
  const int sh = renderer.getLineHeight(SMALL_FONT_ID);
  // Name, sprite, status, info, message: centred as one block.
  const int blockH = lh + 16 + petSize + 12 + sh * 3 + 24;
  int y = (h - blockH) / 2;

  renderer.drawCenteredText(UI_12_FONT_ID, y, who, true, EpdFontFamily::BOLD);
  y += lh + 16;

  const int x = (w - petSize) / 2;
  if (state.stage == PetStage::EGG) {
    PetSpriteRenderer::drawEggTilted(renderer, x, y, PET_SCALE, state.petType,
                                     static_cast<uint8_t>(PetEvolution::eggCrackLevel(state)), 0);
  } else {
    const uint8_t frame = (state.lightsOff || state.isSleeping) ? 1 : 0;  // 1 = eyes closed
    PetSpriteRenderer::drawPet(renderer, x, y, state.stage, pm.getMood(), PET_SCALE, state.evolutionVariant,
                               state.petType, frame);
    if (frame) drawPetActionIcon(renderer, PetAnimIcon::SLEEP, x + petSize - 24, y + 8, 3);
  }
  y += petSize + 12;

  PetStatsPanel().renderStatusIcons(renderer, state, 30, y, w - 60);
  y += sh + 4;

  char line[96];
  snprintf(line, sizeof(line), tr(STR_PET_SLEEP_INFO), (unsigned long)pm.getDaysAlive(), (unsigned)state.currentStreak);
  renderer.drawCenteredText(SMALL_FONT_ID, y, line);
  y += sh + 24;

  // One line saying what the pet needs most, else that it is waiting.
  const char* msg = tr(STR_PET_SLEEP_WAITING);
  if (state.stage == PetStage::EGG)
    msg = tr(STR_PET_SLEEP_EGG);
  else if (state.isSick)
    msg = tr(STR_PET_SLEEP_SICK);
  else if (state.isSleeping)
    msg = tr(STR_PET_SLEEP_ASLEEP);
  else if (state.lightsOff)
    msg = tr(STR_PET_SLEEP_NAPPING);
  else if (state.hunger < 30)
    msg = tr(STR_PET_SLEEP_HUNGRY);
  else if (state.happiness < 30)
    msg = tr(STR_PET_SLEEP_BORED);
  else if (state.wasteCount > 0)
    msg = tr(STR_PET_SLEEP_DIRTY);
  else if (state.attentionCall)
    msg = tr(STR_PET_SLEEP_CALLING);
  snprintf(line, sizeof(line), msg, who);
  renderer.drawCenteredText(UI_10_FONT_ID, y, line);
  return true;
}
}  // namespace petsleep
