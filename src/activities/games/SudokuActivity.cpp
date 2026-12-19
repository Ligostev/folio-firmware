#include "SudokuActivity.h"

#include <Arduino.h>
#include <GfxRenderer.h>
#include <I18n.h>

#include <cstdlib>

#include "GameTouch.h"
#include "components/UITheme.h"
#include "fontIds.h"

// Check if placing num at (row,col) is valid in the given grid
bool SudokuActivity::isValidPlacement(const uint8_t grid[][SIZE], int row, int col, uint8_t num) const {
  for (int i = 0; i < SIZE; i++) {
    if (grid[row][i] == num) return false;
    if (grid[i][col] == num) return false;
  }
  int boxR = (row / BOX) * BOX, boxC = (col / BOX) * BOX;
  for (int r = boxR; r < boxR + BOX; r++)
    for (int c = boxC; c < boxC + BOX; c++)
      if (grid[r][c] == num) return false;
  return true;
}

// Fill `solution` with a random complete grid: a valid base pattern shuffled by
// digit, row-within-band, band, column-within-stack and stack. No recursion.
void SudokuActivity::fillGrid() {
  uint8_t digits[SIZE], rows[SIZE], cols[SIZE];
  auto shuffle = [](uint8_t* a, int n) {
    for (int i = n - 1; i > 0; i--) {
      const int j = random(0, i + 1);
      const uint8_t t = a[i];
      a[i] = a[j];
      a[j] = t;
    }
  };
  for (int i = 0; i < SIZE; i++) digits[i] = i + 1;
  shuffle(digits, SIZE);
  // rows/cols: shuffle groups of BOX, then the order inside each group
  uint8_t groups[BOX] = {0, 1, 2};
  shuffle(groups, BOX);
  for (int g = 0; g < BOX; g++) {
    uint8_t inner[BOX] = {0, 1, 2};
    shuffle(inner, BOX);
    for (int k = 0; k < BOX; k++) rows[g * BOX + k] = groups[g] * BOX + inner[k];
  }
  shuffle(groups, BOX);
  for (int g = 0; g < BOX; g++) {
    uint8_t inner[BOX] = {0, 1, 2};
    shuffle(inner, BOX);
    for (int k = 0; k < BOX; k++) cols[g * BOX + k] = groups[g] * BOX + inner[k];
  }
  for (int r = 0; r < SIZE; r++)
    for (int c = 0; c < SIZE; c++) {
      const int br = rows[r], bc = cols[c];
      solution[r][c] = digits[(BOX * (br % BOX) + br / BOX + bc) % SIZE];
    }
}

void SudokuActivity::generatePuzzle() {
  // Generate a complete valid solution
  memset(solution, 0, sizeof(solution));
  randomSeed(millis());
  fillGrid();

  // Copy solution to puzzle, then remove cells
  memcpy(puzzle, solution, sizeof(puzzle));
  memset(fixed, true, sizeof(fixed));

  int toRemove = REMOVE_COUNT[(int)difficulty];
  while (toRemove > 0) {
    int r = random(0, SIZE);
    int c = random(0, SIZE);
    if (puzzle[r][c] != 0) {
      puzzle[r][c] = 0;
      fixed[r][c] = false;
      toRemove--;
    }
  }

  cursorRow = cursorCol = 0;
  completed = false;
}

// Any full grid with no repeats is a win: puzzles with removed cells can have
// more than one solution.
bool SudokuActivity::checkCompleted() const {
  uint16_t rowSeen[SIZE] = {}, colSeen[SIZE] = {}, boxSeen[SIZE] = {};
  for (int r = 0; r < SIZE; r++)
    for (int c = 0; c < SIZE; c++) {
      const uint8_t v = puzzle[r][c];
      if (v == 0) return false;
      const uint16_t bit = 1u << v;
      const int b = (r / BOX) * BOX + c / BOX;
      if ((rowSeen[r] | colSeen[c] | boxSeen[b]) & bit) return false;
      rowSeen[r] |= bit;
      colSeen[c] |= bit;
      boxSeen[b] |= bit;
    }
  return true;
}

const char* SudokuActivity::difficultyLabel() const {
  switch (difficulty) {
    case Difficulty::EASY:
      return tr(STR_SUDOKU_EASY);
    case Difficulty::MEDIUM:
      return tr(STR_SUDOKU_MEDIUM);
    case Difficulty::HARD:
      return tr(STR_SUDOKU_HARD);
  }
  return "";
}

void SudokuActivity::onEnter() {
  Activity::onEnter();
  generatePuzzle();
  requestUpdate();
}

