#include "ChessActivity.h"

#include <Arduino.h>
#include <GfxRenderer.h>
#include <I18n.h>

#include <cstdlib>
#include <cstring>

#include "ChessPieceSprites.h"
#include "GameTouch.h"
#include "components/UITheme.h"
#include "fontIds.h"

// Check if path is clear for sliding pieces (bishop, rook, queen)
bool ChessActivity::isValidSlidingMove(int fromR, int fromC, int toR, int toC, int dr, int dc) const {
  int r = fromR + dr, c = fromC + dc;
  while (r != toR || c != toC) {
    if (!inBounds(r, c)) return false;
    if (board[r][c] != EMPTY) return false;
    r += dr;
    c += dc;
  }
  return true;
}

bool ChessActivity::isValidMove(int fromR, int fromC, int toR, int toC) const {
  if (!inBounds(toR, toC)) return false;
  if (fromR == toR && fromC == toC) return false;

  int8_t piece = board[fromR][fromC];
  int8_t target = board[toR][toC];
  if (piece == EMPTY) return false;

  // Can't capture own piece
  bool pieceIsWhite = isWhite(piece);
  if (target != EMPTY && isWhite(target) == pieceIsWhite) return false;

  int dr = toR - fromR, dc = toC - fromC;
  int absDr = abs(dr), absDc = abs(dc);
  int8_t type = abs(piece);

  switch (type) {
    case PAWN: {
      int dir = pieceIsWhite ? -1 : 1;  // white moves up (row decreases)
      if (dc == 0 && target == EMPTY) {
        if (dr == dir) return true;
        // Initial two-square move
        int startRow = pieceIsWhite ? 6 : 1;
        if (fromR == startRow && dr == 2 * dir && board[fromR + dir][fromC] == EMPTY) return true;
      }
      // Diagonal capture
      if (dr == dir && absDc == 1 && target != EMPTY) return true;
      return false;
    }
    case KNIGHT:
      return (absDr == 2 && absDc == 1) || (absDr == 1 && absDc == 2);
    case BISHOP:
      if (absDr != absDc) return false;
      return isValidSlidingMove(fromR, fromC, toR, toC, dr > 0 ? 1 : -1, dc > 0 ? 1 : -1);
    case ROOK:
      if (dr != 0 && dc != 0) return false;
      return isValidSlidingMove(fromR, fromC, toR, toC, dr == 0 ? 0 : (dr > 0 ? 1 : -1),
                                dc == 0 ? 0 : (dc > 0 ? 1 : -1));
    case QUEEN:
      if (dr == 0 || dc == 0 || absDr == absDc) {
        return isValidSlidingMove(fromR, fromC, toR, toC, dr == 0 ? 0 : (dr > 0 ? 1 : -1),
                                  dc == 0 ? 0 : (dc > 0 ? 1 : -1));
      }
      return false;
    case KING:
      return absDr <= 1 && absDc <= 1;
  }
  return false;
}

bool ChessActivity::hasLegalMoves(bool forWhite) const {
  for (int r = 0; r < BOARD; r++)
    for (int c = 0; c < BOARD; c++) {
      int8_t p = board[r][c];
      if (p == EMPTY) continue;
      if (forWhite != isWhite(p)) continue;
      for (int tr = 0; tr < BOARD; tr++)
        for (int tc = 0; tc < BOARD; tc++)
          if (isValidMove(r, c, tr, tc)) return true;
    }
  return false;
}

// Returns material value for a piece (positive regardless of color)
int ChessActivity::pieceValue(int8_t piece) const {
  switch (abs(piece)) {
    case PAWN:
      return 1;
    case KNIGHT:
      return 3;
    case BISHOP:
      return 3;
    case ROOK:
      return 5;
    case QUEEN:
      return 9;
    case KING:
      return 100;
    default:
      return 0;
  }
}

