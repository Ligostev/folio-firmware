#pragma once
// Hall of fame: pets that reached the end of old age ("graduated").
// Stored as plain text on the SD card, newest first:
//   /.crosspoint/pet/hall.txt  — one line per pet: name<TAB>type<TAB>variant<TAB>ageDays<TAB>books
#include <cstdint>

#include "PetState.h"

namespace PetHall {

struct Entry {
  char name[20];
  uint8_t type;
  uint8_t variant;
  uint16_t ageDays;
  uint16_t books;
};

constexpr int MAX_ENTRIES = 12;

// Fills `out` (newest first); returns the number of entries.
int load(Entry* out, int max);
// Prepends this pet; keeps at most MAX_ENTRIES.
void add(const PetState& s);

}  // namespace PetHall
