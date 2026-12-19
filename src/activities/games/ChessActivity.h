#pragma once

#include <cstdint>

#include "../Activity.h"

// Simple chess game vs AI. D-pad moves cursor. Confirm = select/move piece. Back = cancel/exit.
// Pieces: positive=white, negative=black. Abs values: 1=Pawn,2=Knight,3=Bishop,4=Rook,5=Queen,6=King
// AI difficulty: Easy=random, Medium=capture+center scoring (top-3 random), Hard=1-ply minimax
struct ChessSprite;

class ChessActivity final : public Activity {
  static constexpr int BOARD = 8;
  static constexpr int CELL = 56;

  // Piece type constants
  static constexpr int8_t EMPTY = 0;
  static constexpr int8_t PAWN = 1;
  static constexpr int8_t KNIGHT = 2;
  static constexpr int8_t BISHOP = 3;
  static constexpr int8_t ROOK = 4;
  static constexpr int8_t QUEEN = 5;
  static constexpr int8_t KING = 6;

  enum class Difficulty : uint8_t { EASY = 0, MEDIUM, HARD };
  static constexpr int DIFFICULTY_COUNT = 3;
  Difficulty difficulty = Difficulty::EASY;
  // Choices on the pre-game screens; applied only when a game starts.
  Difficulty pendingDifficulty = Difficulty::EASY;
  bool pendingWhite = true;
  bool showingDifficultySelect = true;
  bool choosingSide = false;  // second step of the pre-game screen
  struct AiMove {
    int8_t fr, fc, tr, tc;
    int score;
  };
  static constexpr int MAX_MOVES = 220;
  AiMove aiMoves[MAX_MOVES];  // scratch for doAiMove(); lives with the activity on the heap
  bool aiPending = false;     // the AI moves a moment later, so the player's move is seen first
  unsigned long aiStartMs = 0;
  static constexpr unsigned long AI_DELAY_MS = 900;
  bool playerWhite = true;      // the AI plays the other colour; Black sees the board flipped
  bool selectFromGame = false;  // select opened from a game: Back returns to the board
  bool exitArmed = false;       // on the board: the first Back arms, a second one exits

  int8_t board[BOARD][BOARD];  // [row][col], row 0 = top (black side)
  int cursorRow = 0;
  int cursorCol = 0;
  int selRow = -1, selCol = -1;  // selected piece (-1 = none)
  bool whiteTurn = true;
  bool gameOver = false;
  bool whiteWins = false;

  // Move validation
  bool isWhite(int8_t piece) const { return piece > 0; }
  bool isBlack(int8_t piece) const { return piece < 0; }
  bool isOwnPiece(int8_t piece) const { return whiteTurn ? isWhite(piece) : isBlack(piece); }
  bool isEnemyPiece(int8_t piece) const { return whiteTurn ? isBlack(piece) : isWhite(piece); }
  bool inBounds(int r, int c) const { return r >= 0 && r < BOARD && c >= 0 && c < BOARD; }

  bool isValidMove(int fromR, int fromC, int toR, int toC) const;
  bool isValidSlidingMove(int fromR, int fromC, int toR, int toC, int dr, int dc) const;
  bool hasLegalMoves(bool forWhite) const;
  int pieceValue(int8_t piece) const;
  int scoreMove(int fr, int fc, int tr, int tc) const;
  int evaluateBoard() const;
  void doAiMove();
  void checkGameEnd();
  const char* difficultyLabel(Difficulty d) const;
  void initBoard();
  void startGame();
  bool isPlayerPiece(int8_t piece) const { return piece != EMPTY && isWhite(piece) == playerWhite; }
  bool playerTurn() const { return whiteTurn == playerWhite; }
  // Board row/col <-> on-screen row/col (the player's side is always at the bottom).
  int view(int i) const { return playerWhite ? i : BOARD - 1 - i; }
  void renderDifficultySelect();
  void drawPiece(const ChessSprite& sprite, int x, int y, bool onSolid) const;
  void layout(int& boardX, int& boardY) const;
  GfxRenderer::Orientation savedOrientation = GfxRenderer::Orientation::Portrait;

 public:
  explicit ChessActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("Chess", renderer, mappedInput) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
};
