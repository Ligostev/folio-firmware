#include "PetManager.h"

#include <Arduino.h>
#include <I18n.h>
#include <Logging.h>

#include <cstring>
#include <ctime>

#include "PetCareTracker.h"
#include "PetDecayEngine.h"
#include "PetEvolution.h"
#include "PetHall.h"
#include "pet/PetReadingStatsShim.h"

PetManager& PetManager::getInstance() {
  static PetManager instance;
  return instance;
}

// --- Game Logic ---

void PetManager::tick() {
  if (!state.exists() || !state.isAlive()) return;
  if (!isTimeValid()) return;

  uint32_t now = getCurrentTime();
  bool dirty = false;  // one SD write for whatever this tick changes

  // Sleep follows the clock right now; an egg neither sleeps nor calls.
  bool sleepNow;
  {
    struct tm nowTm;
    const time_t t = static_cast<time_t>(now);
    localtime_r(&t, &nowTm);
    sleepNow = state.stage != PetStage::EGG &&
               (nowTm.tm_hour >= PetConfig::SLEEP_HOUR || nowTm.tm_hour < PetConfig::WAKE_HOUR);
    if (state.stage == PetStage::EGG && state.attentionCall) {
      state.attentionCall = false;
      dirty = true;
    }
    if (sleepNow != state.isSleeping) {
      state.isSleeping = sleepNow;
      if (sleepNow)
        state.attentionCall = false;  // a sleeping pet doesn't call
      else
        state.lightsOff = 0;  // morning: wakes up, lights back on
      dirty = true;
    }
  }

  if (state.lastTickTime < PetConfig::MIN_VALID_EPOCH || state.lastTickTime > now + 3600) {
    // First tick, or the saved time is in the future (it came from a bogus
    // clock): restart the timeline from now instead of freezing the pet.
    state.lastTickTime = now;
    save();
    return;
  }
  if (now <= state.lastTickTime) {
    if (dirty) save();
    return;
  }

  uint32_t elapsedSec = now - state.lastTickTime;
  uint32_t elapsedHours = elapsedSec / 3600;
  if (elapsedHours == 0) {
    if (dirty) save();
    return;
  }

  // Determine the hour-of-day at the start of the elapsed period for sleep simulation
  struct tm startTm;
  time_t startTime = static_cast<time_t>(state.lastTickTime);
  localtime_r(&startTime, &startTm);
  uint8_t startHour = static_cast<uint8_t>(startTm.tm_hour);

  if (state.stage != PetStage::EGG) {  // an egg doesn't get hungry or call
    PetDecayEngine::applyDecay(state, elapsedHours, startHour);
    // applyDecay leaves the flag of the last simulated hour; the current hour wins.
    state.isSleeping = sleepNow;
    if (sleepNow) state.attentionCall = false;
    PetCareTracker::checkCareMistakes(state, elapsedHours);
    PetCareTracker::expireAttentionCall(state, now);
    PetCareTracker::generateAttentionCall(state, now);
  }

  // Keep the leftover minutes and hours: CrossPet set lastTickTime = now and
  // only counted whole days per tick, so a pet opened every few hours never
  // aged a single day (and an egg never hatched).
  state.lastTickTime += elapsedHours * 3600u;
  const uint32_t totalHours = static_cast<uint32_t>(state.hoursIntoDay) + elapsedHours;
  state.hoursIntoDay = static_cast<uint8_t>(totalHours % 24);
  uint8_t elapsedDays = static_cast<uint8_t>(totalHours / 24 > 255 ? 255 : totalHours / 24);
  if (elapsedDays > 0) {
    state.daysAtStage =
        static_cast<uint8_t>(state.daysAtStage + elapsedDays > 255 ? 255 : state.daysAtStage + elapsedDays);
    state.totalAge += elapsedDays;
    PetCareTracker::updateCareScore(state);
    PetEvolution::checkEvolution(state);
    updateStreak();
    weeklyReeducation(elapsedDays);

    // Elder lifespan death check
    if (state.stage == PetStage::ELDER && state.isAlive() && !state.noAging) {
      uint16_t lifespan = (state.careMistakes < PetConfig::ELDER_LIFESPAN_DAYS)
                              ? PetConfig::ELDER_LIFESPAN_DAYS - state.careMistakes
                              : 1;
      if (state.totalAge >= lifespan) {
        // Not a death: the elder graduates and leaves for the big world.
        // Stage DEAD stops all decay and actions; `retired` picks the screen.
        state.stage = PetStage::DEAD;
        state.retired = true;
        PetHall::add(state);
        LOG_DBG("PET", "Pet retired (end of elder lifespan)");
      }
    }
  }

  if (state.isAlive()) PetEvolution::checkEvolution(state);
  save();
}

