#include "VirtualPetActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include "components/UITheme.h"
#include "fontIds.h"
#include "GameTouch.h"
#include "pet/PetHall.h"
#include "pet/PetReadingStatsShim.h"
#include "pet/PetEvolution.h"
#include "pet/PetManager.h"
#include "pet/PetSpriteRenderer.h"
#include "pet/PetState.h"

// ---- Render entry point -------------------------------------------------

void VirtualPetActivity::render(RenderLock&&) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto pageWidth = renderer.getScreenWidth();

  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight},
                 tr(STR_VIRTUAL_PET));

  if (screenMode == ScreenMode::TYPE_SELECT) {
    renderTypeSelect();
  } else if (screenMode == ScreenMode::MORE) {
    renderMore();
  } else if (screenMode == ScreenMode::HALL) {
    renderHall();
  } else if (!PET_MANAGER.exists()) {
    renderNoPet();
  } else if (!PET_MANAGER.isAlive()) {
    renderDead();
  } else {
    renderAlive();
  }

  renderer.displayBuffer();
}

// ---- Sub-renderers ------------------------------------------------------

void VirtualPetActivity::renderNoPet() const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto pageHeight = renderer.getScreenHeight();
  const int lh = renderer.getLineHeight(UI_10_FONT_ID);
  const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int centerY = contentTop + (pageHeight - contentTop - metrics.buttonHintsHeight) / 2;

  renderer.drawCenteredText(UI_10_FONT_ID, centerY - lh, tr(STR_PET_NO_PET));
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_PET_HATCH_EGG), "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  if (mappedInput.hasTouch()) {
    const char* bar[] = {tr(STR_PET_HATCH_EGG), tr(STR_PET_HALL)};
    gametouch::drawBar(renderer, bar, 2);
  }
}

void VirtualPetActivity::renderRetired() const {
  const auto& state = PET_MANAGER.getState();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int pageWidth = renderer.getScreenWidth();
  const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing + 20;

  // The grown-up pet with a little suitcase, ready to go.
  constexpr int PET_SCALE = 3;
  const int petSize = PetSpriteRenderer::displaySize(PET_SCALE);
  const int spriteX = (pageWidth - petSize) / 2 - 24;
  PetSpriteRenderer::drawPet(renderer, spriteX, contentTop, PetStage::COMPANION, PetMood::HAPPY, PET_SCALE,
                              state.evolutionVariant, state.petType, 0);
  const int sx = spriteX + petSize + 6, sy = contentTop + petSize - 46;
  renderer.drawRoundedRect(sx + 14, sy, 20, 12, 2, 4, true);   // handle
  renderer.fillRoundedRect(sx, sy + 10, 48, 36, 6, Color::Black);
  renderer.fillRect(sx + 4, sy + 24, 40, 3, false);            // strap

  int y = contentTop + petSize + 28;
  const int lh = renderer.getLineHeight(UI_12_FONT_ID);
  char line[96];
  const char* name = state.petName[0] ? state.petName : tr(STR_VIRTUAL_PET);
  snprintf(line, sizeof(line), tr(STR_PET_RETIRED_TITLE_FMT), name);
  renderer.drawCenteredText(UI_12_FONT_ID, y, line, true, EpdFontFamily::BOLD);
  y += lh + 6;
  renderer.drawCenteredText(UI_10_FONT_ID, y, tr(STR_PET_RETIRED_TEXT));
  y += renderer.getLineHeight(UI_10_FONT_ID) + 24;

  const char* look = state.evolutionVariant == 0   ? tr(STR_PET_STAGE_SCHOLAR)
                     : state.evolutionVariant == 2 ? tr(STR_PET_STAGE_WILD_COMPANION)
                                                   : tr(STR_PET_STAGE_COMPANION);
  snprintf(line, sizeof(line), tr(STR_PET_RETIRED_STATS_FMT), (unsigned)state.totalAge, look,
           (unsigned)state.booksFinished);
  renderer.drawCenteredText(SMALL_FONT_ID, y, line);

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_PET_HATCH_NEW), "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  if (mappedInput.hasTouch()) {
    const char* bar[] = {tr(STR_PET_HATCH_NEW), tr(STR_PET_HALL)};
    gametouch::drawBar(renderer, bar, 2);
  }
}