void SudokuActivity::layout(int& gridX, int& gridY) const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int gridSize = CELL * SIZE;
  gridX = (renderer.getScreenWidth() - gridSize) / 2;
  const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  if (mappedInput.hasTouch()) {
    gridY = contentTop;  // number pad + bar live below the grid
    return;
  }
  const int contentBot = renderer.getScreenHeight() - metrics.buttonHintsHeight - metrics.verticalSpacing;
  gridY = contentTop + (contentBot - contentTop - gridSize - 30) / 2;
}

void SudokuActivity::setCursorValue(const uint8_t v) {
  if (fixed[cursorRow][cursorCol]) return;
  puzzle[cursorRow][cursorCol] = v;
  if (v != 0 && checkCompleted()) completed = true;
  requestUpdate();
}

void SudokuActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
    return;
  }

  // Touch: tap a cell to select it, tap 1-9 / erase on the pad to fill it.
  // Bar: [difficulty → new puzzle] [new puzzle].
  if (mappedInput.hasTouch()) {
    int tx = 0, ty = 0;
    if (mappedInput.wasScreenTapped(tx, ty)) {
      const int b = gametouch::hitBar(renderer, tx, ty, 2);
      if (b == 0) {
        difficulty = (Difficulty)(((int)difficulty + 1) % DIFFICULTY_COUNT);
        generatePuzzle();
        requestUpdate();
        return;
      }
      if (b == 1) {
        generatePuzzle();
        requestUpdate();
        return;
      }
      if (!completed) {
        int gx = 0, gy = 0;
        layout(gx, gy);
        int r = 0, c = 0;
        if (gametouch::hitGrid(tx, ty, gx, gy, CELL, SIZE, SIZE, r, c)) {
          cursorRow = r;
          cursorCol = c;
          requestUpdate();
          return;
        }
        const int pt = padTop(gy);
        if (ty >= pt - 4 && ty < pt + PAD_H + 4) {
          const int keyW = gametouch::buttonWidth(renderer, PAD_KEYS);
          const int k = (tx - gametouch::BAR_SIDE + gametouch::BAR_GAP / 2) / (keyW + gametouch::BAR_GAP);
          if (k >= 0 && k < PAD_KEYS) {
            setCursorValue(k == PAD_KEYS - 1 ? 0 : (uint8_t)(k + 1));
            return;
          }
        }
      }
    }
  }

  if (completed) {
    // After winning: Confirm = new game, Left/Right = change difficulty
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      generatePuzzle();
      requestUpdate();
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Left)) {
      difficulty = (Difficulty)(((int)difficulty - 1 + DIFFICULTY_COUNT) % DIFFICULTY_COUNT);
      requestUpdate();
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Right)) {
      difficulty = (Difficulty)(((int)difficulty + 1) % DIFFICULTY_COUNT);
      requestUpdate();
    }
    return;
  }

  bool changed = false;

  // D-pad moves cursor — use direct button checks (not ButtonNavigator which
  // bundles Left with Up and Right with Down, stealing horizontal events)
  if (mappedInput.wasReleased(MappedInputManager::Button::Left)) {
    cursorCol = (cursorCol - 1 + SIZE) % SIZE;
    changed = true;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Right)) {
    cursorCol = (cursorCol + 1) % SIZE;
    changed = true;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    cursorRow = (cursorRow - 1 + SIZE) % SIZE;
    changed = true;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
    cursorRow = (cursorRow + 1) % SIZE;
    changed = true;
  }

  // Confirm = cycle number on editable cells (0→1→2→...→9→0)
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (!fixed[cursorRow][cursorCol]) {
      uint8_t v = puzzle[cursorRow][cursorCol];
      puzzle[cursorRow][cursorCol] = (v >= 9) ? 0 : v + 1;
      if (puzzle[cursorRow][cursorCol] != 0 && checkCompleted()) completed = true;
      changed = true;
    }
  }

  if (changed) requestUpdate();
}