void PetManager::updateStreak() {
  const uint16_t today = getDayNumber();
  if (today == 0) return;
  if (state.lastReadDay > 0 && today > state.lastReadDay + 1) state.currentStreak = 0;
}

static void resetMissionsIfNewDay(PetState& state, uint16_t today) {
  if (today > 0 && today != state.missionDay) {
    state.missionDay = today;
    state.missionPagesRead = 0;
    state.missionPetCount = 0;
  }
}

// --- Sync from ReadingStats (lazy evaluation) ---

void PetManager::syncFromReadingStats() {
  if (!state.exists() || !state.isAlive()) return;

  auto& stats = ReadingStats::getInstance();

  // First-sync migration guard: don't retroactively apply all historical reading
  if (state.lastKnownReadSeconds == 0 && state.lastTickTime > 0) {
    state.lastKnownReadSeconds = stats.totalReadSeconds;
    state.lastUpdateTimestamp = getCurrentTime();
    LOG_DBG("PET", "Migration: initialized lastKnownReadSeconds=%lu", (unsigned long)stats.totalReadSeconds);
    return;
  }

  // Sync streak and books from ReadingStats
  state.currentStreak = stats.currentStreak;
  state.lastReadDay = getDayNumber();  // keep in sync to prevent tick() from resetting streak
  state.booksFinished = (stats.booksFinished > 255) ? 255 : static_cast<uint8_t>(stats.booksFinished);

  // Derive totalPagesRead from reading time (~90 sec/page avg) for evolution thresholds
  state.totalPagesRead = stats.totalReadSeconds / 90;

  // Calculate meals from reading time diff (10 min reading = 1 meal)
  uint32_t readSecsDiff = 0;
  if (stats.totalReadSeconds > state.lastKnownReadSeconds) {
    readSecsDiff = stats.totalReadSeconds - state.lastKnownReadSeconds;
  }
  uint32_t meals = readSecsDiff / 600;
  if (meals > 50) meals = 50;  // cap to prevent stat overflow

  for (uint32_t i = 0; i < meals; i++) {
    state.hunger = clampAdd(state.hunger, PetConfig::HUNGER_PER_MEAL);
    state.weight = clampAdd(state.weight, PetConfig::WEIGHT_PER_MEAL);
    state.mealsSinceClean++;
    if (state.mealsSinceClean >= PetConfig::MEALS_UNTIL_WASTE) {
      state.mealsSinceClean = 0;
      if (state.wasteCount < PetConfig::MAX_WASTE) state.wasteCount++;
    }
  }
  if (meals > 0) {
    if (state.health < PetConfig::MAX_STAT && state.hunger > 0) state.health = clampAdd(state.health, 5);
    // Happiness from reading activity (replaces chapter/book/streak bonuses)
    uint8_t happinessBonus = static_cast<uint8_t>(meals * 3 > 30 ? 30 : meals * 3);
    state.happiness = clampAdd(state.happiness, happinessBonus);
  }

  // Approximate today's reading for daily mission (90 sec/page)
  state.missionPagesRead = static_cast<uint8_t>(stats.todayReadSeconds / 90 > 20 ? 20 : stats.todayReadSeconds / 90);

  // Update streak tier
  if (state.currentStreak >= 30)
    state.streakTier = 3;
  else if (state.currentStreak >= 14)
    state.streakTier = 2;
  else if (state.currentStreak >= 7)
    state.streakTier = 1;
  else
    state.streakTier = 0;

  // Greet the reader: minutes read since the pet last looked.
  if (readSecsDiff >= 60) {
    const char* who = state.petName[0] ? state.petName : PetEvolution::typeName(state.petType);
    snprintf(feedbackBuf, sizeof(feedbackBuf), tr(STR_PET_READ_WELCOME_FMT), (unsigned)(readSecsDiff / 60), who);
    lastFeedback = feedbackBuf;
  }

  state.lastKnownReadSeconds = stats.totalReadSeconds;
  state.lastUpdateTimestamp = getCurrentTime();
  LOG_DBG("PET", "Synced: meals=%lu pages=%lu streak=%d happy=%d", (unsigned long)meals,
          (unsigned long)state.totalPagesRead, state.currentStreak, state.happiness);
  if (state.exists() && state.isAlive()) {
    PetEvolution::checkEvolution(state);
    save();
  }
}