void VirtualPetActivity::renderDead() const {
  if (PET_MANAGER.getState().retired) {
    renderRetired();
    return;
  }
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto pageHeight = renderer.getScreenHeight();
  const int lh = renderer.getLineHeight(UI_10_FONT_ID);
  const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int centerY = contentTop + (pageHeight - contentTop - metrics.buttonHintsHeight) / 2;

  constexpr int PET_SCALE = 3;
  const int petSize = PetSpriteRenderer::displaySize(PET_SCALE);
  const int spriteX = (renderer.getScreenWidth() - petSize) / 2;
  PetSpriteRenderer::drawPet(renderer, spriteX, centerY - petSize - lh,
                              PetStage::DEAD, PetMood::DEAD, PET_SCALE, 0,
                              PET_MANAGER.getState().petType);
  renderer.drawCenteredText(UI_10_FONT_ID, centerY, tr(STR_PET_DEAD_MESSAGE));
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_PET_HATCH_NEW), "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  if (mappedInput.hasTouch()) {
    const char* bar[] = {tr(STR_PET_HATCH_NEW), tr(STR_PET_HALL)};
    gametouch::drawBar(renderer, bar, 2);
  }
}

void VirtualPetActivity::renderAlive() const {
  const auto& state = PET_MANAGER.getState();
  const auto mood = PET_MANAGER.getMood();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int pageWidth = renderer.getScreenWidth();
  const int pageHeight = renderer.getScreenHeight();
  const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int contentBottom = pageHeight - metrics.buttonHintsHeight - metrics.verticalSpacing;

  // --- Pet sprite (144x144) centered at top, with idle animation offset ---
  constexpr int PET_SCALE = 3;
  const int petSize = PetSpriteRenderer::displaySize(PET_SCALE);
  int spriteX = (pageWidth - petSize) / 2;
  int spriteY = contentTop;

  // Idle animation: 3-frame cycle (0→1→2→0)
  // Egg wobbles left/center/right; living pets bob up/down/up
  static const int EGG_TILT[8] = {0, -9, 8, -6, 5, -3, 2, 0};  // roly-poly sway, indexed by wobbleStep
  static const int BOB[3] = {0, 3, 0};
  if (state.stage == PetStage::EGG) {
    // drawn tilted below
  } else {
    spriteY += BOB[animFrame];
  }

  // Egg: the sprite frame is the crack level (0..2), growing with progress
  // toward hatching (days and pages, whichever lags behind).
  uint8_t spriteFrame = animFrame;
  if (state.stage == PetStage::EGG) spriteFrame = static_cast<uint8_t>(eggCrackLevel());
  if (state.stage == PetStage::EGG) {
    PetSpriteRenderer::drawEggTilted(renderer, spriteX, spriteY, PET_SCALE, state.petType, spriteFrame,
                                     EGG_TILT[wobbleStep <= 7 ? wobbleStep : 0]);
    if (wobbleStep) wobbleFrameShown = true;
  } else {
    PetSpriteRenderer::drawPet(renderer, spriteX, spriteY, state.stage, mood, PET_SCALE,
                                state.evolutionVariant, state.petType, spriteFrame);
  }

  // Draw action feedback icon next to sprite (top-right)
  if (actionIcon != PetAnimIcon::NONE) {
    // Right next to the pet: the egg is narrow, the others fill the box.
    const int iconX = spriteX + (state.stage == PetStage::EGG ? petSize * 3 / 4 + 4 : petSize - 8);
    drawPetActionIcon(renderer, actionIcon, iconX, contentTop + 12);
  }

  // --- Status icons row below sprite ---
  const int iconsY = contentTop + petSize + 4;
  const int sideMargin = 30;
  statsPanel.renderStatusIcons(renderer, state, sideMargin, iconsY, pageWidth - sideMargin * 2);

  // --- Name | Stage | Day | Streak info line ---
  const int infoY = iconsY + renderer.getLineHeight(SMALL_FONT_ID) + 4;
  const char* stageName = PetEvolution::variantStageName(state.stage, state.evolutionVariant);
  char infoLine[80];
  if (state.petName[0]) {
    if (state.petType > 0) {
      snprintf(infoLine, sizeof(infoLine), tr(STR_PET_INFO_FMT_NAME_TYPE),
               state.petName, PetEvolution::typeName(state.petType),
               (unsigned long)PET_MANAGER.getDaysAlive(), (unsigned)state.currentStreak);
    } else {
      snprintf(infoLine, sizeof(infoLine), tr(STR_PET_INFO_FMT_NAME_TYPE),
               state.petName, stageName,
               (unsigned long)PET_MANAGER.getDaysAlive(), (unsigned)state.currentStreak);
    }
  } else {
    if (state.petType > 0) {
      snprintf(infoLine, sizeof(infoLine), tr(STR_PET_INFO_FMT_TYPE_STAGE),
               PetEvolution::typeName(state.petType), stageName,
               (unsigned long)PET_MANAGER.getDaysAlive(), (unsigned)state.currentStreak);
    } else {
      snprintf(infoLine, sizeof(infoLine), tr(STR_PET_INFO_FMT_STAGE),
               stageName, (unsigned long)PET_MANAGER.getDaysAlive(), (unsigned)state.currentStreak);
    }
  }
  renderer.drawCenteredText(SMALL_FONT_ID, infoY, infoLine);

  // --- Stat bars ---
  const int statsY = infoY + renderer.getLineHeight(SMALL_FONT_ID) + metrics.verticalSpacing;
  const int barW = pageWidth - sideMargin * 2;
  statsPanel.renderStats(renderer, state, sideMargin, statsY, barW);

  // --- Reading stats compact row ---
  const int barSpacing = renderer.getLineHeight(SMALL_FONT_ID) + 10;
  int readY = statsY + barSpacing * 7 + 4;
  {
    renderer.fillRect(sideMargin + 20, readY, barW - 40, 1);
    readY += 6;
    uint32_t mins = READ_STATS.todayReadSeconds / 60;
    char readLine[80];
    snprintf(readLine, sizeof(readLine), tr(STR_PET_READ_LINE_FMT),
             tr(STR_STATS_TODAY), (unsigned long)mins,
             tr(STR_STATS_STREAK), (unsigned)READ_STATS.currentStreak,
             tr(STR_STATS_BOOKS_DONE), (unsigned)READ_STATS.booksFinished);
    renderer.drawCenteredText(SMALL_FONT_ID, readY, readLine);
    readY += renderer.getLineHeight(SMALL_FONT_ID) + metrics.verticalSpacing;
  }

  // --- Action menu fills remaining space ---
  const int menuY = readY;
  int fbBottom = contentBottom;
  if (mappedInput.hasTouch()) {
    // Feedback line first, then the button grid at the bottom of the screen.
    const int gridH = gridRows() * GRID_BTN_H + (gridRows() - 1) * GRID_GAP;
    const int gridTop = pageHeight - gametouch::BAR_BOTTOM_MARGIN - gridH;
    renderActionGrid(gridTop);
    fbBottom = gridTop - 4;
  } else {
    touchGridTop = -1;
    const int menuH = contentBottom - menuY;
    actionMenu.render(renderer, state, sideMargin, menuY, barW, menuH);
  }

  // --- Feedback text above button hints ---
  if (PET_MANAGER.getLastFeedback() != nullptr) {
    const int fbY = fbBottom - renderer.getLineHeight(SMALL_FONT_ID) - 2;
    renderer.drawCenteredText(SMALL_FONT_ID, fbY, PET_MANAGER.getLastFeedback());
  }

  // --- Button hints ---
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
}

