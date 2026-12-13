#pragma once

// Touch helpers for the games ported from CrossPet.
//
// CrossPet's games were written for a D-pad (X4). The X4 Pro has only two side
// keys plus a touch panel, and Folio hides the front-button hint strip on touch
// boards, so every game draws its own row of tappable buttons at the bottom of
// the screen with these helpers. Back stays on the usual left-edge swipe /
// header back button.

#include <GfxRenderer.h>

#include "fontIds.h"

namespace gametouch {

constexpr int BAR_H = 56;
constexpr int BAR_BOTTOM_MARGIN = 10;
constexpr int BAR_SIDE = 12;
constexpr int BAR_GAP = 8;

inline int barTop(const GfxRenderer& r) { return r.getScreenHeight() - BAR_H - BAR_BOTTOM_MARGIN; }

// Lowest y the game content may use when the bar is visible.
inline int contentBottom(const GfxRenderer& r) { return barTop(r) - 8; }

inline int buttonWidth(const GfxRenderer& r, const int n) {
  return (r.getScreenWidth() - 2 * BAR_SIDE - (n - 1) * BAR_GAP) / n;
}

// Draws n equal buttons. Empty / null labels leave a gap. `inverted` (bitmask)
// draws a button filled black — used for toggles that are switched on.
inline void drawBar(const GfxRenderer& r, const char* const* labels, const int n, const unsigned inverted = 0) {
  const int top = barTop(r);
  const int bw = buttonWidth(r, n);
  const int lh = r.getLineHeight(UI_10_FONT_ID);
  for (int i = 0; i < n; i++) {
    if (labels[i] == nullptr || labels[i][0] == '\0') continue;
    const int x = BAR_SIDE + i * (bw + BAR_GAP);
    const bool inv = (inverted & (1u << i)) != 0;
    if (inv) {
      r.fillRoundedRect(x, top, bw, BAR_H, 8, Color::Black);
    } else {
      r.drawRoundedRect(x, top, bw, BAR_H, 2, 8, true);
    }
    int tw = r.getTextWidth(UI_10_FONT_ID, labels[i]);
    const int tx = x + (bw - tw) / 2;
    r.drawText(UI_10_FONT_ID, tx < x + 4 ? x + 4 : tx, top + (BAR_H - lh) / 2, labels[i], !inv);
  }
}

// Index of the bar button under (x, y), or -1.
inline int hitBar(const GfxRenderer& r, const int x, const int y, const int n) {
  const int top = barTop(r);
  if (y < top - 6 || y > top + BAR_H + 6) return -1;
  const int bw = buttonWidth(r, n);
  for (int i = 0; i < n; i++) {
    const int bx = BAR_SIDE + i * (bw + BAR_GAP);
    if (x >= bx - BAR_GAP / 2 && x < bx + bw + BAR_GAP / 2) return i;
  }
  return -1;
}

// Cell under (x, y) for a grid of square cells; false when outside.
inline bool hitGrid(const int x, const int y, const int gridX, const int gridY, const int cell, const int cols,
                    const int rows, int& outRow, int& outCol) {
  if (x < gridX || y < gridY) return false;
  const int c = (x - gridX) / cell;
  const int r = (y - gridY) / cell;
  if (c < 0 || c >= cols || r < 0 || r >= rows) return false;
  outRow = r;
  outCol = c;
  return true;
}

// Vertical list of large option buttons (difficulty pickers).
constexpr int CHOICE_W = 320;
constexpr int CHOICE_H = 64;
constexpr int CHOICE_GAP = 18;

inline int choicesTop(const GfxRenderer& r, const int n) {
  return r.getScreenHeight() / 2 - (n * CHOICE_H + (n - 1) * CHOICE_GAP) / 2 + 30;
}

inline void drawChoices(const GfxRenderer& r, const char* const* labels, const int n, const int selected) {
  const int x = (r.getScreenWidth() - CHOICE_W) / 2;
  const int lh = r.getLineHeight(UI_12_FONT_ID);
  for (int i = 0; i < n; i++) {
    const int y = choicesTop(r, n) + i * (CHOICE_H + CHOICE_GAP);
    const bool inv = (i == selected);
    if (inv) {
      r.fillRoundedRect(x, y, CHOICE_W, CHOICE_H, 10, Color::Black);
    } else {
      r.drawRoundedRect(x, y, CHOICE_W, CHOICE_H, 2, 10, true);
    }
    const int tw = r.getTextWidth(UI_12_FONT_ID, labels[i]);
    r.drawText(UI_12_FONT_ID, x + (CHOICE_W - tw) / 2, y + (CHOICE_H - lh) / 2, labels[i], !inv);
  }
}

inline int hitChoices(const GfxRenderer& r, const int x, const int y, const int n) {
  const int left = (r.getScreenWidth() - CHOICE_W) / 2;
  if (x < left || x >= left + CHOICE_W) return -1;
  for (int i = 0; i < n; i++) {
    const int top = choicesTop(r, n) + i * (CHOICE_H + CHOICE_GAP);
    if (y >= top - CHOICE_GAP / 2 && y < top + CHOICE_H + CHOICE_GAP / 2) return i;
  }
  return -1;
}

}  // namespace gametouch