// --- User interaction ---

bool PetManager::pet() {
  if (!state.exists() || !state.isAlive()) return false;

  unsigned long now = millis();
  if (lastPetTimeMs != 0 && now - lastPetTimeMs < PetConfig::PET_COOLDOWN_MS) {
    lastFeedback = tr(STR_PET_PAT_WAIT);
    return false;
  }

  lastPetTimeMs = now;
  state.happiness = clampAdd(state.happiness, PetConfig::HAPPINESS_PER_PET);
  resetMissionsIfNewDay(state, getDayOfYear());
  if (state.missionPetCount < 3) state.missionPetCount++;
  LOG_DBG("PET", "Petted! happiness=%d", state.happiness);
  save();
  return true;
}

void PetManager::hatchNew(const char* name, uint8_t type) {
  const bool keepNoAging = state.noAging;  // a player setting, not part of one pet's life
  state = PetState();                      // Resets all fields to struct defaults
  state.noAging = keepNoAging;
  state.initialized = true;
  state.stage = PetStage::EGG;
  state.hunger = 80;
  state.happiness = 80;
  state.health = 100;
  state.petType = type;
  if (name && name[0]) {
    strncpy(state.petName, name, sizeof(state.petName) - 1);
    state.petName[sizeof(state.petName) - 1] = '\0';
  }
  if (isTimeValid()) {
    state.birthTime = getCurrentTime();
    state.lastTickTime = state.birthTime;
  }
  save();
  LOG_DBG("PET", "New egg hatched! name='%s' type=%d", state.petName, state.petType);
}

bool PetManager::renamePet(const char* name) {
  if (!state.exists()) return false;
  if (name && name[0]) {
    strncpy(state.petName, name, sizeof(state.petName) - 1);
    state.petName[sizeof(state.petName) - 1] = '\0';
  } else {
    state.petName[0] = '\0';
  }
  return save();
}

bool PetManager::changeType(uint8_t type) {
  if (!state.exists()) return false;
  state.petType = type;
  return save();
}

// --- State queries ---

PetMood PetManager::getMood() const {
  if (!state.isAlive()) return PetMood::DEAD;
  if (state.isSleeping) return PetMood::SLEEPING;
  if (state.isSick) return PetMood::SICK;
  if (state.attentionCall) return PetMood::NEEDY;
  // Low discipline → occasional refusal behaviour
  if (state.discipline < 30 && random(100) < 20) return PetMood::REFUSING;
  if (state.hunger > 70 && state.health > 70) return PetMood::HAPPY;
  if (state.hunger > 30 && state.health > 30) return PetMood::NEUTRAL;
  return PetMood::SAD;
}

uint32_t PetManager::getDaysAlive() const {
  if (!state.exists() || state.birthTime == 0 || !isTimeValid()) return 0;
  uint32_t now = getCurrentTime();
  if (now <= state.birthTime) return 0;
  return (now - state.birthTime) / 86400;
}

