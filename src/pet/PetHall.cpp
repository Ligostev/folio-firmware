#include "PetHall.h"

#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {
constexpr const char* kDir = "/.crosspoint/pet";
constexpr const char* kPath = "/.crosspoint/pet/hall.txt";
constexpr size_t kBufSize = 1536;  // 12 short lines fit easily
}  // namespace

namespace PetHall {

int load(Entry* out, int max) {
  if (!Storage.exists(kPath)) return 0;
  // Only while parsing: the hall is opened rarely, no need to keep 1.5 KB in DRAM.
  auto bufOwner = makeUniqueNoThrow<char[]>(kBufSize);
  if (!bufOwner) {
    LOG_ERR("PET", "OOM: hall buffer %u bytes", (unsigned)kBufSize);
    return 0;
  }
  char* buf = bufOwner.get();
  const size_t n = Storage.readFileToBuffer(kPath, buf, kBufSize);
  if (n == 0) return 0;
  int count = 0;
  char* save = nullptr;
  for (char* line = strtok_r(buf, "\n", &save); line && count < max; line = strtok_r(nullptr, "\n", &save)) {
    char* f[5] = {};
    int k = 0;
    char* s2 = nullptr;
    for (char* p = strtok_r(line, "\t", &s2); p && k < 5; p = strtok_r(nullptr, "\t", &s2)) f[k++] = p;
    if (k < 5) continue;
    Entry& e = out[count++];
    strncpy(e.name, f[0], sizeof(e.name) - 1);
    e.name[sizeof(e.name) - 1] = '\0';
    e.type = static_cast<uint8_t>(atoi(f[1]));
    e.variant = static_cast<uint8_t>(atoi(f[2]));
    e.ageDays = static_cast<uint16_t>(atoi(f[3]));
    e.books = static_cast<uint16_t>(atoi(f[4]));
  }
  return count;
}

void add(const PetState& s) {
  auto oldOwner = makeUniqueNoThrow<Entry[]>(MAX_ENTRIES);  // ~300 B: heap, not the stack
  if (!oldOwner) {
    LOG_ERR("PET", "OOM: hall entries");
    return;
  }
  Entry* old = oldOwner.get();
  const int n = load(old, MAX_ENTRIES - 1);

  String content;
  char line[64];
  // Tabs/newlines in a name would break the format: replace them.
  char name[20];
  strncpy(name, s.petName, sizeof(name) - 1);
  name[sizeof(name) - 1] = '\0';
  for (char* p = name; *p; ++p) {
    if (*p == '\t' || *p == '\n' || *p == '\r') *p = ' ';
  }
  snprintf(line, sizeof(line), "%s\t%u\t%u\t%u\t%u\n", name, (unsigned)s.petType, (unsigned)s.evolutionVariant,
           (unsigned)s.totalAge, (unsigned)s.booksFinished);
  content += line;
  for (int i = 0; i < n; i++) {
    snprintf(line, sizeof(line), "%s\t%u\t%u\t%u\t%u\n", old[i].name, (unsigned)old[i].type, (unsigned)old[i].variant,
             (unsigned)old[i].ageDays, (unsigned)old[i].books);
    content += line;
  }
  Storage.ensureDirectoryExists(kDir);
  if (!Storage.writeFile(kPath, content)) LOG_ERR("PET", "hall of fame: write failed");
}

}  // namespace PetHall
