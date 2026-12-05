#pragma once

#include <pebble.h>

#define DEFAULT_STEP_GOAL 10000
#define MIN_AUTO_GOAL 1000
#define MAX_STEP_GOAL 100000
#define DEFAULT_ACTIVE_START 8
#define DEFAULT_ACTIVE_END 22
#define RESURRECTION_STEPS 1000
#define LOW_BATTERY_THRESHOLD 10
#define MAX_CATS 3

#define PERSIST_KEY_STEP_GOAL 1
#define PERSIST_KEY_CAT_BREED 2
#define PERSIST_KEY_DIFFICULTY 3
#define PERSIST_KEY_ACTIVE_START 4
#define PERSIST_KEY_ACTIVE_END 5
#define PERSIST_KEY_IS_DEAD 6
#define PERSIST_KEY_LAST_EVAL_DAY 7
#define PERSIST_KEY_LAST_DAY_STEPS 8
#define PERSIST_KEY_CAT_COUNT 9
#define PERSIST_KEY_LAST_REWARD_DAY 10
#define PERSIST_KEY_CACHED_GOAL 11
#define PERSIST_KEY_CACHED_GOAL_DAY 12
#define PERSIST_KEY_REVIVED_DAY 13
#define PERSIST_KEY_SCHEMA_VERSION 14
#define PERSIST_KEY_SMART_LEVEL 15
#define PERSIST_KEY_PREVIOUS_GOAL 16
#define PERSIST_KEY_ANIMATION 17
// 18-25 belong to the weather store (weather.h).
#define PERSIST_KEY_STREAK 26
// The break setting, and the day keys of the last break's first and last
// days (the last is absent while it's on).
#define PERSIST_KEY_PAUSED 27
#define PERSIST_KEY_PAUSE_FROM 28
#define PERSIST_KEY_PAUSE_THROUGH 29
// What changed overnight, a number to go with it, and the day it's news on.
#define PERSIST_KEY_NEWS 30
#define PERSIST_KEY_NEWS_VALUE 31
#define PERSIST_KEY_NEWS_DAY 32
#define PERSIST_KEY_BATTERY_SAVER 33
#define PERSIST_KEY_HEART_RATE 34
// The two breaks before the last, kept so their days stay out of the smart
// goal's history.
#define PERSIST_KEY_PAUSE_FROM_2 35
#define PERSIST_KEY_PAUSE_THROUGH_2 36
#define PERSIST_KEY_PAUSE_FROM_3 37
#define PERSIST_KEY_PAUSE_THROUGH_3 38

typedef enum {
  CAT_BREED_ORANGE = 0,
  CAT_BREED_TUXEDO = 1,
  CAT_BREED_SIAMESE = 2,
  CAT_BREED_VOID = 3,
  NUM_CAT_BREEDS = 4
} CatBreed;

typedef enum {
  DIFFICULTY_FORGIVING = 0,
  DIFFICULTY_STRICT = 1
} Difficulty;

typedef enum {
  PET_STATE_ENERGETIC = 0,
  PET_STATE_LAZY,
  PET_STATE_DISTRESSED,
  PET_STATE_SLEEPING,
  PET_STATE_DEAD,
  PET_STATE_CHARGING,
  PET_STATE_LOW_BATTERY,
  NUM_PET_STATES
} PetState;

typedef enum {
  BATTERY_SAVER_OFF = 0,
  BATTERY_SAVER_WHEN_LOW = 1,
  BATTERY_SAVER_ALWAYS = 2
} BatterySaver;

// What the days judged at midnight changed, least important first.
typedef enum {
  GAME_NEWS_NONE = 0,
  GAME_NEWS_STREAK,  // the run reached 7, 30, 100 or 365 days
  GAME_NEWS_JOINED,  // a cat joined
  GAME_NEWS_BACK,    // a cat came back after they'd all gone
  GAME_NEWS_LOST,    // one or more cats left, but not all
  GAME_NEWS_GONE,    // the last cat left
  NUM_GAME_NEWS
} GameNews;

typedef struct {
  // 0 means the smart goal, which adapts to recent days.
  int32_t step_goal;
  CatBreed cat_breed;
  Difficulty difficulty;
  // Hours of the day (0-24) the pace is spread over. Start after end means
  // the hours run past midnight; equal means all day.
  int active_start;
  int active_end;
  // Off leaves the scene still until a tap.
  bool animate_every_minute;
  // On a break no day is judged: cats neither leave nor join.
  bool paused;
  // Saving battery skips the minute's play and asks for weather less often.
  BatterySaver battery_saver;
  // The heart rate beside the date, on watches that measure it.
  bool show_heart_rate;
} GameSettings;

typedef struct {
  int32_t steps;
  int32_t step_goal;
  // Steps needed today to keep from losing a cat (half the goal on Forgiving).
  int32_t survival_steps;
  // Where the pace line says the step count should be by now.
  int32_t expected_steps;
  float progress;
  PetState pet_state;
  // Energetic, lazy or distressed: how the day is going, even while the cat
  // is shown sleeping or charging instead.
  PetState pace_state;
  int cat_count;
  bool is_dead;
  bool is_sleeping;
  bool is_charging;
  bool is_low_battery;
  // Health can't be read, or has counted nothing for days: tracking is
  // probably switched off.
  bool health_off;
  int32_t resurrection_progress;
  int resurrection_goal;
  // +1 or -1 when the smart goal moved since yesterday, 0 otherwise.
  int8_t goal_trend;
  // Days in a row the goal was reached: the run through yesterday, and today
  // once its goal is met.
  int streak;
  // A break is on: the cats rest and today isn't judged.
  bool on_break;
  // The battery saver is on, by setting or because the battery runs low.
  bool saving_battery;
  // Beats per minute from the last 15 minutes, or 0 for none to show.
  int heart_rate;
  // What changed overnight, until it's read: with the streak for STREAK, and
  // how many cats left for LOST.
  GameNews news;
  int news_value;
} GameState;

void game_init(void);
void game_deinit(void);
// Re-reads steps, battery and sleep, and settles any finished days.
void game_update(void);
// Applies the game settings in a received message; false when it held none.
bool game_on_settings_received(DictionaryIterator *iter);
// The overnight news has been seen; clears it.
void game_read_news(void);

const GameSettings *game_get_settings(void);
const GameState *game_get_state(void);

int game_get_day_number(void);