void PetManager::getMissions(PetMission out[3]) const {
  out[0] = {tr(STR_PET_MISSION_READ), state.missionPagesRead, 20, state.missionPagesRead >= 20};
  out[1] = {tr(STR_PET_MISSION_PET), state.missionPetCount, 3, state.missionPetCount >= 3};
  out[2] = {tr(STR_PET_MISSION_FED), state.hunger, 40, state.hunger >= 40};
}

// --- Helpers ---

bool PetManager::isTimeValid() const {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo, 0)) return false;
  // A reset RTC comes back at a default date; only trust newer clocks.
  return time(nullptr) >= static_cast<time_t>(PetConfig::MIN_VALID_EPOCH);
}

uint32_t PetManager::getCurrentTime() const { return static_cast<uint32_t>(time(nullptr)); }

// Local days since 1970: keeps counting across New Year, unlike day-of-year.
uint16_t PetManager::getDayNumber() const {
  if (!isTimeValid()) return 0;
  struct tm t;
  const time_t now = time(nullptr);
  localtime_r(&now, &t);
  // days_from_civil (Howard Hinnant), on the local calendar date
  int y = t.tm_year + 1900;
  const unsigned m = t.tm_mon + 1, d = t.tm_mday;
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return static_cast<uint16_t>(era * 146097 + static_cast<int>(doe) - 719468);
}

uint16_t PetManager::getDayOfYear() const {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo, 0)) return 0;
  if (timeinfo.tm_year < 125) return 0;
  return static_cast<uint16_t>(timeinfo.tm_yday + 1);
}

uint8_t PetManager::clampSub(uint8_t val, uint8_t amount) { return (val > amount) ? (val - amount) : 0; }

uint8_t PetManager::clampAdd(uint8_t val, uint8_t amount) {
  uint16_t result = static_cast<uint16_t>(val) + amount;
  return (result > PetConfig::MAX_STAT) ? PetConfig::MAX_STAT : static_cast<uint8_t>(result);
}

// Weekly re-education (not in CrossPet): from Youngster on, the reading of
// the past week nudges the look one step - wild -> normal -> scholar with a
// good week, the other way with an empty one. Variant: 0 scholar, 1 normal,
// 2 wild.
void PetManager::weeklyReeducation(uint8_t elapsedDays) {
  if (state.stage < PetStage::YOUNGSTER || !state.isAlive()) {
    state.daysIntoWeek = 0;
    state.weekStartReadSecs = state.lastKnownReadSeconds;
    return;
  }
  const uint16_t d = static_cast<uint16_t>(state.daysIntoWeek) + elapsedDays;
  if (d < 7) {
    state.daysIntoWeek = static_cast<uint8_t>(d);
    return;
  }
  const uint32_t weekSecs =
      state.lastKnownReadSeconds > state.weekStartReadSecs ? state.lastKnownReadSeconds - state.weekStartReadSecs : 0;
  state.daysIntoWeek = 0;
  state.weekStartReadSecs = state.lastKnownReadSeconds;

  const char* name = state.petName[0] ? state.petName : tr(STR_VIRTUAL_PET);
  const bool goodWeek = state.currentStreak >= 7 || weekSecs >= 210u * 60u;  // 3.5 h a week
  const bool emptyWeek = weekSecs < 30u * 60u;                               // under 30 min
  if (goodWeek && state.evolutionVariant > 0) {
    state.evolutionVariant--;
    snprintf(feedbackBuf, sizeof(feedbackBuf), tr(STR_PET_REEDUCATED_UP_FMT), name);
    lastFeedback = feedbackBuf;
  } else if (emptyWeek && state.evolutionVariant < 2) {
    state.evolutionVariant++;
    snprintf(feedbackBuf, sizeof(feedbackBuf), tr(STR_PET_REEDUCATED_DOWN_FMT), name);
    lastFeedback = feedbackBuf;
  }
}
