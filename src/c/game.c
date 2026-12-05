#include "game.h"
#include "message.h"

// Bumped when persisted data from older versions needs cleaning up.
#define SCHEMA_VERSION 2
// For a moment after midnight Health can still report yesterday's count as
// today's, so the rollover waits this long before judging or rewarding.
#define ROLLOVER_GRACE_S (2 * SECONDS_PER_MINUTE)
// Finished days to catch up on when the watchface was not running.
#define MAX_CATCHUP_DAYS 7
// The fallback step snapshot is rewritten after this many new steps.
#define SNAPSHOT_STEP_DELTA 100

// Smart goal: how far back to look for a typical day.
#define SMART_HISTORY_DAYS 28
// Days under this were probably spent without the watch on.
#define SMART_WORN_STEPS 1000
// Weekdays and weekends get their own typical day once there are this many.
#define SMART_SAME_KIND_DAYS 4
// Fewer usable days than this falls back to the Health app's average.
#define SMART_MIN_DAYS 3
// Each step of the level moves the goal 5% of a typical day, from 80% to 110%.
#define SMART_LEVEL_MIN -2
#define SMART_LEVEL_MAX 4

// With tracking switched off Health reports days with no steps, so this many
// silent days before an empty today suggest it's off.
#define QUIET_DAYS 2

// The battery saver's "when low": this much charge or less, unplugged.
#define SAVER_LOW_PERCENT 20

static GameSettings s_settings;
static GameState s_state;
static int s_current_day = -1;
static int32_t s_last_persisted_steps = -1;
// Settings changed, so today's cached goal needs working out again.
static bool s_goal_stale;
// Whether the days before today were silent, and the day that was checked on.
static bool s_quiet_history;
static int s_quiet_history_day = -1;
// Days in a row the goal was reached, up to the last day judged.
static int s_streak;
// The last few breaks, newest first: the day keys of each one's first day and
// of the day before it was switched off; -1 for none, and the newest one's
// second while it's still on. Older breaks only keep their days out of the
// smart goal's history.
#define BREAKS_KEPT 3
static const uint32_t BREAK_FROM_KEYS[BREAKS_KEPT] = {
  PERSIST_KEY_PAUSE_FROM, PERSIST_KEY_PAUSE_FROM_2, PERSIST_KEY_PAUSE_FROM_3,
};
static const uint32_t BREAK_THROUGH_KEYS[BREAKS_KEPT] = {
  PERSIST_KEY_PAUSE_THROUGH, PERSIST_KEY_PAUSE_THROUGH_2, PERSIST_KEY_PAUSE_THROUGH_3,
};
static int s_break_from[BREAKS_KEPT];
static int s_break_through[BREAKS_KEPT];

// --- Settings ---------------------------------------------------------------

static int32_t prv_read_int_or(uint32_t key, int32_t fallback) {
  return persist_exists(key) ? persist_read_int(key) : fallback;
}

static void prv_sanitize_settings(GameSettings *settings) {
  if (settings->step_goal < 0 || settings->step_goal > MAX_STEP_GOAL) {
    settings->step_goal = 0;
  }
  // The enum may be unsigned on the watch, so negative values wrap high.
  if ((unsigned)settings->cat_breed >= NUM_CAT_BREEDS) {
    settings->cat_breed = CAT_BREED_ORANGE;
  }
  if (settings->difficulty != DIFFICULTY_FORGIVING) {
    settings->difficulty = DIFFICULTY_STRICT;
  }
  if (settings->active_start < 0 || settings->active_start > 23
      || settings->active_end < 1 || settings->active_end > 24) {
    settings->active_start = DEFAULT_ACTIVE_START;
    settings->active_end = DEFAULT_ACTIVE_END;
  }
  if ((unsigned)settings->battery_saver > BATTERY_SAVER_ALWAYS) {
    settings->battery_saver = BATTERY_SAVER_WHEN_LOW;
  }
}