void VirtualPetActivity::renderActionGrid(const int top) const {
  // 12th cell: "More" (hall of fame, no-aging switch).
  {
    const int i = PetActionMenu::count();
    const int bw0 = gametouch::buttonWidth(renderer, GRID_COLS);
    const int x = gametouch::BAR_SIDE + (i % GRID_COLS) * (bw0 + gametouch::BAR_GAP);
    const int y = top + (i / GRID_COLS) * (GRID_BTN_H + GRID_GAP);
    if (i < GRID_COLS * gridRows()) {
      renderer.drawRoundedRect(x, y, bw0, GRID_BTN_H, 2, 8, true);
      const char* label = tr(STR_PET_MORE);
      const int tw0 = renderer.getTextWidth(SMALL_FONT_ID, label);
      renderer.drawText(SMALL_FONT_ID, x + (bw0 - tw0) / 2, y + (GRID_BTN_H - renderer.getLineHeight(SMALL_FONT_ID)) / 2,
                        label, true);
    }
  }
  touchGridTop = top;
  const auto& state = PET_MANAGER.getState();
  const int bw = gametouch::buttonWidth(renderer, GRID_COLS);
  const int lh = renderer.getLineHeight(SMALL_FONT_ID);
  for (int i = 0; i < PetActionMenu::count(); i++) {
    const int x = gametouch::BAR_SIDE + (i % GRID_COLS) * (bw + gametouch::BAR_GAP);
    const int y = top + (i / GRID_COLS) * (GRID_BTN_H + GRID_GAP);
    const auto action = static_cast<PetAction>(i);
    const bool avail = actionMenu.isActionAvailable(action, state);
    if (!avail) {
      // Unavailable: grey (dithered) fill and crossed out corner to corner.
      renderer.fillRoundedRect(x, y, bw, GRID_BTN_H, 8, Color::LightGray);
      renderer.drawLine(x + 6, y + 6, x + bw - 7, y + GRID_BTN_H - 7);
      renderer.drawLine(x + bw - 7, y + 6, x + 6, y + GRID_BTN_H - 7);
    }
    renderer.drawRoundedRect(x, y, bw, GRID_BTN_H, avail ? 2 : 1, 8, true);
    const char* label = PetActionMenu::actionLabel(action);
    const int tw = renderer.getTextWidth(SMALL_FONT_ID, label);
    const int tx = x + (bw - tw) / 2;
    renderer.drawText(SMALL_FONT_ID, tx < x + 3 ? x + 3 : tx, y + (GRID_BTN_H - lh) / 2, label, true);

  }
}

