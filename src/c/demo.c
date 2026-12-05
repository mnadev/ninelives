#include "demo.h"

#ifdef NINELIVES_DEMO

typedef struct {
  uint8_t hour;
  uint8_t minute;
  int32_t steps;
  int32_t goal;
  uint8_t cats;
  PetState pet;
  PetState pace;
  uint8_t battery;
  bool charging;
  CatBreed breed;
  bool forgiving;
  uint8_t bubble;
  int8_t trend;
  bool disconnected;
  bool health_off;
  // Weather, shown when not WEATHER_UNKNOWN, and the sun times as minutes
  // after local midnight (both 0 for none).
  WeatherCondition condition;
  int16_t degrees;
  int16_t sunrise_min;
  int16_t sunset_min;
  // Days in a row the goal was reached.
  uint16_t streak;
  bool on_break;
  // What changed overnight, held in a still bubble.
  GameNews news;
  int16_t news_value;
  // Beats per minute beside the date, 0 for none.
  uint8_t heart_rate;
} DemoScene;

#define DEC_SUN 7 * 60 + 10, 16 * 60 + 30

static const DemoScene SCENES[] = {
  { 10, 24, 4210, 8000, 1, PET_STATE_ENERGETIC, PET_STATE_ENERGETIC, 80, false,
    CAT_BREED_ORANGE, false, 0, 1, false, false, WEATHER_UNKNOWN, 0, 0, 0,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 6, 35, 640, 7600, 2, PET_STATE_LAZY, PET_STATE_LAZY, 64, false,
    CAT_BREED_TUXEDO, false, 0, -1, false, false, WEATHER_UNKNOWN, 0, 0, 0,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 18, 5, 2100, 10000, 3, PET_STATE_DISTRESSED, PET_STATE_DISTRESSED, 45, false,
    CAT_BREED_SIAMESE, true, 1, 0, false, false, WEATHER_UNKNOWN, 0, 0, 0,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 23, 40, 9120, 8000, 3, PET_STATE_SLEEPING, PET_STATE_ENERGETIC, 30, false,
    CAT_BREED_ORANGE, false, 0, 1, false, false, WEATHER_UNKNOWN, 0, 0, 0,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 13, 10, 5230, 8000, 2, PET_STATE_CHARGING, PET_STATE_ENERGETIC, 55, true,
    CAT_BREED_VOID, false, 0, 0, false, false, WEATHER_UNKNOWN, 0, 0, 0,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 16, 45, 6020, 8000, 1, PET_STATE_LOW_BATTERY, PET_STATE_LAZY, 8, false,
    CAT_BREED_ORANGE, false, 0, 0, false, false, WEATHER_UNKNOWN, 0, 0, 0,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 21, 15, 230, 8000, 0, PET_STATE_DEAD, PET_STATE_DISTRESSED, 70, false,
    CAT_BREED_ORANGE, false, 1, 0, false, false, WEATHER_UNKNOWN, 0, 0, 0,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 12, 0, 10250, 8400, 3, PET_STATE_ENERGETIC, PET_STATE_ENERGETIC, 90, false,
    CAT_BREED_ORANGE, false, 1, 1, false, false, WEATHER_UNKNOWN, 0, 0, 0,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 9, 30, 0, 8000, 1, PET_STATE_LAZY, PET_STATE_LAZY, 75, false,
    CAT_BREED_TUXEDO, false, 0, 0, true, true, WEATHER_UNKNOWN, 0, 0, 0,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 15, 20, 4760, 8000, 2, PET_STATE_ENERGETIC, PET_STATE_ENERGETIC, 60, false,
    CAT_BREED_SIAMESE, false, 2, 0, false, false, WEATHER_UNKNOWN, 0, 0, 0,
    0, false, GAME_NEWS_NONE, 0, 0 },
  // 6:05 PM in December: dark outside since the 4:30 sunset.
  { 18, 5, 4210, 8000, 1, PET_STATE_ENERGETIC, PET_STATE_ENERGETIC, 80, false,
    CAT_BREED_ORANGE, false, 0, 0, false, false, WEATHER_CLEAR, 3, DEC_SUN,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 11, 20, 3150, 8000, 1, PET_STATE_ENERGETIC, PET_STATE_ENERGETIC, 80, false,
    CAT_BREED_ORANGE, false, 0, 0, false, false, WEATHER_CLOUDY, 6, DEC_SUN,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 14, 10, 5120, 8000, 2, PET_STATE_ENERGETIC, PET_STATE_ENERGETIC, 70, false,
    CAT_BREED_TUXEDO, false, 0, 0, false, false, WEATHER_RAIN, 8, DEC_SUN,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 10, 40, 2870, 8000, 3, PET_STATE_ENERGETIC, PET_STATE_ENERGETIC, 65, false,
    CAT_BREED_SIAMESE, false, 0, 0, false, false, WEATHER_SNOW, -2, DEC_SUN,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 8, 15, 900, 8000, 1, PET_STATE_ENERGETIC, PET_STATE_ENERGETIC, 90, false,
    CAT_BREED_VOID, false, 0, 0, false, false, WEATHER_FOG, 4, DEC_SUN,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 21, 30, 7020, 8000, 2, PET_STATE_ENERGETIC, PET_STATE_ENERGETIC, 50, false,
    CAT_BREED_ORANGE, false, 0, 0, false, false, WEATHER_STORM, 12, DEC_SUN,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 22, 5, 8800, 8000, 1, PET_STATE_ENERGETIC, PET_STATE_ENERGETIC, 45, false,
    CAT_BREED_TUXEDO, false, 0, 0, false, false, WEATHER_RAIN, 7, DEC_SUN,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 19, 30, 6400, 8000, 2, PET_STATE_ENERGETIC, PET_STATE_ENERGETIC, 55, false,
    CAT_BREED_SIAMESE, false, 0, 0, false, false, WEATHER_SNOW, -5, DEC_SUN,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 13, 0, 4500, 8000, 2, PET_STATE_ENERGETIC, PET_STATE_ENERGETIC, 75, false,
    CAT_BREED_ORANGE, false, 0, 0, false, false, WEATHER_PARTLY_CLOUDY, 15, DEC_SUN,
    0, false, GAME_NEWS_NONE, 0, 0 },
  // The temperature beside the sun: mid-morning, at the right and left edges
  // with three characters, and at noon just under the clock.
  { 10, 0, 2600, 8000, 1, PET_STATE_ENERGETIC, PET_STATE_ENERGETIC, 85, false,
    CAT_BREED_ORANGE, false, 0, 0, false, false, WEATHER_CLEAR, 14, DEC_SUN,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 15, 50, 6100, 8000, 2, PET_STATE_ENERGETIC, PET_STATE_ENERGETIC, 60, false,
    CAT_BREED_VOID, false, 0, 0, false, false, WEATHER_CLEAR, -40, DEC_SUN,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 7, 30, 150, 8000, 1, PET_STATE_ENERGETIC, PET_STATE_ENERGETIC, 95, false,
    CAT_BREED_SIAMESE, false, 0, 0, false, false, WEATHER_CLEAR, 104, DEC_SUN,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 11, 50, 3900, 8000, 3, PET_STATE_ENERGETIC, PET_STATE_ENERGETIC, 80, false,
    CAT_BREED_TUXEDO, false, 0, 0, false, false, WEATHER_CLEAR, 21, DEC_SUN,
    0, false, GAME_NEWS_NONE, 0, 0 },
  // Dressed for the weather: hats on walking cats, umbrellas on sitting cats
  // under a low morning sun, umbrellas over sleeping cats, hats on cats in
  // their boxes, and umbrellas at noon with the temperature under the clock.
  { 11, 30, 5200, 8000, 3, PET_STATE_ENERGETIC, PET_STATE_ENERGETIC, 70, false,
    CAT_BREED_ORANGE, false, 0, 0, false, false, WEATHER_SNOW, -3, DEC_SUN,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 8, 5, 900, 8000, 3, PET_STATE_LAZY, PET_STATE_LAZY, 85, false,
    CAT_BREED_VOID, false, 0, 0, false, false, WEATHER_RAIN, 9, DEC_SUN,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 23, 20, 8800, 8000, 3, PET_STATE_SLEEPING, PET_STATE_ENERGETIC, 40, false,
    CAT_BREED_TUXEDO, false, 0, 0, false, false, WEATHER_RAIN, 6, DEC_SUN,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 13, 40, 5230, 8000, 2, PET_STATE_CHARGING, PET_STATE_ENERGETIC, 55, true,
    CAT_BREED_SIAMESE, false, 0, 0, false, false, WEATHER_SNOW, -1, DEC_SUN,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 11, 50, 3900, 8000, 2, PET_STATE_LAZY, PET_STATE_LAZY, 80, false,
    CAT_BREED_ORANGE, false, 0, 0, false, false, WEATHER_RAIN, 11, DEC_SUN,
    0, false, GAME_NEWS_NONE, 0, 0 },
  // The temperature keeps off a dead cat's ghost: beside the noon sun, beside
  // a moon left of centre, and in the morning, clear of it.
  { 11, 50, 230, 8000, 0, PET_STATE_DEAD, PET_STATE_DISTRESSED, 70, false,
    CAT_BREED_ORANGE, false, 0, 0, false, false, WEATHER_CLEAR, 18, DEC_SUN,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 21, 30, 230, 8000, 0, PET_STATE_DEAD, PET_STATE_DISTRESSED, 70, false,
    CAT_BREED_ORANGE, false, 0, 0, false, false, WEATHER_CLEAR, 1, DEC_SUN,
    0, false, GAME_NEWS_NONE, 0, 0 },
  { 9, 0, 230, 8000, 0, PET_STATE_DEAD, PET_STATE_DISTRESSED, 70, false,
    CAT_BREED_ORANGE, false, 0, 0, false, false, WEATHER_CLEAR, 4, DEC_SUN,
    0, false, GAME_NEWS_NONE, 0, 0 },
  // The speech bubble keeps off the noon temperature above an umbrella.
  { 11, 50, 3900, 8000, 1, PET_STATE_LAZY, PET_STATE_LAZY, 80, false,
    CAT_BREED_ORANGE, false, 1, 0, false, false, WEATHER_RAIN, 11, DEC_SUN,
    0, false, GAME_NEWS_NONE, 0, 0 },
  // Sleeping cats in hats, their Zzz floating over them.
  { 23, 50, 9000, 8000, 3, PET_STATE_SLEEPING, PET_STATE_ENERGETIC, 50, false,
    CAT_BREED_SIAMESE, false, 0, 0, false, false, WEATHER_SNOW, -4, DEC_SUN,
    0, false, GAME_NEWS_NONE, 0, 0 },
  // A 12-day run: the flame in the date row, and with today's goal met the
  // bubble counts the days. Then a long run beside a crossed-out phone, which
  // leaves no room for the flame on narrow rows.
  { 17, 20, 9340, 8000, 3, PET_STATE_ENERGETIC, PET_STATE_ENERGETIC, 70, false,
    CAT_BREED_ORANGE, false, 2, 0, false, false, WEATHER_UNKNOWN, 0, 0, 0,
    12, false, GAME_NEWS_NONE, 0, 0 },
  { 8, 40, 2300, 8000, 2, PET_STATE_ENERGETIC, PET_STATE_ENERGETIC, 60, false,
    CAT_BREED_TUXEDO, false, 0, 0, true, false, WEATHER_UNKNOWN, 0, 0, 0,
    128, false, GAME_NEWS_NONE, 0, 0 },
  // On a break: the cats rest and the panel says so instead of the bar.
  { 15, 30, 1900, 8000, 2, PET_STATE_LAZY, PET_STATE_LAZY, 70, false,
    CAT_BREED_SIAMESE, false, 1, 0, false, false, WEATHER_UNKNOWN, 0, 0, 0,
    12, true, GAME_NEWS_NONE, 0, 0 },
  // Overnight news, waiting for a flick of the wrist: a cat left, the last one
  // left, a 30-day run, and a cat that joined, told over sleeping cats.
  { 7, 15, 120, 8000, 1, PET_STATE_LAZY, PET_STATE_LAZY, 90, false,
    CAT_BREED_ORANGE, false, 0, 0, false, false, WEATHER_CLEAR, 4, DEC_SUN,
    0, false, GAME_NEWS_LOST, 1, 0 },
  { 6, 50, 40, 8000, 0, PET_STATE_DEAD, PET_STATE_LAZY, 85, false,
    CAT_BREED_TUXEDO, false, 0, 0, false, false, WEATHER_UNKNOWN, 0, 0, 0,
    0, false, GAME_NEWS_GONE, 0, 0 },
  { 7, 40, 300, 8000, 3, PET_STATE_ENERGETIC, PET_STATE_ENERGETIC, 80, false,
    CAT_BREED_VOID, false, 0, 0, false, false, WEATHER_UNKNOWN, 0, 0, 0,
    30, false, GAME_NEWS_STREAK, 30, 0 },
  { 0, 40, 0, 8000, 2, PET_STATE_SLEEPING, PET_STATE_ENERGETIC, 60, false,
    CAT_BREED_SIAMESE, false, 0, 0, false, false, WEATHER_UNKNOWN, 0, 0, 0,
    0, false, GAME_NEWS_JOINED, 0, 0 },
  // The heart rate beside the date with a 5-day run, then with a crossed-out
  // phone, where a narrow row keeps the heart and leaves the flame out.
  { 12, 20, 6100, 8000, 2, PET_STATE_ENERGETIC, PET_STATE_ENERGETIC, 75, false,
    CAT_BREED_ORANGE, false, 0, 0, false, false, WEATHER_UNKNOWN, 0, 0, 0,
    5, false, GAME_NEWS_NONE, 0, 72 },
  { 17, 45, 7400, 8000, 3, PET_STATE_ENERGETIC, PET_STATE_ENERGETIC, 55, false,
    CAT_BREED_TUXEDO, false, 0, 0, true, false, WEATHER_UNKNOWN, 0, 0, 0,
    21, false, GAME_NEWS_NONE, 0, 118 },
};