static void prv_load_settings(void) {
  s_settings = (GameSettings) {
    .step_goal = prv_read_int_or(PERSIST_KEY_STEP_GOAL, 0),
    .cat_breed = (CatBreed)prv_read_int_or(PERSIST_KEY_CAT_BREED, CAT_BREED_ORANGE),
    .difficulty = (Difficulty)prv_read_int_or(PERSIST_KEY_DIFFICULTY, DIFFICULTY_STRICT),
    .active_start = prv_read_int_or(PERSIST_KEY_ACTIVE_START, DEFAULT_ACTIVE_START),
    .active_end = prv_read_int_or(PERSIST_KEY_ACTIVE_END, DEFAULT_ACTIVE_END),
    .animate_every_minute = prv_read_int_or(PERSIST_KEY_ANIMATION, 1) != 0,
    .paused = prv_read_int_or(PERSIST_KEY_PAUSED, 0) != 0,
    .battery_saver = (BatterySaver)prv_read_int_or(PERSIST_KEY_BATTERY_SAVER,
                                                   BATTERY_SAVER_WHEN_LOW),
    .show_heart_rate = prv_read_int_or(PERSIST_KEY_HEART_RATE, 1) != 0,
  };
  prv_sanitize_settings(&s_settings);
}

static void prv_save_settings(void) {
  persist_write_int(PERSIST_KEY_STEP_GOAL, s_settings.step_goal);
  persist_write_int(PERSIST_KEY_CAT_BREED, s_settings.cat_breed);
  persist_write_int(PERSIST_KEY_DIFFICULTY, s_settings.difficulty);
  persist_write_int(PERSIST_KEY_ACTIVE_START, s_settings.active_start);
  persist_write_int(PERSIST_KEY_ACTIVE_END, s_settings.active_end);
  persist_write_int(PERSIST_KEY_ANIMATION, s_settings.animate_every_minute);
  persist_write_int(PERSIST_KEY_PAUSED, s_settings.paused);
  persist_write_int(PERSIST_KEY_BATTERY_SAVER, s_settings.battery_saver);
  persist_write_int(PERSIST_KEY_HEART_RATE, s_settings.show_heart_rate);
}

// Data written by 1.x can hold garbage settings and a goal cached at 30x the
// real average; drop the cache so today's goal is recomputed.
static void prv_migrate_storage(void) {
  if (prv_read_int_or(PERSIST_KEY_SCHEMA_VERSION, 1) >= SCHEMA_VERSION) {
    return;
  }
  persist_delete(PERSIST_KEY_CACHED_GOAL);
  persist_delete(PERSIST_KEY_CACHED_GOAL_DAY);
  persist_write_int(PERSIST_KEY_SCHEMA_VERSION, SCHEMA_VERSION);
}

// --- Days -------------------------------------------------------------------

static int prv_day_key(time_t t) {
  struct tm *tm_info = localtime(&t);
  return tm_info->tm_year * 400 + tm_info->tm_yday;
}

// Local midnight `offset` days away from the day that starts at `midnight`.
static time_t prv_shift_midnight(time_t midnight, int offset) {
  // Aim for noon so a DST change can't land us in the neighbouring day.
  const time_t noon = midnight + offset * SECONDS_PER_DAY + 12 * SECONDS_PER_HOUR;
  struct tm *tm_info = localtime(&noon);
  return noon - (tm_info->tm_hour * SECONDS_PER_HOUR + tm_info->tm_min * SECONDS_PER_MINUTE
                 + tm_info->tm_sec);
}

static bool prv_in_rollover_grace(void) {
  return time(NULL) - time_start_of_today() < ROLLOVER_GRACE_S;
}

int game_get_day_number(void) {
  return prv_day_key(time(NULL));
}

// --- Breaks -----------------------------------------------------------------

// A break covers whole days: from the one it was switched on through the day
// before it was switched off, so it spares the day it starts and leaves the
// day it ends to count.
static bool prv_on_break(int day) {
  for (int i = 0; i < BREAKS_KEPT; i++) {
    const bool still_on = i == 0 && s_settings.paused;
    if (s_break_from[i] >= 0 && day >= s_break_from[i]
        && (still_on || day <= s_break_through[i])) {
      return true;
    }
  }
  return false;
}

