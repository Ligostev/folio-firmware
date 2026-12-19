#pragma once

#include <GfxRenderer.h>

namespace petsleep {
// Draws the pet sleep screen into the frame buffer (no display refresh).
// Returns false when there is no living pet, so the caller can fall back.
bool render(GfxRenderer& renderer);
// True when there is a living pet to show.
bool available();
}  // namespace petsleep