static unsigned s_index;
static GameState s_state;
static GameSettings s_settings;

static void prv_apply(void) {
  const DemoScene *scene = &SCENES[s_index];
  const bool dead = scene->cats == 0;
  s_settings = (GameSettings) {
    .step_goal = scene->goal,
    .cat_breed = scene->breed,
    .difficulty = scene->forgiving ? DIFFICULTY_FORGIVING : DIFFICULTY_STRICT,
    .active_start = DEFAULT_ACTIVE_START,
    .active_end = DEFAULT_ACTIVE_END,
    .animate_every_minute = true,
  };
  s_state = (GameState) {
    .steps = scene->steps,
    .step_goal = scene->goal,
    .survival_steps = scene->forgiving ? scene->goal / 2 : scene->goal,
    .progress = (float)scene->steps / (float)scene->goal,
    .pet_state = scene->pet,
    .pace_state = scene->pace,
    .cat_count = scene->cats,
    .is_dead = dead,
    .is_charging = scene->charging,
    .is_low_battery = scene->battery <= LOW_BATTERY_THRESHOLD,
    .health_off = scene->health_off,
    .resurrection_progress = dead ? scene->steps : 0,
    .resurrection_goal = RESURRECTION_STEPS,
    .goal_trend = scene->trend,
    .streak = scene->streak,
    .on_break = scene->on_break,
    .news = scene->news,
    .news_value = scene->news_value,
    .heart_rate = scene->heart_rate,
  };
}