// Switched on again before the last break's days were all judged, a break
// carries that one on so they stay covered. Otherwise the last one moves down
// the list, unless it covered no day at all.
static void prv_switch_break(bool on) {
  if (on) {
    if (s_break_from[0] < 0
        || s_break_through[0] < prv_read_int_or(PERSIST_KEY_LAST_EVAL_DAY, -1)) {
      if (s_break_from[0] >= 0 && s_break_from[0] <= s_break_through[0]) {
        for (int i = BREAKS_KEPT - 1; i > 0; i--) {
          s_break_from[i] = s_break_from[i - 1];
          s_break_through[i] = s_break_through[i - 1];
        }
      }
      s_break_from[0] = game_get_day_number();
    }
    s_break_through[0] = -1;
  } else {
    s_break_through[0] = prv_day_key(prv_shift_midnight(time_start_of_today(), -1));
  }
  for (int i = 0; i < BREAKS_KEPT; i++) {
    persist_write_int(BREAK_FROM_KEYS[i], s_break_from[i]);
    persist_write_int(BREAK_THROUGH_KEYS[i], s_break_through[i]);
  }
}

// --- Goal -------------------------------------------------------------------

static int32_t prv_round_goal(int32_t steps) {
  const int32_t goal = ((steps + 50) / 100) * 100;
  return goal < MIN_AUTO_GOAL ? MIN_AUTO_GOAL : (goal > MAX_STEP_GOAL ? MAX_STEP_GOAL : goal);
}

// The Health app's baseline: the average full-day total across the week.
static int32_t prv_resolve_auto_goal(void) {
  const time_t start = time_start_of_today();
  const time_t end = start + SECONDS_PER_DAY;
  const HealthServiceAccessibilityMask mask = health_service_metric_averaged_accessible(
      HealthMetricStepCount, start, end, HealthServiceTimeScopeDaily);
  if (mask & HealthServiceAccessibilityMaskAvailable) {
    const HealthValue average = health_service_sum_averaged(
        HealthMetricStepCount, start, end, HealthServiceTimeScopeDaily);
    if (average > 0) {
      return prv_round_goal(average);
    }
  }
  return prv_read_int_or(PERSIST_KEY_CACHED_GOAL, DEFAULT_STEP_GOAL);
}

static bool prv_is_weekend(time_t day_start) {
  // Midday, so a DST change can't tip us into the neighbouring day.
  const time_t midday = day_start + 12 * SECONDS_PER_HOUR;
  struct tm *tm_info = localtime(&midday);
  return tm_info->tm_wday == 0 || tm_info->tm_wday == 6;
}

static int32_t prv_median(int32_t *values, int count) {
  for (int i = 1; i < count; i++) {
    const int32_t value = values[i];
    int j = i - 1;
    while (j >= 0 && values[j] > value) {
      values[j + 1] = values[j];
      j--;
    }
    values[j + 1] = value;
  }
  return count % 2 ? values[count / 2] : (values[count / 2 - 1] + values[count / 2]) / 2;
}

static int prv_smart_level(void) {
  return prv_read_int_or(PERSIST_KEY_SMART_LEVEL, 0);
}

static void prv_nudge_smart_level(int delta) {
  const int level = prv_smart_level() + delta;
  persist_write_int(PERSIST_KEY_SMART_LEVEL, level < SMART_LEVEL_MIN ? SMART_LEVEL_MIN
                                           : (level > SMART_LEVEL_MAX ? SMART_LEVEL_MAX : level));
}

// The goal for the day starting at `day_start`: a little under a typical day
// before it (weekends judged against weekends), asking a bit more after each
// goal hit and easing off after misses.
static int32_t prv_smart_goal(time_t day_start) {
  int32_t same_kind[SMART_HISTORY_DAYS];
  int32_t any_kind[SMART_HISTORY_DAYS];
  int same_count = 0;
  int any_count = 0;
  const bool weekend = prv_is_weekend(day_start);
  for (int offset = 1; offset <= SMART_HISTORY_DAYS; offset++) {
    const time_t start = prv_shift_midnight(day_start, -offset);
    const time_t end = prv_shift_midnight(day_start, 1 - offset);
    // Days on a break say nothing about a typical day.
    if (prv_on_break(prv_day_key(start))
        || !(health_service_metric_accessible(HealthMetricStepCount, start, end)
             & HealthServiceAccessibilityMaskAvailable)) {
      continue;
    }
    const int32_t steps = (int32_t)health_service_sum(HealthMetricStepCount, start, end);
    if (steps < SMART_WORN_STEPS) {
      continue;
    }
    any_kind[any_count++] = steps;
    if (prv_is_weekend(start) == weekend) {
      same_kind[same_count++] = steps;
    }
  }

  int32_t typical;
  if (same_count >= SMART_SAME_KIND_DAYS) {
    typical = prv_median(same_kind, same_count);
  } else if (any_count >= SMART_MIN_DAYS) {
    typical = prv_median(any_kind, any_count);
  } else {
    return prv_resolve_auto_goal();
  }
  return prv_round_goal(typical * (90 + 5 * prv_smart_level()) / 100);
}