// Score a single move for medium AI (higher = better for black)
int ChessActivity::scoreMove(int fr, int fc, int tr, int tc) const {
  int score = 0;
  // Capture bonus
  if (board[tr][tc] != EMPTY) score += pieceValue(board[tr][tc]) * 10;
  // Center control bonus (rows/cols 3-4)
  if (tr >= 3 && tr <= 4 && tc >= 3 && tc <= 4) score += 5;
  // Check-giving bonus: if after move, white king is attacked
  // (simplified: reward moving to squares near white king)
  for (int r = 0; r < BOARD; r++)
    for (int c = 0; c < BOARD; c++)
      if (board[r][c] == (playerWhite ? KING : -KING) && abs(tr - r) <= 1 && abs(tc - c) <= 1) score += 20;
  return score;
}

// Evaluate board material balance from black's perspective (positive = black winning)
int ChessActivity::evaluateBoard() const {
  int score = 0;
  for (int r = 0; r < BOARD; r++)
    for (int c = 0; c < BOARD; c++)
      if (board[r][c] != EMPTY) score += isBlack(board[r][c]) ? pieceValue(board[r][c]) : -pieceValue(board[r][c]);
  return playerWhite ? score : -score;  // from the AI's side
}

void ChessActivity::doAiMove() {
  AiMove* moves = aiMoves;  // member buffer: too big for the loop task's stack
  int count = 0;

  // Collect all legal moves for black
  for (int r = 0; r < BOARD && count < MAX_MOVES; r++)
    for (int c = 0; c < BOARD && count < MAX_MOVES; c++) {
      if (board[r][c] == EMPTY || isPlayerPiece(board[r][c])) continue;  // AI's pieces only
      for (int tr = 0; tr < BOARD && count < MAX_MOVES; tr++)
        for (int tc = 0; tc < BOARD && count < MAX_MOVES; tc++) {
          if (isValidMove(r, c, tr, tc)) {
            int s = 0;
            if (difficulty == Difficulty::MEDIUM)
              s = scoreMove(r, c, tr, tc);
            else if (difficulty == Difficulty::HARD) {
              // 1-ply minimax: apply move, evaluate, undo
              int8_t saved = board[tr][tc];
              board[tr][tc] = board[r][c];
              board[r][c] = EMPTY;
              s = evaluateBoard();
              board[r][c] = board[tr][tc];
              board[tr][tc] = saved;
            }
            moves[count++] = {(int8_t)r, (int8_t)c, (int8_t)tr, (int8_t)tc, s};
          }
        }
    }

  if (count == 0) {
    gameOver = true;
    whiteWins = playerWhite;
    return;
  }

  randomSeed(millis());
  AiMove* chosen = nullptr;
  if (difficulty == Difficulty::EASY) {
    chosen = &moves[random(0, count)];
  } else if (difficulty == Difficulty::MEDIUM) {
    // Pick randomly among top 3 scored moves
    for (int i = 0; i < count - 1; i++)
      for (int j = i + 1; j < count; j++)
        if (moves[j].score > moves[i].score) {
          AiMove tmp = moves[i];
          moves[i] = moves[j];
          moves[j] = tmp;
        }
    int topN = count < 3 ? count : 3;
    chosen = &moves[random(0, topN)];
  } else {
    // Hard: pick best scoring move
    chosen = &moves[0];
    for (int i = 1; i < count; i++)
      if (moves[i].score > chosen->score) chosen = &moves[i];
  }

  auto& m = *chosen;
  if (abs(board[m.tr][m.tc]) == KING) {
    gameOver = true;
    whiteWins = !playerWhite;
  }
  board[m.tr][m.tc] = board[m.fr][m.fc];
  board[m.fr][m.fc] = EMPTY;
  if (board[m.tr][m.tc] == -PAWN && m.tr == 7) board[m.tr][m.tc] = -QUEEN;
  if (board[m.tr][m.tc] == PAWN && m.tr == 0) board[m.tr][m.tc] = QUEEN;
}

void ChessActivity::checkGameEnd() {
  // Check if either king is missing
  bool whiteKing = false, blackKing = false;
  for (int r = 0; r < BOARD; r++)
    for (int c = 0; c < BOARD; c++) {
      if (board[r][c] == KING) whiteKing = true;
      if (board[r][c] == -KING) blackKing = true;
    }
  if (!whiteKing) {
    gameOver = true;
    whiteWins = false;
  }
  if (!blackKing) {
    gameOver = true;
    whiteWins = true;
  }
}