void demo_init(void) {
  s_index = (unsigned)(NINELIVES_DEMO) % ARRAY_LENGTH(SCENES);
  prv_apply();
}

void demo_next(void) {
  s_index = (s_index + 1) % ARRAY_LENGTH(SCENES);
  prv_apply();
}

const GameState *demo_state(void) {
  return &s_state;
}

const GameSettings *demo_settings(void) {
  return &s_settings;
}

struct tm demo_now(void) {
  time_t now = time(NULL);
  struct tm result = *localtime(&now);
  result.tm_hour = SCENES[s_index].hour;
  result.tm_min = SCENES[s_index].minute;
  return result;
}

BatteryChargeState demo_battery(void) {
  return (BatteryChargeState) {
    .charge_percent = SCENES[s_index].battery,
    .is_charging = SCENES[s_index].charging,
    .is_plugged = SCENES[s_index].charging,
  };
}

bool demo_connected(void) {
  return !SCENES[s_index].disconnected;
}

uint8_t demo_bubble(void) {
  return SCENES[s_index].bubble;
}

WeatherNow demo_weather(void) {
  const DemoScene *scene = &SCENES[s_index];
  const time_t midnight = time_start_of_today();
  return (WeatherNow) {
    .current = scene->condition != WEATHER_UNKNOWN,
    .condition = scene->condition,
    .degrees = scene->degrees,
    .has_sun = scene->sunrise_min || scene->sunset_min,
    .sun = { midnight + scene->sunrise_min * SECONDS_PER_MINUTE,
             midnight + scene->sunset_min * SECONDS_PER_MINUTE },
  };
}

#endif
