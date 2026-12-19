#include <GfxRenderer.h>
#include <I18n.h>

#include <ctime>
#include <vector>

#include "CrossPointSettings.h"
#include "GameTouch.h"
#include "VirtualPetActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "inklink/ReadingStats.h"
#include "pet/PetEvolution.h"
#include "pet/PetHall.h"
#include "pet/PetManager.h"
#include "pet/PetReadingStatsShim.h"
#include "pet/PetSpriteRenderer.h"
#include "pet/PetState.h"

// ---- Render entry point -------------------------------------------------

void VirtualPetActivity::render(RenderLock&&) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto pageWidth = renderer.getScreenWidth();

  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight}, tr(STR_VIRTUAL_PET));

  if (screenMode == ScreenMode::TYPE_SELECT) {
    renderTypeSelect();
  } else if (screenMode == ScreenMode::MORE) {
    renderMore();
  } else if (screenMode == ScreenMode::HALL) {
    renderHall();
  } else if (screenMode == ScreenMode::CUPS) {
    renderCups();
  } else if (screenMode == ScreenMode::ACHIEVE) {
    renderAchievements();
  } else if (screenMode == ScreenMode::DIARY) {
    renderDiary();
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
  renderer.drawRoundedRect(sx + 14, sy, 20, 12, 2, 4, true);  // handle
  renderer.fillRoundedRect(sx, sy + 10, 48, 36, 6, Color::Black);
  renderer.fillRect(sx + 4, sy + 24, 40, 3, false);  // strap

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
  PetSpriteRenderer::drawPet(renderer, spriteX, centerY - petSize - lh, PetStage::DEAD, PetMood::DEAD, PET_SCALE, 0,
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
  static constexpr int EGG_TILT[8] = {0, -9, 8, -6, 5, -3, 2, 0};  // roly-poly sway, indexed by wobbleStep
  static constexpr int BOB[3] = {0, 3, 0};
  if (state.stage == PetStage::EGG) {
    // drawn tilted below
  } else {
    spriteY += BOB[animFrame];
  }
  // Reaction pose while the action icon is shown: hop (play, treat), dip to the bowl (meal),
  // squint with pleasure (petting, medicine), flinch aside (scolding).
  if (react == React::HOP) spriteY -= 10;  // stays below the header line
  if (react == React::DIP) spriteY += 10;
  if (react == React::SHAKE) spriteX -= 10;

  // Egg: the sprite frame is the crack level (0..2), growing with progress
  // toward hatching (days and pages, whichever lags behind).
  uint8_t spriteFrame = animFrame;
  // Asleep or in the dark: eyes closed (the blink frame); squint as a reaction too.
  if (react == React::SQUINT || state.lightsOff || state.isSleeping) spriteFrame = 1;
  if (state.stage == PetStage::EGG) spriteFrame = static_cast<uint8_t>(eggCrackLevel());
  if (state.stage == PetStage::EGG) {
    PetSpriteRenderer::drawEggTilted(renderer, spriteX, spriteY, PET_SCALE, state.petType, spriteFrame,
                                     EGG_TILT[wobbleStep <= 7 ? wobbleStep : 0]);
    if (wobbleStep) wobbleFrameShown = true;
  } else {
    PetSpriteRenderer::drawPet(renderer, spriteX, spriteY, state.stage, mood, PET_SCALE, state.evolutionVariant,
                               state.petType, spriteFrame);
  }

  // Draw action feedback icon next to sprite (top-right)
  // The sleep icon stays up while the pet sleeps or naps in the dark.
  PetAnimIcon icon = actionIcon;
  if (icon == PetAnimIcon::NONE && state.stage != PetStage::EGG && (state.lightsOff || state.isSleeping)) {
    icon = PetAnimIcon::SLEEP;
  }
  if (icon != PetAnimIcon::NONE) {
    // Right next to the pet: the egg is narrow, the others fill the box.
    const int iconX = spriteX + (state.stage == PetStage::EGG ? petSize * 3 / 4 + 4 : petSize - 8);
    drawPetActionIcon(renderer, icon, iconX, contentTop + 12);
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
      snprintf(infoLine, sizeof(infoLine), tr(STR_PET_INFO_FMT_NAME_TYPE), state.petName,
               PetEvolution::typeName(state.petType), (unsigned long)PET_MANAGER.getDaysAlive(),
               (unsigned)state.currentStreak);
    } else {
      snprintf(infoLine, sizeof(infoLine), tr(STR_PET_INFO_FMT_NAME_TYPE), state.petName, stageName,
               (unsigned long)PET_MANAGER.getDaysAlive(), (unsigned)state.currentStreak);
    }
  } else {
    if (state.petType > 0) {
      snprintf(infoLine, sizeof(infoLine), tr(STR_PET_INFO_FMT_TYPE_STAGE), PetEvolution::typeName(state.petType),
               stageName, (unsigned long)PET_MANAGER.getDaysAlive(), (unsigned)state.currentStreak);
    } else {
      snprintf(infoLine, sizeof(infoLine), tr(STR_PET_INFO_FMT_STAGE), stageName,
               (unsigned long)PET_MANAGER.getDaysAlive(), (unsigned)state.currentStreak);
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
    snprintf(readLine, sizeof(readLine), tr(STR_PET_READ_LINE_FMT), tr(STR_STATS_TODAY), (unsigned long)mins,
             tr(STR_STATS_STREAK), (unsigned)READ_STATS.currentStreak, tr(STR_STATS_BOOKS_DONE),
             (unsigned)READ_STATS.booksFinished);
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
  // Without a recent message, show what the pet still needs to grow up.
  const int fbY = fbBottom - renderer.getLineHeight(SMALL_FONT_ID) - 2;
  if (PET_MANAGER.getLastFeedback() != nullptr) {
    renderer.drawCenteredText(SMALL_FONT_ID, fbY, PET_MANAGER.getLastFeedback());
  } else {
    char hint[96];
    growthHint(hint, sizeof(hint));
    if (hint[0]) renderer.drawCenteredText(SMALL_FONT_ID, fbY, hint);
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
      renderer.drawText(SMALL_FONT_ID, x + (bw0 - tw0) / 2,
                        y + (GRID_BTN_H - renderer.getLineHeight(SMALL_FONT_ID)) / 2, label, true);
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
  const bool onSleep = SETTINGS.sleepScreen == CrossPointSettings::PET;
  renderer.drawCenteredText(UI_12_FONT_ID, gametouch::choicesTop(renderer, MORE_COUNT) - 60, tr(STR_PET_MORE));
  const char* opts[] = {tr(STR_PET_HALL), tr(STR_PET_ACHIEVEMENTS), tr(STR_PET_DIARY),
                        state.noAging ? tr(STR_PET_NO_AGING_ON) : tr(STR_PET_NO_AGING_OFF),
                        onSleep ? tr(STR_PET_SLEEP_SCREEN_ON) : tr(STR_PET_SLEEP_SCREEN_OFF)};
  gametouch::drawChoices(renderer, opts, MORE_COUNT, -1);
  // One line per switch.
  int y = gametouch::choicesTop(renderer, MORE_COUNT) + MORE_COUNT * gametouch::CHOICE_H +
          (MORE_COUNT - 1) * gametouch::CHOICE_GAP + 24;
  renderer.drawCenteredText(SMALL_FONT_ID, y, tr(STR_PET_NO_AGING_HINT));
  y += renderer.getLineHeight(SMALL_FONT_ID) + 4;
  renderer.drawCenteredText(SMALL_FONT_ID, y, tr(STR_PET_SLEEP_SCREEN_HINT));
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
    const char* look = e.variant == 0   ? tr(STR_PET_STAGE_SCHOLAR)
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
    PetSpriteRenderer::drawPet(renderer, previewX, previewY, PetStage::COMPANION, PetMood::HAPPY, PREVIEW_SCALE,
                               /*variant=*/1, static_cast<uint8_t>(typeSelectIndex));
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

// ---- Cups mini-game --------------------------------------------------------

void VirtualPetActivity::renderCups() const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int w = renderer.getScreenWidth();
  int y = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing + 24;
  renderer.drawCenteredText(UI_12_FONT_ID, y, tr(STR_PET_CUPS_TITLE), true, EpdFontFamily::BOLD);
  y += renderer.getLineHeight(UI_12_FONT_ID) + 10;
  const char* line = cupPick < 0          ? tr(STR_PET_CUPS_PICK)
                     : cupPick == cupBall ? tr(STR_PET_CUPS_WIN)
                                          : tr(STR_PET_CUPS_MISS);
  renderer.drawCenteredText(UI_10_FONT_ID, y, line);

  // The pet sits behind the cups, playing along: drawn first so the cups cover its lower half.
  const auto& st = PET_MANAGER.getState();
  const bool picked = cupPick >= 0;
  const bool won = picked && cupPick == cupBall;
  const int petSize = PetSpriteRenderer::displaySize(3);
  const int petX = (w - petSize) / 2;
  // Sits just above the lifted cups, so a raised cup never covers it; hops on a hit.
  const int petY = cupTop() - CUP_LIFT - petSize - 4 - (won ? 12 : 0);
  if (st.stage == PetStage::EGG) {
    PetSpriteRenderer::drawEggTilted(renderer, petX, petY, 3, st.petType, 0, 0);
  } else {
    // A miss: eyes shut in disappointment (the blink frame).
    PetSpriteRenderer::drawPet(renderer, petX, petY, st.stage, PET_MANAGER.getMood(), 3, st.evolutionVariant,
                               st.petType, picked && !won ? 1 : 0);
  }
  // Its reaction, drawn like the other action icons: waiting, glad, or meh.
  drawPetActionIcon(renderer,
                    !picked ? PetAnimIcon::QUESTION
                    : won   ? PetAnimIcon::HAPPY
                            : PetAnimIcon::MEH,
                    petX + petSize - 8, petY + 12);

  const int top = cupTop();
  const int floorY = top + CUP_H;
  renderer.fillRect(cupX(0) - 20, floorY + 2, 3 * CUP_W + 2 * CUP_GAP + 40, 3);  // table
  for (int i = 0; i < 3; i++) {
    const int x = cupX(i);
    const bool revealed = cupPick >= 0 && (i == cupPick || i == cupBall);
    if (cupPick >= 0 && i == cupBall) {
      constexpr int R = 17;  // the ball, left where the cup stood
      renderer.fillRoundedRect(x + CUP_W / 2 - R, floorY - 2 * R, 2 * R, 2 * R, R, Color::Black);
    }
    const int cy = revealed ? top - CUP_LIFT : top;
    // Upside-down cup: narrow base on top, wide rim at the bottom.
    const int xs[4] = {x + 14, x + CUP_W - 14, x + CUP_W, x};
    const int ys[4] = {cy, cy, cy + CUP_H, cy + CUP_H};
    renderer.fillPolygon(xs, ys, 4, true);
    renderer.fillRect(x + 20, cy + 12, CUP_W - 40, 4, false);  // a band so it reads as a cup
  }
  if (cupsScored) {
    renderer.drawCenteredText(SMALL_FONT_ID, floorY + 24, tr(STR_PET_CUPS_ONCE_HINT));
  }
  (void)w;
  const char* bar[] = {tr(STR_PET_CUPS_AGAIN), tr(STR_PET_CUPS_BACK)};
  gametouch::drawBar(renderer, bar, 2);
}

// ---- Achievements ----------------------------------------------------------

void VirtualPetActivity::renderAchievements() const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  inklink::StatsSummary s;
  inklink::ReadingStats::get().summarize(s);
  const auto& st = PET_MANAGER.getState();
  const uint32_t mins = s.totalSecs / 60;
  struct Badge {
    const char* title;
    uint32_t have, need;
  };
  const uint32_t stage = static_cast<uint32_t>(st.stage);
  const Badge badges[] = {
      {tr(STR_ACH_MIN10), mins, 10},
      {tr(STR_ACH_HOUR1), mins, 60},
      {tr(STR_ACH_HOUR10), mins, 600},
      {tr(STR_ACH_STREAK3), s.longestStreak, 3},
      {tr(STR_ACH_STREAK7), s.longestStreak, 7},
      {tr(STR_ACH_STREAK30), s.longestStreak, 30},
      {tr(STR_ACH_BOOK1), s.booksFinished, 1},
      {tr(STR_ACH_BOOK5), s.booksFinished, 5},
      {tr(STR_ACH_HATCHED), stage >= static_cast<uint32_t>(PetStage::HATCHLING) ? 1u : 0u, 1},
      {tr(STR_ACH_GROWN), stage >= static_cast<uint32_t>(PetStage::COMPANION) ? 1u : 0u, 1},
  };
  constexpr int N = sizeof(badges) / sizeof(badges[0]);
  int got = 0;
  for (const auto& b : badges) got += b.have >= b.need ? 1 : 0;

  int y = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing + 8;
  renderer.drawCenteredText(UI_12_FONT_ID, y, tr(STR_PET_ACHIEVEMENTS), true, EpdFontFamily::BOLD);
  y += renderer.getLineHeight(UI_12_FONT_ID) + 4;
  char line[64];
  snprintf(line, sizeof(line), tr(STR_ACH_COUNT_FMT), got, N);
  renderer.drawCenteredText(SMALL_FONT_ID, y, line);
  y += renderer.getLineHeight(SMALL_FONT_ID) + 18;

  const int x = metrics.contentSidePadding + 12;
  const int right = renderer.getScreenWidth() - metrics.contentSidePadding - 12;
  const int lh = renderer.getLineHeight(UI_10_FONT_ID);
  constexpr int BOX = 26;
  for (const auto& b : badges) {
    const bool done = b.have >= b.need;
    const int by = y + (lh - BOX) / 2;
    if (done) {
      renderer.fillRoundedRect(x, by, BOX, BOX, 5, Color::Black);
      // Check mark in white.
      for (int t = 0; t < 3; t++) {
        renderer.drawLine(x + 6, by + 13 + t, x + 11, by + 18 + t, false);
        renderer.drawLine(x + 11, by + 18 + t, x + 20, by + 7 + t, false);
      }
    } else {
      renderer.drawRoundedRect(x, by, BOX, BOX, 2, 5, true);
    }
    renderer.drawText(UI_10_FONT_ID, x + BOX + 14, y, b.title, true,
                      done ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
    if (!done && b.need > 1) {
      snprintf(line, sizeof(line), "%lu / %lu", (unsigned long)b.have, (unsigned long)b.need);
      renderer.drawText(SMALL_FONT_ID, right - renderer.getTextWidth(SMALL_FONT_ID, line), y + 4, line);
    }
    y += lh + 22;
  }
}

// ---- Reading diary ---------------------------------------------------------

void VirtualPetActivity::renderDiary() const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int w = renderer.getScreenWidth();
  int y = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing + 8;
  renderer.drawCenteredText(UI_12_FONT_ID, y, tr(STR_PET_DIARY), true, EpdFontFamily::BOLD);
  y += renderer.getLineHeight(UI_12_FONT_ID) + 20;

  const time_t now = time(nullptr);
  struct tm today;
  localtime_r(&now, &today);
  if (!PET_MANAGER.isTimeValid()) {
    renderer.drawCenteredText(UI_10_FONT_ID, y + 60, tr(STR_PET_DIARY_NO_CLOCK));
    return;
  }

  inklink::StatsSummary s;
  std::vector<inklink::DayTotal> days;
  days.reserve(64);  // one block up front; the journal rarely spans more days than this
  inklink::ReadingStats::get().summarize(s, &days);

  // Last 7 days, oldest first.
  uint32_t mins[7] = {};
  int wday[7] = {};
  uint32_t maxMin = 0, total = 0;
  for (int i = 0; i < 7; i++) {
    const time_t t = now - static_cast<time_t>(6 - i) * 86400;
    struct tm d;
    localtime_r(&t, &d);
    wday[i] = d.tm_wday;
    const uint32_t key = static_cast<uint32_t>((d.tm_year + 1900) * 10000 + (d.tm_mon + 1) * 100 + d.tm_mday);
    for (const auto& dt : days) {
      if (dt.day == key) mins[i] = dt.secs / 60;
    }
    total += mins[i];
    if (mins[i] > maxMin) maxMin = mins[i];
  }
  const uint32_t scale = maxMin < 30 ? 30 : maxMin;  // a short day should not fill the chart

  char line[80];
  snprintf(line, sizeof(line), tr(STR_PET_DIARY_WEEK_FMT), (unsigned)(total / 60), (unsigned)(total % 60),
           (unsigned)(total / 7));
  renderer.drawCenteredText(SMALL_FONT_ID, y, line);
  y += renderer.getLineHeight(SMALL_FONT_ID) + 50;

  // Weekday names, Sunday first, separated by spaces.
  char names[64];
  snprintf(names, sizeof(names), "%s", tr(STR_PET_WEEKDAYS));
  const char* wd[7] = {};
  {
    int k = 0;
    char* p = names;
    while (k < 7 && *p) {
      wd[k++] = p;
      while (*p && *p != ' ') p++;
      if (*p) *p++ = '\0';
    }
  }

  constexpr int CHART_H = 300;
  const int barW = 40;
  const int step = (w - 2 * 40) / 7;
  const int baseY = y + CHART_H;
  renderer.fillRect(30, baseY, w - 60, 2);
  const int sh = renderer.getLineHeight(SMALL_FONT_ID);
  for (int i = 0; i < 7; i++) {
    const int cx = 40 + i * step + step / 2;
    const int h = static_cast<int>(mins[i] * CHART_H / scale);
    if (h > 0) renderer.fillRect(cx - barW / 2, baseY - h, barW, h);
    snprintf(line, sizeof(line), "%u", (unsigned)mins[i]);
    renderer.drawText(SMALL_FONT_ID, cx - renderer.getTextWidth(SMALL_FONT_ID, line) / 2, baseY - h - sh - 2, line);
    const char* name = wd[wday[i]] ? wd[wday[i]] : "";
    const bool isToday = i == 6;
    renderer.drawText(
        UI_10_FONT_ID,
        cx - renderer.getTextWidth(UI_10_FONT_ID, name, isToday ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR) / 2,
        baseY + 8, name, true, isToday ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
  }
  renderer.drawCenteredText(SMALL_FONT_ID, baseY + 8 + renderer.getLineHeight(UI_10_FONT_ID) + 16,
                            tr(STR_PET_DIARY_UNIT));
}