const char* ChessActivity::difficultyLabel(Difficulty d) const {
  switch (d) {
    case Difficulty::EASY:
      return tr(STR_CARO_EASY);
    case Difficulty::MEDIUM:
      return tr(STR_CARO_MEDIUM);
    case Difficulty::HARD:
      return tr(STR_CARO_HARD);
  }
  return "";
}

void ChessActivity::initBoard() {
  // Standard starting position: row 0 = black (top), row 7 = white (bottom)
  memset(board, 0, sizeof(board));
  board[0][0] = board[0][7] = -ROOK;
  board[0][1] = board[0][6] = -KNIGHT;
  board[0][2] = board[0][5] = -BISHOP;
  board[0][3] = -QUEEN;
  board[0][4] = -KING;
  for (int c = 0; c < BOARD; c++) board[1][c] = -PAWN;
  board[7][0] = board[7][7] = ROOK;
  board[7][1] = board[7][6] = KNIGHT;
  board[7][2] = board[7][5] = BISHOP;
  board[7][3] = QUEEN;
  board[7][4] = KING;
  for (int c = 0; c < BOARD; c++) board[6][c] = PAWN;
  cursorRow = playerWhite ? 6 : 1;
  cursorCol = 4;
  selRow = selCol = -1;
  whiteTurn = true;
  gameOver = false;
  whiteWins = false;
}

void ChessActivity::startGame() {
  difficulty = pendingDifficulty;
  playerWhite = pendingWhite;
  showingDifficultySelect = false;
  choosingSide = false;
  selectFromGame = false;
  exitArmed = false;
  initBoard();
  aiPending = !playerWhite;  // White moves first: the AI opens after the board is shown
  aiStartMs = millis();
  requestUpdate();
}

void ChessActivity::onEnter() {
  Activity::onEnter();
  // Portrait only: the 8x56 = 448 px board plus status and bar do not fit a landscape screen.
  savedOrientation = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Orientation::Portrait);
  showingDifficultySelect = true;
  pendingDifficulty = difficulty;
  pendingWhite = playerWhite;
  choosingSide = false;
  requestUpdate();
}

void ChessActivity::onExit() {
  Activity::onExit();
  // Restore orientation so the next activity (reader) starts clean
  renderer.setOrientation(savedOrientation);
}

void ChessActivity::layout(int& boardX, int& boardY) const {
  // Same geometry as CrossPet (keeps the sprite blits where they were tuned).
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int boardSize = CELL * BOARD;
  boardX = (renderer.getScreenWidth() - boardSize) / 2;
  const int contentTop = metrics.topPadding + metrics.headerHeight + 4;
  if (mappedInput.hasTouch()) {
    boardY = contentTop + 28;  // high like Sudoku/2048: status and the bar sit below
    return;
  }
  const int contentBot = renderer.getScreenHeight() - metrics.buttonHintsHeight - 4;
  boardY = contentTop + (contentBot - contentTop - boardSize - 24) / 2;
}

