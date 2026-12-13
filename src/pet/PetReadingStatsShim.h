#pragma once
// Folio adapter: CrossPet's pet reads ReadingStats::getInstance() fields.
// Folio keeps reading history in inklink::ReadingStats (sessions journal), so
// this shim exposes a snapshot of it under the names the pet code expects.
#include <cstdint>

#include "inklink/ReadingStats.h"

class ReadingStats {
 public:
  uint32_t totalReadSeconds = 0;
  uint32_t todayReadSeconds = 0;
  uint32_t currentStreak = 0;
  uint32_t booksFinished = 0;

  static ReadingStats& getInstance() {
    static ReadingStats instance;
    inklink::StatsSummary s;
    if (inklink::ReadingStats::get().summarize(s)) {
      instance.totalReadSeconds = s.totalSecs;
      instance.todayReadSeconds = s.todaySecs;
      instance.currentStreak = s.currentStreak;
      instance.booksFinished = s.booksFinished;
    }
    return instance;
  }
};

// summarize() reuses its parsed cache while the journal size is unchanged.
#define READ_STATS ReadingStats::getInstance()