// Today's goal is fixed once the day has rolled over, so it can't drift as
// the history updates.
static int32_t prv_goal_for_today(bool day_settled) {
  const int today = game_get_day_number();
  const bool cached_today = prv_read_int_or(PERSIST_KEY_CACHED_GOAL_DAY, -1) == today
                            && persist_exists(PERSIST_KEY_CACHED_GOAL);
  if (cached_today && !s_goal_stale) {
    return persist_read_int(PERSIST_KEY_CACHED_GOAL);
  }
  const int32_t goal = s_settings.step_goal > 0 ? s_settings.step_goal
                                                : prv_smart_goal(time_start_of_today());
  if (day_settled) {
    // Only a new day moves the old goal into the trend's comparison; redoing
    // today's after a settings change keeps yesterday's there.
    if (!cached_today && persist_exists(PERSIST_KEY_CACHED_GOAL)) {
      persist_write_int(PERSIST_KEY_PREVIOUS_GOAL, persist_read_int(PERSIST_KEY_CACHED_GOAL));
    }
    persist_write_int(PERSIST_KEY_CACHED_GOAL, goal);
    persist_write_int(PERSIST_KEY_CACHED_GOAL_DAY, today);
    s_goal_stale = false;
  }
  return goal;
}

static int8_t prv_goal_trend(int32_t goal) {
  if (s_settings.step_goal > 0 || !persist_exists(PERSIST_KEY_PREVIOUS_GOAL)) {
    return 0;
  }
  const int32_t previous = persist_read_int(PERSIST_KEY_PREVIOUS_GOAL);
  return goal > previous ? 1 : (goal < previous ? -1 : 0);
}

// The goal a finished day was played against. Days the face never showed get
// the goal it would have shown then.
static int32_t prv_goal_for_day(int day, time_t day_start) {
  if (prv_read_int_or(PERSIST_KEY_CACHED_GOAL_DAY, -1) == day
      && persist_exists(PERSIST_KEY_CACHED_GOAL)) {
    return persist_read_int(PERSIST_KEY_CACHED_GOAL);
  }
  return s_settings.step_goal > 0 ? s_settings.step_goal : prv_smart_goal(day_start);
}

static int32_t prv_survival_steps(int32_t goal) {
  return s_settings.difficulty == DIFFICULTY_FORGIVING ? goal / 2 : goal;
}

static void prv_invalidate_goal_cache(void) {
  s_goal_stale = true;
}

// --- Cats -------------------------------------------------------------------

static void prv_set_cat_count(int count) {
  s_state.cat_count = count < 0 ? 0 : (count > MAX_CATS ? MAX_CATS : count);
  s_state.is_dead = s_state.cat_count == 0;
  persist_write_int(PERSIST_KEY_CAT_COUNT, s_state.cat_count);
  persist_write_bool(PERSIST_KEY_IS_DEAD, s_state.is_dead);
}

static void prv_revive(int day) {
  prv_set_cat_count(1);
  persist_write_int(PERSIST_KEY_REVIVED_DAY, day);
}

static void prv_reward_day(int day) {
  if (prv_read_int_or(PERSIST_KEY_LAST_REWARD_DAY, -1) >= day || s_state.cat_count >= MAX_CATS) {
    return;
  }
  prv_set_cat_count(s_state.cat_count + 1);
  persist_write_int(PERSIST_KEY_LAST_REWARD_DAY, day);
}