void ChessActivity::loop() {
  if (aiPending && !showingDifficultySelect && !gameOver && millis() - aiStartMs >= AI_DELAY_MS) {
    aiPending = false;
    doAiMove();
    checkGameEnd();
    whiteTurn = playerWhite;
    requestUpdate();
    return;
  }

  // Touch: tap a difficulty; in game tap a piece, then tap where it goes.
  bool touchConfirm = false;
  if (mappedInput.hasTouch() && !mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    int tx = 0, ty = 0;
    if (mappedInput.wasScreenTapped(tx, ty)) {
      if (exitArmed) {
        exitArmed = false;
        requestUpdate();
      }
      if (showingDifficultySelect) {
        if (choosingSide) {
          const int i = gametouch::hitChoices(renderer, tx, ty, 2);
          if (i >= 0) {
            pendingWhite = (i == 0);
            startGame();
          }
        } else {
          const int i = gametouch::hitChoices(renderer, tx, ty, DIFFICULTY_COUNT);
          if (i >= 0) {
            pendingDifficulty = (Difficulty)i;
            choosingSide = true;
            requestUpdate();
          }
        }
        return;
      }
      if (gameOver) {
        // Result stays until a button is tapped: [play again] [change level].
        const int b = gametouch::hitBar(renderer, tx, ty, 2);
        if (b == 0) {
          startGame();
        } else if (b == 1) {
          exitArmed = false;
          showingDifficultySelect = true;
          pendingDifficulty = difficulty;
          pendingWhite = playerWhite;
          choosingSide = false;
          selectFromGame = true;
          requestUpdate();
        }
        return;
      }
      if (gametouch::hitBar(renderer, tx, ty, 1) == 0) {
        selRow = selCol = -1;
        showingDifficultySelect = true;
        pendingDifficulty = difficulty;
        pendingWhite = playerWhite;
        choosingSide = false;
        selectFromGame = true;
        requestUpdate();
        return;
      }
      int bx = 0, by = 0;
      layout(bx, by);
      int r = 0, c = 0;
      if (playerTurn() && gametouch::hitGrid(tx, ty, bx, by, CELL, BOARD, BOARD, r, c)) {
        cursorRow = view(r);
        cursorCol = view(c);
        touchConfirm = true;
      }
    }
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    if (showingDifficultySelect) {
      if (choosingSide) {
        choosingSide = false;
        requestUpdate();
      } else if (selectFromGame) {
        // Opened from a game: go back to that board instead of leaving.
        showingDifficultySelect = false;
        selectFromGame = false;
        aiStartMs = millis();  // a pending AI reply still waits its delay
        requestUpdate();
      } else {
        finish();
      }
    } else if (selRow >= 0) {
      selRow = selCol = -1;
      requestUpdate();
    } else if (!exitArmed) {
      // On the board a single stray Back (edge swipe, header tap) never
      // leaves: the first one arms, a second one exits.
      exitArmed = true;
      requestUpdate();
    } else {
      finish();
    }
    return;
  }

  // Difficulty selection screen
  if (showingDifficultySelect && choosingSide) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Left) ||
        mappedInput.wasReleased(MappedInputManager::Button::Right)) {
      pendingWhite = !pendingWhite;
      requestUpdate();
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) startGame();
    return;
  }

  if (showingDifficultySelect) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Left)) {
      pendingDifficulty = (Difficulty)(((int)pendingDifficulty - 1 + DIFFICULTY_COUNT) % DIFFICULTY_COUNT);
      requestUpdate();
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Right)) {
      pendingDifficulty = (Difficulty)(((int)pendingDifficulty + 1) % DIFFICULTY_COUNT);
      requestUpdate();
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      choosingSide = true;
      requestUpdate();
    }
    return;
  }

  // Game over: Confirm = back to difficulty select
  if (gameOver) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      showingDifficultySelect = true;
      pendingDifficulty = difficulty;
      pendingWhite = playerWhite;
      choosingSide = false;
      requestUpdate();
    }
    return;
  }

  // Input only on the player's turn.
  if (!playerTurn()) return;
  const int step = playerWhite ? 1 : -1;  // keys move the cursor on screen, the board may be flipped

  bool changed = false;

  // D-pad cursor
  if (mappedInput.wasReleased(MappedInputManager::Button::Left)) {
    cursorCol = (cursorCol - step + BOARD) % BOARD;
    changed = true;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Right)) {
    cursorCol = (cursorCol + step + BOARD) % BOARD;
    changed = true;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    cursorRow = (cursorRow - step + BOARD) % BOARD;
    changed = true;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
    cursorRow = (cursorRow + step + BOARD) % BOARD;
    changed = true;
  }

  if (touchConfirm || mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (selRow < 0) {
      // No piece selected: select own piece
      if (isPlayerPiece(board[cursorRow][cursorCol])) {
        selRow = cursorRow;
        selCol = cursorCol;
        changed = true;
      }
    } else {
      // Piece selected: try to move
      if (cursorRow == selRow && cursorCol == selCol) {
        // Deselect
        selRow = selCol = -1;
        changed = true;
      } else if (isPlayerPiece(board[cursorRow][cursorCol])) {
        // Select different own piece
        selRow = cursorRow;
        selCol = cursorCol;
        changed = true;
      } else if (isValidMove(selRow, selCol, cursorRow, cursorCol)) {
        // Execute move
        if (abs(board[cursorRow][cursorCol]) == KING) {
          gameOver = true;
          whiteWins = playerWhite;
        }
        board[cursorRow][cursorCol] = board[selRow][selCol];
        board[selRow][selCol] = EMPTY;
        // Auto-promote pawns to queens
        if (board[cursorRow][cursorCol] == PAWN && cursorRow == 0) board[cursorRow][cursorCol] = QUEEN;
        if (board[cursorRow][cursorCol] == -PAWN && cursorRow == 7) board[cursorRow][cursorCol] = -QUEEN;
        selRow = selCol = -1;
        whiteTurn = !playerWhite;
        changed = true;

        // Show the player's move first; loop() lets the AI reply a moment later.
        if (!gameOver) {
          aiPending = true;
          aiStartMs = millis();
        }
      }
    }
  }

  if (changed) requestUpdate();
}

