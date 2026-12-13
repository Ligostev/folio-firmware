#include "GamesMenuActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Memory.h>

#include "CaroActivity.h"
#include "ChessActivity.h"
#include "MappedInputManager.h"
#include "MinesweeperActivity.h"
#include "SudokuActivity.h"
#include "TwentyFortyEightActivity.h"
#include "VirtualPetActivity.h"
#include "activities/ActivityManager.h"
#include "components/UITheme.h"

namespace fui = freeink::ui;

GamesMenuActivity::GamesMenuActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : UiListActivity("GamesMenu", renderer, mappedInput) {}

void GamesMenuActivity::onEnter() {
  UiListActivity::onEnter();
  const char* labels[ROW_COUNT] = {tr(STR_VIRTUAL_PET), tr(STR_2048), tr(STR_MINESWEEPER), tr(STR_SUDOKU), tr(STR_CARO), tr(STR_CHESS)};
  for (int i = 0; i < ROW_COUNT; i++) {
    rows[i] = fui::ListItem{};
    rows[i].label = labels[i];
    rows[i].actionValue = static_cast<int16_t>(i);
  }
}

const char* GamesMenuActivity::headerTitle() const { return tr(STR_GAMES); }

void GamesMenuActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  screen.setContentMarginFromScreen(fui::Insets{
      static_cast<int16_t>(safe.y + metrics.topPadding + metrics.headerHeight),
      static_cast<int16_t>(renderer.getScreenWidth() - (safe.x + safe.width)),
      static_cast<int16_t>(renderer.getScreenHeight() - (safe.y + safe.height)), static_cast<int16_t>(safe.x)});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));

  fui::ListProps props;
  props.items = rows;
  props.count = ROW_COUNT;
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  syncListViewport(screen, props);
  screen.list(props);
}

void GamesMenuActivity::activateIndex(const int index) {
  app.clearTapFlash();
  switch (index) {
    case 0:
      activityManager.pushActivity(makeUniqueNoThrow<VirtualPetActivity>(renderer, mappedInput));
      break;
    case 1:
      activityManager.pushActivity(makeUniqueNoThrow<TwentyFortyEightActivity>(renderer, mappedInput));
      break;
    case 2:
      activityManager.pushActivity(makeUniqueNoThrow<MinesweeperActivity>(renderer, mappedInput));
      break;
    case 3:
      activityManager.pushActivity(makeUniqueNoThrow<SudokuActivity>(renderer, mappedInput));
      break;
    case 4:
      activityManager.pushActivity(makeUniqueNoThrow<CaroActivity>(renderer, mappedInput));
      break;
    case 5:
      activityManager.pushActivity(makeUniqueNoThrow<ChessActivity>(renderer, mappedInput));
      break;
    default:
      break;
  }
}