void VirtualPetActivity::renderMore() const {
  const auto& state = PET_MANAGER.getState();
  renderer.drawCenteredText(UI_12_FONT_ID, gametouch::choicesTop(renderer, 2) - 60, tr(STR_PET_MORE));
  const char* opts[] = {tr(STR_PET_HALL), state.noAging ? tr(STR_PET_NO_AGING_ON) : tr(STR_PET_NO_AGING_OFF)};
  gametouch::drawChoices(renderer, opts, 2, state.noAging ? 1 : -1);
  // One line explaining the switch.
  const int y = gametouch::choicesTop(renderer, 2) + 2 * gametouch::CHOICE_H + gametouch::CHOICE_GAP + 24;
  renderer.drawCenteredText(SMALL_FONT_ID, y, tr(STR_PET_NO_AGING_HINT));
}

void VirtualPetActivity::renderHall() const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  int y = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing + 8;
  renderer.drawCenteredText(UI_12_FONT_ID, y, tr(STR_PET_HALL), true, EpdFontFamily::BOLD);
  y += renderer.getLineHeight(UI_12_FONT_ID) + 16;

  PetHall::Entry entries[PetHall::MAX_ENTRIES];
  const int n = PetHall::load(entries, PetHall::MAX_ENTRIES);
  if (n == 0) {
    renderer.drawCenteredText(UI_10_FONT_ID, y + 40, tr(STR_PET_HALL_EMPTY));
    return;
  }
  const int x = metrics.contentSidePadding + 8;
  const int lh = renderer.getLineHeight(UI_10_FONT_ID);
  const int sh = renderer.getLineHeight(SMALL_FONT_ID);
  for (int i = 0; i < n; i++) {
    const auto& e = entries[i];
    const char* look = e.variant == 0 ? tr(STR_PET_STAGE_SCHOLAR)
                       : e.variant == 2 ? tr(STR_PET_STAGE_WILD_COMPANION)
                                        : tr(STR_PET_STAGE_COMPANION);
    char l1[64], l2[80];
    snprintf(l1, sizeof(l1), "%s (%s)", e.name[0] ? e.name : tr(STR_VIRTUAL_PET), PetEvolution::typeName(e.type));
    snprintf(l2, sizeof(l2), tr(STR_PET_RETIRED_STATS_FMT), (unsigned)e.ageDays, look, (unsigned)e.books);
    renderer.drawText(UI_10_FONT_ID, x, y, l1, true, EpdFontFamily::BOLD);
    renderer.drawText(SMALL_FONT_ID, x, y + lh + 2, l2, true);
    y += lh + sh + 14;
    if (y > renderer.getScreenHeight() - 40) break;
  }
}