static void prv_set_streak(int days) {
  if (days != s_streak) {
    s_streak = days;
    persist_write_int(PERSIST_KEY_STREAK, days);
  }
}

// --- Overnight news ---------------------------------------------------------

static const int STREAK_MILESTONES[] = { 7, 30, 100, 365 };

static void prv_set_news(GameNews news, int value) {
  s_state.news = news;
  s_state.news_value = value;
  if (news == GAME_NEWS_NONE) {
    // The three are written together, so they go together.
    if (persist_exists(PERSIST_KEY_NEWS)) {
      persist_delete(PERSIST_KEY_NEWS);
      persist_delete(PERSIST_KEY_NEWS_VALUE);
      persist_delete(PERSIST_KEY_NEWS_DAY);
    }
    return;
  }
  persist_write_int(PERSIST_KEY_NEWS, news);
  persist_write_int(PERSIST_KEY_NEWS_VALUE, value);
  persist_write_int(PERSIST_KEY_NEWS_DAY, game_get_day_number());
}

// The biggest change since the cats were last seen: cats that left, the last
// one leaving, one coming back or joining, else a run reaching a milestone.
static void prv_note_overnight_news(int cats_before, int streak_before) {
  const int cats = s_state.cat_count;
  if (cats < cats_before) {
    prv_set_news(cats == 0 ? GAME_NEWS_GONE : GAME_NEWS_LOST, cats_before - cats);
    return;
  }
  if (cats > cats_before) {
    prv_set_news(cats_before == 0 ? GAME_NEWS_BACK : GAME_NEWS_JOINED, 0);
    return;
  }
  for (unsigned i = 0; i < ARRAY_LENGTH(STREAK_MILESTONES); i++) {
    if (streak_before < STREAK_MILESTONES[i] && s_streak >= STREAK_MILESTONES[i]) {
      prv_set_news(GAME_NEWS_STREAK, s_streak);
      return;
    }
  }
  prv_set_news(GAME_NEWS_NONE, 0);
}

static void prv_load_news(void) {
  const int32_t news = prv_read_int_or(PERSIST_KEY_NEWS, GAME_NEWS_NONE);
  if (news > GAME_NEWS_NONE && news < NUM_GAME_NEWS
      && prv_read_int_or(PERSIST_KEY_NEWS_DAY, -1) == game_get_day_number()) {
    s_state.news = (GameNews)news;
    s_state.news_value = prv_read_int_or(PERSIST_KEY_NEWS_VALUE, 0);
  }
}

// --- Daily judgment ---------------------------------------------------------

// Steps walked on a finished day, or -1 if nothing is known about it. Health
// keeps daily totals whether or not this face was running; the snapshot only
// covers the part of the day the face saw, so on its own it's a lower bound
// and `*complete` stays false.
static int32_t prv_steps_for_day(int day, time_t start, time_t end, int snapshot_day,
                                 bool *complete) {
  int32_t steps = -1;
  *complete = false;
  if (health_service_metric_accessible(HealthMetricStepCount, start, end)
      & HealthServiceAccessibilityMaskAvailable) {
    steps = (int32_t)health_service_sum(HealthMetricStepCount, start, end);
    *complete = true;
  }
  if (day == snapshot_day && persist_exists(PERSIST_KEY_LAST_DAY_STEPS)) {
    const int32_t snapshot = persist_read_int(PERSIST_KEY_LAST_DAY_STEPS);
    if (snapshot > steps) {
      steps = snapshot;
    }
  }
  return steps;
}

// A partial count can revive or reward, but only a complete one costs a cat.
static void prv_judge_day(int day, time_t day_start, int32_t steps, bool complete) {
  const int32_t goal = prv_goal_for_day(day, day_start);
  if (goal <= 0) {
    return;
  }
  prv_set_streak(steps >= goal ? s_streak + 1 : 0);
  // Not a single step: the watch was off the wrist all day, or Health was
  // off. That ends a run but costs no cat, and leaves the smart goal alone.
  if (steps == 0) {
    return;
  }
  if (s_state.is_dead) {
    if (steps < RESURRECTION_STEPS) {
      return;
    }
    prv_revive(day);
  }
  const bool smart = s_settings.step_goal == 0;
  if (steps >= goal) {
    prv_reward_day(day);
    if (smart) {
      prv_nudge_smart_level(1);
    }
  } else if (complete && steps < prv_survival_steps(goal)
             && prv_read_int_or(PERSIST_KEY_REVIVED_DAY, -1) != day) {
    prv_set_cat_count(s_state.cat_count - 1);
    if (smart) {
      prv_nudge_smart_level(-1);
    }
  }
}