void SudokuActivity::render(RenderLock&&) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();

  renderer.clearScreen();

  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight}, tr(STR_SUDOKU));

  const int cellSize = CELL;
  const int gridSize = cellSize * SIZE;
  int gridX = 0, gridY = 0;
  layout(gridX, gridY);
  (void)pageHeight;

  // Draw grid lines
  // Thin lines for all cells
  for (int i = 0; i <= SIZE; i++) {
    int y = gridY + i * cellSize;
    int x = gridX + i * cellSize;
    renderer.drawLine(gridX, y, gridX + gridSize, y);
    renderer.drawLine(x, gridY, x, gridY + gridSize);
  }
  // Thick lines for 3x3 boxes (draw 3px wide)
  for (int i = 0; i <= BOX; i++) {
    int bx = gridX + i * BOX * cellSize;
    int by = gridY + i * BOX * cellSize;
    for (int t = -1; t <= 1; t++) {
      renderer.drawLine(gridX, by + t, gridX + gridSize, by + t);
      renderer.drawLine(bx + t, gridY, bx + t, gridY + gridSize);
    }
  }

  // Draw numbers
  for (int r = 0; r < SIZE; r++) {
    for (int c = 0; c < SIZE; c++) {
      int cx = gridX + c * cellSize;
      int cy = gridY + r * cellSize;

      // Highlight cursor cell: rounded black fill
      bool isCursor = (r == cursorRow && c == cursorCol);
      if (isCursor) {
        renderer.fillRoundedRect(cx + 2, cy + 2, cellSize - 4, cellSize - 4, 5, Color::Black);
      }

      uint8_t val = puzzle[r][c];
      if (val == 0) continue;

      char buf[2] = {(char)('0' + val), 0};
      int tw = renderer.getTextWidth(UI_10_FONT_ID, buf);
      int th = renderer.getLineHeight(UI_10_FONT_ID);
      int tx = cx + (cellSize - tw) / 2;
      int ty = cy + (cellSize - th) / 2;

      if (isCursor) {
        // White text on black background
        renderer.drawText(UI_10_FONT_ID, tx, ty, buf, false,
                          fixed[r][c] ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
      } else {
        // Conflict highlight: temporarily clear cell to check placement validity
        bool conflict = false;
        if (showConflicts && !fixed[r][c]) {
          puzzle[r][c] = 0;
          conflict = !isValidPlacement(puzzle, r, c, val);
          puzzle[r][c] = val;
        }
        if (conflict) {
          // Underline conflicting numbers
          renderer.drawText(UI_10_FONT_ID, tx, ty, buf, true, EpdFontFamily::REGULAR);
          renderer.drawLine(tx, ty + th - 2, tx + tw, ty + th - 2);
        } else {
          renderer.drawText(UI_10_FONT_ID, tx, ty, buf, true,
                            fixed[r][c] ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
        }
      }
    }
  }

  // Status line below grid
  int statusY = gridY + gridSize + 10;
  if (completed) {
    const char* completeMsg = tr(STR_SUDOKU_COMPLETE);
    int msgW = renderer.getTextWidth(UI_10_FONT_ID, completeMsg);
    int msgH = renderer.getLineHeight(UI_10_FONT_ID);
    int cardPadX = 16, cardPadY = 5;
    int cardX = (pageWidth - msgW - cardPadX * 2) / 2;
    renderer.fillRoundedRect(cardX, statusY - cardPadY, msgW + cardPadX * 2, msgH + cardPadY * 2, 8, Color::Black);
    renderer.drawCenteredText(UI_10_FONT_ID, statusY, completeMsg, false, EpdFontFamily::BOLD);
  } else {
    // Show difficulty
    renderer.drawCenteredText(SMALL_FONT_ID, statusY, difficultyLabel());
  }

  // Button hints
  const char* btn1 = tr(STR_BACK);
  const char* btn2 = "";
  const char* btn3 = "";
  const char* btn4 = "";

  if (completed) {
    btn2 = tr(STR_NEW_GAME);
    btn4 = difficultyLabel();
  } else if (!fixed[cursorRow][cursorCol]) {
    btn2 = tr(STR_SUDOKU_NUM_HINT);
  }

  const auto labels = mappedInput.mapLabels(btn1, btn2, btn3, btn4);
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

  if (mappedInput.hasTouch()) {
    if (!completed) {
      // Number pad: 1..9 and erase. The key matching the selected cell is filled.
      const int pt = padTop(gridY);
      const int keyW = gametouch::buttonWidth(renderer, PAD_KEYS);
      const int lh = renderer.getLineHeight(UI_10_FONT_ID);
      const bool editable = !fixed[cursorRow][cursorCol];
      const uint8_t cur = puzzle[cursorRow][cursorCol];
      for (int k = 0; k < PAD_KEYS; k++) {
        const int kx = gametouch::BAR_SIDE + k * (keyW + gametouch::BAR_GAP);
        const uint8_t v = (k == PAD_KEYS - 1) ? 0 : (uint8_t)(k + 1);
        const bool on = editable && cur != 0 && cur == v;
        if (on) {
          renderer.fillRoundedRect(kx, pt, keyW, PAD_H, 6, Color::Black);
        } else {
          renderer.drawRoundedRect(kx, pt, keyW, PAD_H, editable ? 2 : 1, 6, true);
        }
        char kb[2] = {(char)(v == 0 ? 'X' : '0' + v), 0};
        const int kw = renderer.getTextWidth(UI_10_FONT_ID, kb);
        renderer.drawText(UI_10_FONT_ID, kx + (keyW - kw) / 2, pt + (PAD_H - lh) / 2, kb, !on);
      }
    }
    const char* bar[] = {difficultyLabel(), tr(STR_NEW_GAME)};
    gametouch::drawBar(renderer, bar, 2);
  }

  renderer.displayBuffer();
}
