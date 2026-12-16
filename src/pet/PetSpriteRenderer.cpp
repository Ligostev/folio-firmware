#include "PetSpriteRenderer.h"

#include <HalStorage.h>

#include "PetArt32.h"

#include <cmath>
#include "fontIds.h"

// Static buffer shared across all sprite loads (saves heap, one-at-a-time use)
uint8_t PetSpriteRenderer::spriteBuffer[PetSpriteRenderer::SPRITE_BYTES];

// ---- Name helpers -------------------------------------------------------

const char* PetSpriteRenderer::stageName(PetStage stage) {
  switch (stage) {
    case PetStage::EGG:       return "egg";
    case PetStage::HATCHLING: return "hatchling";
    case PetStage::YOUNGSTER: return "youngster";
    case PetStage::COMPANION: return "companion";
    case PetStage::ELDER:     return "elder";
    case PetStage::DEAD:      return "dead";
    default:                  return "egg";
  }
}

const char* PetSpriteRenderer::moodName(PetMood mood) {
  switch (mood) {
    case PetMood::HAPPY:    return "happy";
    case PetMood::NEUTRAL:  return "neutral";
    case PetMood::SAD:      return "sad";
    case PetMood::SICK:     return "sick";
    case PetMood::SLEEPING: return "sleeping";
    case PetMood::DEAD:     return "dead";
    // Attention moods map to neutral sprite; indicator drawn by caller
    case PetMood::NEEDY:    return "neutral";
    case PetMood::REFUSING: return "neutral";
    default:                return "neutral";
  }
}

char PetSpriteRenderer::stageInitial(PetStage stage) {
  switch (stage) {
    case PetStage::EGG:       return 'E';
    case PetStage::HATCHLING: return 'H';
    case PetStage::YOUNGSTER: return 'Y';
    case PetStage::COMPANION: return 'C';
    case PetStage::ELDER:     return 'A';
    case PetStage::DEAD:      return 'X';
    default:                  return '?';
  }
}

// ---- File loading -------------------------------------------------------

size_t PetSpriteRenderer::loadSprite(const char* path, size_t expectedBytes) {
  size_t read = Storage.readFileToBuffer(path, reinterpret_cast<char*>(spriteBuffer),
                                         SPRITE_BYTES + 1, expectedBytes);
  return read;
}

// ---- Fallback renderer (32x32 pixel art from PetArt32.h) -----------------

void PetSpriteRenderer::drawFallback(GfxRenderer& renderer, int x, int y, int scale,
                                     PetStage stage, uint8_t variant, uint8_t petType,
                                     uint8_t animFrame) {
  const int cell = cellSize(scale);
  if (animFrame > 2) animFrame = 0;
  if (petType > 4) petType = 0;
  const uint32_t* rows = petart::kDead;
  const int st = static_cast<int>(stage);
  if (stage != PetStage::DEAD && st <= 4) {
    rows = petart::kBase[petType][st][animFrame];
    // Reading-based look from Youngster on: 0 = scholar (book), 2 = wild.
    if (st >= 2 && variant == 0) rows = petart::kScholar[petType][st - 2][animFrame];
    if (st >= 2 && variant == 2) rows = petart::kWild[petType][st - 2][animFrame];
  }
  for (int row = 0; row < petart::GRID; row++) {
    const uint32_t mask = rows[row];
    if (!mask) continue;
    // Draw horizontal runs as one rect each (fewer fillRect calls).
    int col = 0;
    while (col < petart::GRID) {
      if (!(mask & (1u << (31 - col)))) {
        col++;
        continue;
      }
      const int start = col;
      while (col < petart::GRID && (mask & (1u << (31 - col)))) col++;
      renderer.fillRect(x + start * cell, y + row * cell, (col - start) * cell, cell);
    }
  }
}

// ---- Public API ---------------------------------------------------------

