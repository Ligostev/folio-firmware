#pragma once

#include "activities/UiListActivity.h"

// "Игры" — list of the games ported from CrossPet (2048, Minesweeper, Sudoku,
// Caro, Chess). Opened from the Folio menu.
class GamesMenuActivity final : public UiListActivity {
 public:
  GamesMenuActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;

 private:
  static constexpr int ROW_COUNT = 5;
  freeink::ui::ListItem rows[ROW_COUNT]{};

  int listCount() const override { return ROW_COUNT; }
  const char* headerTitle() const override;
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
};
