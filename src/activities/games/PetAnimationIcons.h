#pragma once

#include <GfxRenderer.h>

#include <cstdint>

// Action feedback icon type shown briefly after pet actions
enum class PetAnimIcon : uint8_t {
  NONE = 0,
  HEART,     // petting
  FOOD,      // feeding meal
  SNACK,     // feeding snack
  MEDICINE,  // medicine cross
  EXERCISE,  // lightning bolt
  CLEAN,     // water drops
  SCOLD,     // exclamation
  SLEEP,     // Zzz
  QUESTION,  // cups game: waiting for a guess
  HAPPY,     // cups game: guessed right
  MEH,       // cups game: missed
};

// Draws small 16x16 pixel-art action feedback icons
// s scales every block (1 = 16 px icon).
void drawPetActionIcon(GfxRenderer& renderer, PetAnimIcon icon, int x, int y, int s = 1);