// Judges every finished day since the last evaluation, oldest first.
// Safe to call repeatedly; guarded by the persisted last-evaluated day.
static void prv_on_day_change(void) {
  const int today = game_get_day_number();
  const int last_eval = prv_read_int_or(PERSIST_KEY_LAST_EVAL_DAY, -1);

  s_current_day = today;
  if (last_eval == today) {
    return;
  }

  // Nothing to judge on the very first run.
  if (last_eval >= 0) {
    const int cats_before = s_state.cat_count;
    const int streak_before = s_streak;
    const time_t today_start = time_start_of_today();
    // Days before the week caught up on went unseen, so no run spans them,
    // unless a break covered them. The face was off, so nobody switched it.
    const int unseen = prv_day_key(prv_shift_midnight(today_start, -MAX_CATCHUP_DAYS - 1));
    if (last_eval <= unseen && !prv_on_break(unseen)) {
      prv_set_streak(0);
    }
    for (int offset = -MAX_CATCHUP_DAYS; offset < 0; offset++) {
      const time_t start = prv_shift_midnight(today_start, offset);
      const int day = prv_day_key(start);
      if (day < last_eval || prv_on_break(day)) {
        continue;
      }
      const time_t end = prv_shift_midnight(today_start, offset + 1);
      bool complete;
      const int32_t steps = prv_steps_for_day(day, start, end, last_eval, &complete);
      if (steps >= 0) {
        prv_judge_day(day, start, steps, complete);
      } else {
        prv_set_streak(0);
      }
    }
    prv_note_overnight_news(cats_before, streak_before);
  }

  persist_write_int(PERSIST_KEY_LAST_EVAL_DAY, today);
  persist_write_int(PERSIST_KEY_LAST_DAY_STEPS, 0);
  s_last_persisted_steps = 0;
}

// --- Live state -------------------------------------------------------------

// Active minutes between midnight and `minute` into the day.
static int prv_active_minutes_by(int minute) {
  const int start = s_settings.active_start * 60;
  const int end = s_settings.active_end * 60;
  if (start < end) {
    return minute <= start ? 0 : (minute >= end ? end - start : minute - start);
  }
  // Hours that run past midnight: from midnight to the end, then from the
  // start on. Equal hours make that the whole day.
  return (minute < end ? minute : end) + (minute > start ? minute - start : 0);
}

static float prv_get_pace_fraction(void) {
  time_t now = time(NULL);
  struct tm *tm_info = localtime(&now);
  return (float)prv_active_minutes_by(tm_info->tm_hour * 60 + tm_info->tm_min)
       / (float)prv_active_minutes_by(MINUTES_PER_DAY);
}

// The cat's mood follows how the day is going against the steps it needs.
static PetState prv_pace_state(void) {
  s_state.expected_steps = (int32_t)((float)s_state.survival_steps * prv_get_pace_fraction());
  // Without a step count the cats can't tell you're behind, and on a break
  // they don't ask; either way they just sit.
  if (s_state.health_off || s_state.on_break) {
    return PET_STATE_LAZY;
  }
  if (s_state.expected_steps <= 0 || s_state.steps >= s_state.expected_steps) {
    return PET_STATE_ENERGETIC;
  }
  if (s_state.steps * 5 >= s_state.expected_steps * 4) {
    return PET_STATE_LAZY;
  }
  return PET_STATE_DISTRESSED;
}

static PetState prv_resolve_pet_state(void) {
  if (s_state.is_charging) {
    return PET_STATE_CHARGING;
  }
  if (s_state.is_low_battery) {
    return PET_STATE_LOW_BATTERY;
  }
  if (s_state.is_dead) {
    return PET_STATE_DEAD;
  }
  if (s_state.is_sleeping) {
    return PET_STATE_SLEEPING;
  }
  return s_state.pace_state;
}

