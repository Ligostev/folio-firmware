#include "PetStatsPanel.h"

#include <I18n.h>

#include <cstring>

#include "fontIds.h"

// ---- Status icons -------------------------------------------------------

void PetStatsPanel::renderStatusIcons(GfxRenderer& renderer, const PetState& state, int x, int y, int w) const {
  // One centered status line in words (the old ASCII symbols like "<3"
  // were unreadable): e.g. "Спит  |  Грязно".
  const char* parts[5];
  int n = 0;
  if (state.stage == PetStage::EGG) {
    // Time left to hatch: whole days at this stage + reading (90 s = 1 page).
    const auto& req = PetConfig::EVOLUTION[0];
    const uint32_t needH = static_cast<uint32_t>(req.minDays) * 24u;
    const uint32_t haveH = static_cast<uint32_t>(state.daysAtStage) * 24u + state.hoursIntoDay;
    const uint32_t hoursLeft = haveH >= needH ? 0 : needH - haveH;
    const uint32_t pagesLeft = state.totalPagesRead >= req.minPages ? 0 : req.minPages - state.totalPagesRead;
    const uint32_t minLeft = (pagesLeft * 90u + 59u) / 60u;
    char buf[96];
    const char* egg = buf;
    if (hoursLeft && minLeft) {
      snprintf(buf, sizeof(buf), tr(STR_PET_HATCH_BOTH_FMT), (unsigned)hoursLeft, (unsigned)minLeft);
    } else if (hoursLeft) {
      snprintf(buf, sizeof(buf), tr(STR_PET_HATCH_HOURS_FMT), (unsigned)hoursLeft);
    } else if (minLeft) {
      snprintf(buf, sizeof(buf), tr(STR_PET_HATCH_READ_FMT), (unsigned)minLeft);
    } else {
      egg = tr(STR_PET_HATCH_SOON);
    }
    const int tw = renderer.getTextWidth(SMALL_FONT_ID, egg);
    renderer.drawText(SMALL_FONT_ID, x + (w - tw) / 2, y, egg, true, EpdFontFamily::BOLD);
    return;
  }
  if (state.isSleeping) parts[n++] = tr(STR_PET_ST_SLEEP);
  if (state.isSick) parts[n++] = tr(STR_PET_ST_SICK);
  if (state.wasteCount > 0) parts[n++] = tr(STR_PET_ST_DIRTY);
  if (state.attentionCall && !state.isSleeping) {
    parts[n++] = tr(STR_PET_ST_CALL);
    // A real call shows what it wants; a whim (all fine) is left for the player to judge.
    if (state.currentNeed == PetNeed::HUNGRY)
      parts[n++] = tr(STR_PET_ST_HUNGRY);
    else if (state.currentNeed == PetNeed::BORED)
      parts[n++] = tr(STR_PET_ST_BORED);
  }
  if (n == 0 && state.hunger > 70 && state.happiness > 70) parts[n++] = tr(STR_PET_ST_HAPPY);
  if (n == 0) return;
  char line[96];
  line[0] = '\0';
  for (int i = 0; i < n; i++) {
    if (i) strncat(line, "  |  ", sizeof(line) - strlen(line) - 1);
    strncat(line, parts[i], sizeof(line) - strlen(line) - 1);
  }
  const int tw = renderer.getTextWidth(SMALL_FONT_ID, line);
  renderer.drawText(SMALL_FONT_ID, x + (w - tw) / 2, y, line, true, EpdFontFamily::BOLD);
}

// ---- Stat bars ----------------------------------------------------------

void PetStatsPanel::drawStatBar(GfxRenderer& renderer, int x, int y, int barW, const char* label, uint8_t value) const {
  constexpr int BAR_H = 10;
  const int lh = renderer.getLineHeight(SMALL_FONT_ID);
  const int lblW = renderer.getTextWidth(SMALL_FONT_ID, label);

  renderer.drawText(SMALL_FONT_ID, x, y, label);

  const int bx = x + lblW + 6;
  const int actualW = barW - lblW - 6;
  const int barY = y + (lh - BAR_H) / 2;
  renderer.drawRect(bx, barY, actualW, BAR_H);

  if (value > 0) {
    const int fillW = (actualW - 2) * value / 100;
    if (fillW > 0) renderer.fillRect(bx + 1, barY + 1, fillW, BAR_H - 2);
  }
}

void PetStatsPanel::renderStats(GfxRenderer& renderer, const PetState& state, int x, int y, int w) const {
  const int barSpacing = renderer.getLineHeight(SMALL_FONT_ID) + 10;

  drawStatBar(renderer, x, y, w, tr(STR_PET_HUNGER), state.hunger);
  drawStatBar(renderer, x, y + barSpacing, w, tr(STR_PET_STAT_HAPPY), state.happiness);
  drawStatBar(renderer, x, y + barSpacing * 2, w, tr(STR_PET_HEALTH), state.health);
  drawStatBar(renderer, x, y + barSpacing * 3, w, tr(STR_PET_WEIGHT), state.weight);
  drawStatBar(renderer, x, y + barSpacing * 4, w, tr(STR_PET_DISCIPLINE), state.discipline);

  // Reading progress bar: pages accumulated toward next meal (0-PAGES_PER_MEAL)
  const uint8_t readPct = static_cast<uint8_t>(state.pageAccumulator * 100u / PetConfig::PAGES_PER_MEAL);
  drawStatBar(renderer, x, y + barSpacing * 5, w, tr(STR_PET_STAT_READING), readPct);

  // Care mistakes counter below bars
  char mistakesBuf[24];
  snprintf(mistakesBuf, sizeof(mistakesBuf), tr(STR_PET_MISTAKES_FORMAT), state.careMistakes);
  renderer.drawText(SMALL_FONT_ID, x, y + barSpacing * 6, mistakesBuf);
}