void ChessActivity::renderDifficultySelect() {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();

  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight}, tr(STR_CHESS));

  const int centerY = (metrics.topPadding + metrics.headerHeight + pageHeight - metrics.buttonHintsHeight) / 2;
  const int n = choosingSide ? 2 : DIFFICULTY_COUNT;
  renderer.drawCenteredText(UI_12_FONT_ID,
                            mappedInput.hasTouch() ? gametouch::choicesTop(renderer, n) - 60 : centerY - 40,
                            choosingSide ? tr(STR_CHESS_PLAY_AS) : tr(STR_SELECT_DIFFICULTY));
  if (mappedInput.hasTouch()) {
    if (choosingSide) {
      const char* opts[] = {tr(STR_CHESS_WHITE), tr(STR_CHESS_BLACK)};
      gametouch::drawChoices(renderer, opts, 2, pendingWhite ? 0 : 1);
    } else {
      const char* opts[] = {tr(STR_CARO_EASY), tr(STR_CARO_MEDIUM), tr(STR_CARO_HARD)};
      gametouch::drawChoices(renderer, opts, DIFFICULTY_COUNT, (int)pendingDifficulty);
    }
    renderer.displayBuffer();
    return;
  }

  char label[32];
  snprintf(
      label, sizeof(label), "< %s >",
      choosingSide ? (pendingWhite ? tr(STR_CHESS_WHITE) : tr(STR_CHESS_BLACK)) : difficultyLabel(pendingDifficulty));
  renderer.drawCenteredText(UI_10_FONT_ID, centerY, label, true, EpdFontFamily::BOLD);

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}

namespace {
constexpr int SPRITE_ROW_BYTES = (CHESS_SPRITE_SIZE + 7) / 8;
inline bool spriteBit(const uint8_t* layer, int row, int col) {
  return (layer[row * SPRITE_ROW_BYTES + (col >> 3)] >> (7 - (col & 7))) & 1;
}
}  // namespace

// Per-pixel plot (orientation-aware via drawPixel). The halo is only needed on the
// solid black selected square, where it separates the piece from the fill.
void ChessActivity::drawPiece(const ChessSprite& sprite, int x, int y, bool onSolid) const {
  static_assert(CHESS_SPRITE_SIZE == CELL, "chess sprites must match the board cell");
  for (int row = 0; row < CELL; row++) {
    for (int col = 0; col < CELL; col++) {
      if (spriteBit(sprite.ink, row, col)) {
        renderer.drawPixel(x + col, y + row, true);
      } else if (spriteBit(sprite.paper, row, col) || (onSolid && spriteBit(sprite.halo, row, col))) {
        renderer.drawPixel(x + col, y + row, false);
      }
    }
  }
}