// Health hides nothing from a face when tracking is off; it just counts no
// steps. Nothing today after silent days, or a refusal, is as close as we get.
static bool prv_health_seems_off(void) {
  if (s_state.steps > 0) {
    return false;
  }
  const time_t today_start = time_start_of_today();
  if (health_service_metric_accessible(HealthMetricStepCount, today_start, time(NULL))
      & HealthServiceAccessibilityMaskNoPermission) {
    return true;
  }
  const int today = game_get_day_number();
  if (s_quiet_history_day != today) {
    const time_t start = prv_shift_midnight(today_start, -QUIET_DAYS);
    s_quiet_history = !(health_service_metric_accessible(HealthMetricStepCount, start, today_start)
                        & HealthServiceAccessibilityMaskAvailable)
                      || health_service_sum(HealthMetricStepCount, start, today_start) <= 0;
    s_quiet_history_day = today;
  }
  return s_quiet_history;
}

// Health's filtered heart rate, which it keeps for at most 15 minutes; 0
// without one (no sensor, off the wrist, or not allowed). Reading it never
// asks the sensor for more.
static int prv_heart_rate(void) {
  const time_t now = time(NULL);
  if (!(health_service_metric_accessible(HealthMetricHeartRateBPM, now, now)
        & HealthServiceAccessibilityMaskAvailable)) {
    return 0;
  }
  const HealthValue bpm = health_service_peek_current_value(HealthMetricHeartRateBPM);
  return bpm > 0 && bpm < 256 ? (int)bpm : 0;
}

static bool prv_crossed(int32_t before, int32_t after, int32_t line) {
  return before < line && after >= line;
}

static void prv_update_snapshot(void) {
  const int32_t steps = s_state.steps;
  const int32_t before = s_last_persisted_steps;
  if (steps <= before) {
    return;
  }
  if (steps - before >= SNAPSHOT_STEP_DELTA
      || prv_crossed(before, steps, s_state.survival_steps)
      || prv_crossed(before, steps, s_state.step_goal)) {
    persist_write_int(PERSIST_KEY_LAST_DAY_STEPS, steps);
    s_last_persisted_steps = steps;
  }
}

void game_update(void) {
  const int today = game_get_day_number();
  if (today != s_current_day && !prv_in_rollover_grace()) {
    prv_on_day_change();
  }
  const bool day_settled = today == s_current_day;

  s_state.steps = (int32_t)health_service_sum_today(HealthMetricStepCount);
  s_state.health_off = prv_health_seems_off();
  s_state.step_goal = prv_goal_for_today(day_settled);
  s_state.goal_trend = prv_goal_trend(s_state.step_goal);
  s_state.survival_steps = prv_survival_steps(s_state.step_goal);

  s_state.is_sleeping = (health_service_peek_current_activities() & HealthActivitySleep) != 0;
  const BatteryChargeState battery = battery_state_service_peek();
  s_state.is_charging = battery.is_plugged || battery.is_charging;
  // Older watches report charge in 10% steps, so "below 10" would mean empty.
  s_state.is_low_battery = battery.charge_percent <= LOW_BATTERY_THRESHOLD;
  s_state.saving_battery = s_settings.battery_saver == BATTERY_SAVER_ALWAYS
                           || (s_settings.battery_saver == BATTERY_SAVER_WHEN_LOW
                               && !s_state.is_charging
                               && battery.charge_percent <= SAVER_LOW_PERCENT);
  s_state.heart_rate = s_settings.show_heart_rate ? prv_heart_rate() : 0;

  // On a break no cat comes back or joins.
  s_state.on_break = s_settings.paused;
  if (day_settled) {
    prv_update_snapshot();
    if (!s_state.on_break && s_state.is_dead && s_state.steps >= RESURRECTION_STEPS) {
      prv_revive(today);
    }
    if (!s_state.on_break && !s_state.is_dead && s_state.steps >= s_state.step_goal) {
      prv_reward_day(today);
    }
  }

  if (s_state.is_dead) {
    s_state.resurrection_progress = s_state.steps;
    s_state.progress = (float)s_state.steps / (float)RESURRECTION_STEPS;
  } else {
    s_state.resurrection_progress = 0;
    s_state.progress = s_state.step_goal > 0 ? (float)s_state.steps / (float)s_state.step_goal : 0.0f;
  }
  if (s_state.progress > 1.0f) {
    s_state.progress = 1.0f;
  }

  s_state.streak = s_streak + (!s_state.on_break && s_state.step_goal > 0
                               && s_state.steps >= s_state.step_goal);
  s_state.pace_state = prv_pace_state();
  s_state.pet_state = prv_resolve_pet_state();
}