// ---- Type selection screen -----------------------------------------------

void VirtualPetActivity::renderTypeSelect() const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int pageWidth = renderer.getScreenWidth();
  const int pageHeight = renderer.getScreenHeight();
  const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;

  renderer.drawCenteredText(SMALL_FONT_ID, contentTop, tr(STR_PET_SELECT_TYPE));

  const int lh = renderer.getLineHeight(UI_10_FONT_ID);
  const int rowH = lh + 8;
  const int listTop = contentTop + renderer.getLineHeight(SMALL_FONT_ID) + metrics.verticalSpacing;

  // Layout: left = sprite preview, right = type list
  constexpr int PREVIEW_SCALE = 3;
  const int previewSize = PetSpriteRenderer::displaySize(PREVIEW_SCALE);  // 160px
  const int previewX = metrics.contentSidePadding;
  const int previewY = listTop + 8;

  // Draw preview sprite of selected type at COMPANION stage (most recognizable)
  if (clearPreviewFirst) {
    // Pass 1 of a pet switch: everything but the pet (wipes the old one with a
    // quick refresh); the loop then asks for pass 2 with the new pet. Two
    // calm fast refreshes instead of a flashing half refresh.
    clearPreviewFirst = false;
    secondPassPending = true;
  } else {
  PetSpriteRenderer::drawPet(renderer, previewX, previewY, PetStage::COMPANION, PetMood::HAPPY,
                                PREVIEW_SCALE, /*variant=*/1, static_cast<uint8_t>(typeSelectIndex));
  }

  // Draw selected type name below preview
  const char* selectedName = PetEvolution::typeName(typeSelectIndex);
  const int nameY = previewY + previewSize + 8;
  const int nameCenterX = previewX + previewSize / 2;
  int tw = renderer.getTextWidth(UI_10_FONT_ID, selectedName);
  renderer.drawText(UI_10_FONT_ID, nameCenterX - tw / 2, nameY, selectedName, false, EpdFontFamily::BOLD);

  // Type list on the right side
  const int listX = previewX + previewSize + 20;
  const int listW = pageWidth - listX - metrics.contentSidePadding;

  for (int i = 0; i < static_cast<int>(PetTypeNames::COUNT); i++) {
    const int rowY = listTop + i * rowH;
    if (rowY + rowH > pageHeight - metrics.buttonHintsHeight) break;

    const bool selected = (i == typeSelectIndex);
    if (selected) {
      renderer.fillRect(listX - 4, rowY - 2, listW + 8, rowH, true);
      renderer.drawText(UI_10_FONT_ID, listX, rowY, PetEvolution::typeName(i), /*black=*/false);
    } else {
      renderer.drawText(UI_10_FONT_ID, listX, rowY, PetEvolution::typeName(i));
    }
  }

  typeListTop = listTop - 2;
  typeRowH = rowH;
  typeListX = listX;

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  if (mappedInput.hasTouch()) {
    const char* bar[] = {tr(STR_SELECT)};
    gametouch::drawBar(renderer, bar, 1);
  }
}
