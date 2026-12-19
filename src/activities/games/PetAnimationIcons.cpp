#include "PetAnimationIcons.h"

void drawPetActionIcon(GfxRenderer& renderer, PetAnimIcon icon, int x, int y, int s) {
  switch (icon) {
    case PetAnimIcon::HEART: {
      renderer.fillRect(x + 2 * s, y, 4 * s, 2 * s);
      renderer.fillRect(x + 10 * s, y, 4 * s, 2 * s);
      renderer.fillRect(x, y + 2 * s, 16 * s, 2 * s);
      renderer.fillRect(x + 1 * s, y + 4 * s, 14 * s, 2 * s);
      renderer.fillRect(x + 2 * s, y + 6 * s, 12 * s, 2 * s);
      renderer.fillRect(x + 3 * s, y + 8 * s, 10 * s, 2 * s);
      renderer.fillRect(x + 4 * s, y + 10 * s, 8 * s, 2 * s);
      renderer.fillRect(x + 5 * s, y + 12 * s, 6 * s, 2 * s);
      renderer.fillRect(x + 6 * s, y + 14 * s, 4 * s, 2 * s);
      break;
    }
    case PetAnimIcon::FOOD: {
      renderer.fillRect(x + 2 * s, y + 4 * s, 12 * s, 2 * s);
      renderer.fillRect(x + 3 * s, y + 6 * s, 10 * s, 4 * s);
      renderer.fillRect(x + 4 * s, y + 10 * s, 8 * s, 2 * s);
      renderer.fillRect(x + 5 * s, y + 12 * s, 6 * s, 2 * s);
      renderer.fillRect(x + 5 * s, y, 2 * s, 2 * s);
      renderer.fillRect(x + 9 * s, y + 1 * s, 2 * s, 2 * s);
      break;
    }
    case PetAnimIcon::SNACK: {
      renderer.fillRect(x + 4 * s, y + 2 * s, 8 * s, 2 * s);
      renderer.fillRect(x + 2 * s, y + 4 * s, 12 * s, 8 * s);
      renderer.fillRect(x + 4 * s, y + 12 * s, 8 * s, 2 * s);
      renderer.fillRect(x + 5 * s, y + 6 * s, 2 * s, 2 * s, false);
      renderer.fillRect(x + 9 * s, y + 8 * s, 2 * s, 2 * s, false);
      break;
    }
    case PetAnimIcon::MEDICINE: {
      renderer.fillRect(x + 6 * s, y + 2 * s, 4 * s, 12 * s);
      renderer.fillRect(x + 2 * s, y + 6 * s, 12 * s, 4 * s);
      break;
    }
    case PetAnimIcon::EXERCISE: {
      renderer.fillRect(x + 8 * s, y, 4 * s, 2 * s);
      renderer.fillRect(x + 6 * s, y + 2 * s, 4 * s, 2 * s);
      renderer.fillRect(x + 4 * s, y + 4 * s, 4 * s, 2 * s);
      renderer.fillRect(x + 2 * s, y + 6 * s, 10 * s, 2 * s);
      renderer.fillRect(x + 8 * s, y + 8 * s, 4 * s, 2 * s);
      renderer.fillRect(x + 6 * s, y + 10 * s, 4 * s, 2 * s);
      renderer.fillRect(x + 4 * s, y + 12 * s, 4 * s, 2 * s);
      break;
    }
    case PetAnimIcon::CLEAN: {
      renderer.fillRect(x + 3 * s, y + 2 * s, 2 * s, 2 * s);
      renderer.fillRect(x + 2 * s, y + 4 * s, 4 * s, 4 * s);
      renderer.fillRect(x + 10 * s, y + 6 * s, 2 * s, 2 * s);
      renderer.fillRect(x + 9 * s, y + 8 * s, 4 * s, 4 * s);
      break;
    }
    case PetAnimIcon::SCOLD: {
      renderer.fillRect(x + 6 * s, y + 2 * s, 4 * s, 8 * s);
      renderer.fillRect(x + 6 * s, y + 12 * s, 4 * s, 3 * s);
      break;
    }
    case PetAnimIcon::SLEEP: {
      // Big Z bottom-left, small z top-right.
      renderer.fillRect(x, y + 6 * s, 10 * s, 2 * s);
      renderer.fillRect(x + 6 * s, y + 8 * s, 2 * s, 2 * s);
      renderer.fillRect(x + 4 * s, y + 10 * s, 2 * s, 2 * s);
      renderer.fillRect(x + 2 * s, y + 12 * s, 2 * s, 2 * s);
      renderer.fillRect(x, y + 14 * s, 10 * s, 2 * s);
      renderer.fillRect(x + 12 * s, y, 8 * s, 2 * s);
      renderer.fillRect(x + 16 * s, y + 2 * s, 2 * s, 2 * s);
      renderer.fillRect(x + 14 * s, y + 4 * s, 2 * s, 2 * s);
      renderer.fillRect(x + 12 * s, y + 6 * s, 8 * s, 2 * s);
      break;
    }
    case PetAnimIcon::QUESTION: {
      renderer.fillRect(x + 4 * s, y, 8 * s, 2 * s);
      renderer.fillRect(x + 2 * s, y + 2 * s, 4 * s, 2 * s);
      renderer.fillRect(x + 10 * s, y + 2 * s, 4 * s, 2 * s);
      renderer.fillRect(x + 10 * s, y + 4 * s, 4 * s, 2 * s);
      renderer.fillRect(x + 8 * s, y + 6 * s, 4 * s, 2 * s);
      renderer.fillRect(x + 6 * s, y + 8 * s, 4 * s, 4 * s);
      renderer.fillRect(x + 6 * s, y + 14 * s, 4 * s, 2 * s);
      break;
    }
    case PetAnimIcon::HAPPY:
    case PetAnimIcon::MEH: {
      renderer.fillRect(x + 2 * s, y + 2 * s, 4 * s, 4 * s);  // eyes
      renderer.fillRect(x + 10 * s, y + 2 * s, 4 * s, 4 * s);
      if (icon == PetAnimIcon::HAPPY) {
        renderer.fillRect(x, y + 8 * s, 2 * s, 2 * s);
        renderer.fillRect(x + 14 * s, y + 8 * s, 2 * s, 2 * s);
        renderer.fillRect(x + 2 * s, y + 10 * s, 2 * s, 2 * s);
        renderer.fillRect(x + 12 * s, y + 10 * s, 2 * s, 2 * s);
        renderer.fillRect(x + 4 * s, y + 12 * s, 8 * s, 2 * s);
      } else {
        renderer.fillRect(x + 2 * s, y + 11 * s, 12 * s, 2 * s);
      }
      break;
    }
    default:
      break;
  }
}