void game_init(void) {
  prv_migrate_storage();
  prv_load_settings();
  memset(&s_state, 0, sizeof(s_state));
  s_state.resurrection_goal = RESURRECTION_STEPS;
  s_goal_stale = false;
  s_quiet_history_day = -1;
  s_streak = prv_read_int_or(PERSIST_KEY_STREAK, 0);
  if (s_streak < 0) {
    s_streak = 0;
  }
  for (int i = 0; i < BREAKS_KEPT; i++) {
    s_break_from[i] = prv_read_int_or(BREAK_FROM_KEYS[i], -1);
    s_break_through[i] = prv_read_int_or(BREAK_THROUGH_KEYS[i], -1);
  }

  int cats = 1;
  if (persist_exists(PERSIST_KEY_CAT_COUNT)) {
    cats = persist_read_int(PERSIST_KEY_CAT_COUNT);
  } else if (persist_exists(PERSIST_KEY_IS_DEAD) && persist_read_bool(PERSIST_KEY_IS_DEAD)) {
    cats = 0;
  }
  prv_set_cat_count(cats);

  s_last_persisted_steps = prv_read_int_or(PERSIST_KEY_LAST_DAY_STEPS, 0);
  prv_load_news();

  // Leave s_current_day at -1 so the first game_update() evaluates any
  // missed midnight rollover (e.g. watchface was not running at midnight).
  s_current_day = -1;
  game_update();
}

void game_deinit(void) {
}

bool game_on_settings_received(DictionaryIterator *iter) {
  GameSettings next = s_settings;
  int32_t value;
  bool found = false;

  if (message_int(iter, MESSAGE_KEY_StepGoal, &value)) {
    next.step_goal = value;
    found = true;
  }
  if (message_int(iter, MESSAGE_KEY_CatBreed, &value)) {
    next.cat_breed = (CatBreed)value;
    found = true;
  }
  if (message_int(iter, MESSAGE_KEY_Difficulty, &value)) {
    next.difficulty = (Difficulty)value;
    found = true;
  }
  if (message_int(iter, MESSAGE_KEY_ActiveStart, &value)) {
    next.active_start = value;
    found = true;
  }
  if (message_int(iter, MESSAGE_KEY_ActiveEnd, &value)) {
    next.active_end = value;
    found = true;
  }
  if (message_int(iter, MESSAGE_KEY_Animation, &value)) {
    next.animate_every_minute = value != 0;
    found = true;
  }
  if (message_int(iter, MESSAGE_KEY_Paused, &value)) {
    next.paused = value != 0;
    found = true;
  }
  if (message_int(iter, MESSAGE_KEY_BatterySaver, &value)) {
    next.battery_saver = (BatterySaver)value;
    found = true;
  }
  if (message_int(iter, MESSAGE_KEY_HeartRate, &value)) {
    next.show_heart_rate = value != 0;
    found = true;
  }
  // Weather updates arrive every half hour; saving settings and redoing
  // today's goal for each would be wasted work.
  if (!found) {
    return false;
  }

  prv_sanitize_settings(&next);
  // Every save sends every setting; only a change starts or ends a break.
  if (next.paused != s_settings.paused) {
    prv_switch_break(next.paused);
  }
  s_settings = next;
  prv_save_settings();
  prv_invalidate_goal_cache();
  game_update();
  return true;
}

void game_read_news(void) {
  if (s_state.news != GAME_NEWS_NONE) {
    prv_set_news(GAME_NEWS_NONE, 0);
  }
}

const GameSettings *game_get_settings(void) {
  return &s_settings;
}

const GameState *game_get_state(void) {
  return &s_state;
}