void ChessActivity::render(RenderLock&&) {
  if (showingDifficultySelect) {
    renderDifficultySelect();
    return;
  }

  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();

  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight}, tr(STR_CHESS));

  const int boardSize = CELL * BOARD;
  int boardX = 0, boardY = 0;
  layout(boardX, boardY);
  (void)pageHeight;

  // Draw board squares and pieces
  for (int r = 0; r < BOARD; r++) {
    for (int c = 0; c < BOARD; c++) {
      int cx = boardX + view(c) * CELL;
      int cy = boardY + view(r) * CELL;
      bool darkSquare = (r + c) % 2 == 1;
      bool isCursor = (r == cursorRow && c == cursorCol);
      bool isSelected = (r == selRow && c == selCol);

      // Dark squares: fill with horizontal lines pattern (dithering)
      if (darkSquare) {
        for (int y = cy; y < cy + CELL; y += 3) {
          renderer.drawLine(cx, y, cx + CELL - 1, y);
        }
      }

      // Selected piece: solid fill
      if (isSelected) {
        renderer.fillRect(cx + 1, cy + 1, CELL - 2, CELL - 2);
      }

      // Cursor: thick border
      if (isCursor) {
        renderer.drawRect(cx, cy, CELL, CELL);
        renderer.drawRect(cx + 1, cy + 1, CELL - 2, CELL - 2);
        renderer.drawRect(cx + 2, cy + 2, CELL - 4, CELL - 4);
      }

      // Show valid move dots when piece is selected
      if (selRow >= 0 && !isSelected && isValidMove(selRow, selCol, r, c)) {
        int dotSize = 6;
        int dx = cx + (CELL - dotSize) / 2;
        int dy = cy + (CELL - dotSize) / 2;
        renderer.fillRect(dx, dy, dotSize, dotSize);
      }

      // Draw piece sprite
      int8_t piece = board[r][c];
      if (piece != EMPTY) {
        const ChessSprite* sprite = getChessPieceSprite(piece);
        if (sprite) drawPiece(*sprite, cx, cy, isSelected);
      }
    }
  }

  // Board border
  renderer.drawRect(boardX - 1, boardY - 1, boardSize + 2, boardSize + 2);

  // Status line below board
  int statusY = boardY + boardSize + 4;
  if (gameOver) {
    const char* msg = whiteWins == playerWhite ? tr(STR_CHESS_YOU_WIN) : tr(STR_CHESS_YOU_LOSE);
    renderer.drawCenteredText(SMALL_FONT_ID, statusY, msg, true, EpdFontFamily::BOLD);
    if (exitArmed) {
      renderer.drawCenteredText(SMALL_FONT_ID, statusY + renderer.getLineHeight(SMALL_FONT_ID) + 6,
                                tr(STR_BACK_AGAIN_TO_EXIT));
    }
  } else {
    const char* turn = playerTurn() ? tr(STR_CHESS_YOUR_TURN) : tr(STR_CHESS_AI_THINKING);
    renderer.drawCenteredText(SMALL_FONT_ID, statusY, exitArmed ? tr(STR_BACK_AGAIN_TO_EXIT) : turn);
  }

  // Button hints
  const char* btn1 = (selRow >= 0) ? tr(STR_CANCEL) : tr(STR_BACK);
  const char* btn2 = "";
  if (gameOver) {
    btn2 = tr(STR_NEW_GAME);
  } else if (selRow >= 0) {
    btn2 = tr(STR_CHESS_MOVE);
  } else {
    btn2 = tr(STR_CHESS_SELECT);
  }

  const auto labels = mappedInput.mapLabels(btn1, btn2, "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  if (mappedInput.hasTouch()) {
    if (gameOver) {
      const char* bar[] = {tr(STR_PLAY_AGAIN), tr(STR_CHANGE_LEVEL)};
      gametouch::drawBar(renderer, bar, 2);
    } else {
      const char* bar[] = {tr(STR_NEW_GAME)};
      gametouch::drawBar(renderer, bar, 1);
    }
  }
  renderer.displayBuffer();
}