void PetSpriteRenderer::drawPet(GfxRenderer& renderer, int x, int y, PetStage stage,
                                 PetMood mood, int scale, uint8_t variant, uint8_t petType,
                                 uint8_t animFrame) {
  char path[80];
  // SD card sprites are 48x48 binary — only used at scale==1, no animFrame
  if (variant > 0) {
    snprintf(path, sizeof(path), "/.crosspoint/pet/sprites/%s_v%d_%s.bin",
             stageName(stage), (int)variant, moodName(mood));
    if (loadSprite(path, SPRITE_BYTES) == SPRITE_BYTES && scale == 1) {
      renderer.drawImage(spriteBuffer, x, y, SPRITE_W, SPRITE_H);
      return;
    }
  }
  snprintf(path, sizeof(path), "/.crosspoint/pet/sprites/%s_%s.bin", stageName(stage),
           moodName(mood));
  if (loadSprite(path, SPRITE_BYTES) == SPRITE_BYTES && scale == 1) {
    renderer.drawImage(spriteBuffer, x, y, SPRITE_W, SPRITE_H);
  } else {
    drawFallback(renderer, x, y, scale, stage, variant, petType, animFrame);
  }
}

void PetSpriteRenderer::drawMini(GfxRenderer& renderer, int x, int y, PetStage stage,
                                  PetMood mood, uint8_t variant, uint8_t petType) {
  char path[88];
  // Try variant-specific mini file first
  if (variant > 0) {
    snprintf(path, sizeof(path), "/.crosspoint/pet/sprites/mini/%s_v%d_%s.bin",
             stageName(stage), (int)variant, moodName(mood));
    if (loadSprite(path, MINI_BYTES) == MINI_BYTES) {
      renderer.drawImage(spriteBuffer, x, y, MINI_W, MINI_H);
      return;
    }
  }
  // Default mini SD card path
  snprintf(path, sizeof(path), "/.crosspoint/pet/sprites/mini/%s_%s.bin", stageName(stage),
           moodName(mood));
  if (loadSprite(path, MINI_BYTES) == MINI_BYTES) {
    renderer.drawImage(spriteBuffer, x, y, MINI_W, MINI_H);
  } else {
    drawFallback(renderer, x, y, /*scale=*/1, stage, variant, petType, /*animFrame=*/0);
  }
}

void PetSpriteRenderer::drawEggTilted(const GfxRenderer& renderer, int x, int y, int scale, uint8_t petType,
                                      uint8_t crack, int angleDeg) {
  if (petType > 4) petType = 0;
  if (crack > 2) crack = 2;
  const uint32_t* rows = petart::kBase[petType][0][crack];
  const int cell = cellSize(scale);
  const int size = petart::GRID * cell;
  const float a = static_cast<float>(angleDeg) * 3.14159265f / 180.0f;
  const float c = cosf(a), s = sinf(a);
  // Pivot: bottom centre of the egg, in screen pixels relative to (x, y).
  const float px = 16.0f * cell, py = 31.0f * cell;
  // Rotate at screen resolution (not per sprite cell) so the outline keeps
  // its thickness; each row is emitted as horizontal runs.
  for (int dy = 0; dy < size; dy++) {
    int runStart = -1;
    for (int dx = -size / 4; dx <= size + size / 4; dx++) {
      bool on = false;
      if (dx < size + size / 4) {
        const float rx = dx + 0.5f - px, ry = dy + 0.5f - py;
        const float sxf = (c * rx + s * ry + px) / cell;
        const float syf = (-s * rx + c * ry + py) / cell;
        const int sx = static_cast<int>(floorf(sxf)), sy = static_cast<int>(floorf(syf));
        on = sx >= 0 && sx < petart::GRID && sy >= 0 && sy < petart::GRID && (rows[sy] & (1u << (31 - sx)));
      }
      if (on && runStart < 0) runStart = dx;
      if (!on && runStart >= 0) {
        renderer.fillRect(x + runStart, y + dy, dx - runStart, 1);
        runStart = -1;
      }
    }
  }
}
