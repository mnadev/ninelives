// Host-side tests for the NineLives game rules in src/c/game.c.
// Run with tests/run.sh.
#include "check.h"
#include "game.h"

static const time_t *prv_days(void) {
  static time_t days[6];
  for (int i = 0; i < 6; i++) {
    days[i] = shim_day(2026, 6, 1 + i);
  }
  return days;
}

static void prv_use_fixed_goal(int32_t goal) {
  persist_write_int(PERSIST_KEY_STEP_GOAL, goal);
}

// --- Settings -------------------------------------------------------------

// Clay sends select and input values as strings.
static void test_settings_sent_as_strings_are_parsed(void) {
  game_init();

  DictionaryIterator iter;
  shim_dict_reset(&iter);
  shim_dict_add_cstring(&iter, MESSAGE_KEY_StepGoal, "8000");
  shim_dict_add_cstring(&iter, MESSAGE_KEY_CatBreed, "2");
  shim_dict_add_cstring(&iter, MESSAGE_KEY_Difficulty, "0");
  shim_dict_add_cstring(&iter, MESSAGE_KEY_ActiveStart, "9");
  shim_dict_add_cstring(&iter, MESSAGE_KEY_ActiveEnd, "21");
  CHECK(game_on_settings_received(&iter));

  const GameSettings *settings = game_get_settings();
  CHECK_EQ(settings->step_goal, 8000);
  CHECK_EQ(settings->cat_breed, CAT_BREED_SIAMESE);
  CHECK_EQ(settings->difficulty, DIFFICULTY_FORGIVING);
  CHECK_EQ(settings->active_start, 9);
  CHECK_EQ(settings->active_end, 21);
  CHECK_EQ(game_get_state()->step_goal, 8000);
}

static void test_settings_sent_as_integers_are_parsed(void) {
  game_init();

  DictionaryIterator iter;
  shim_dict_reset(&iter);
  shim_dict_add_int32(&iter, MESSAGE_KEY_StepGoal, 6500);
  shim_dict_add_uint8(&iter, MESSAGE_KEY_CatBreed, 3);
  shim_dict_add_uint8(&iter, MESSAGE_KEY_Difficulty, 0);
  game_on_settings_received(&iter);

  const GameSettings *settings = game_get_settings();
  CHECK_EQ(settings->step_goal, 6500);
  CHECK_EQ(settings->cat_breed, CAT_BREED_VOID);
  CHECK_EQ(settings->difficulty, DIFFICULTY_FORGIVING);
}

// Version 1.x stored the raw string bytes of the goal as a number.
static void test_garbage_goal_saved_by_old_version_falls_back_to_auto(void) {
  persist_write_int(PERSIST_KEY_STEP_GOAL, 808464440);
  shim_set_average_daily_steps(7300);
  game_init();
  CHECK_EQ(game_get_settings()->step_goal, 0);
  CHECK_EQ(game_get_state()->step_goal, 7300);
}

// --- Goal -----------------------------------------------------------------

static void test_auto_goal_is_the_average_daily_total(void) {
  shim_set_average_daily_steps(7300);
  game_init();
  CHECK_EQ(game_get_state()->step_goal, 7300);
}

// Version 1.x cached 30x the average as today's goal.
static void test_goal_cached_by_old_version_is_recomputed(void) {
  const time_t *day = prv_days();
  shim_set_now(day[0], 12, 0, 0);
  persist_write_int(PERSIST_KEY_CACHED_GOAL, 219000);
  persist_write_int(PERSIST_KEY_CACHED_GOAL_DAY, game_get_day_number());
  shim_set_average_daily_steps(7300);
  game_init();
  CHECK_EQ(game_get_state()->step_goal, 7300);
}

// --- Daily judgment -------------------------------------------------------

static void test_first_run_starts_with_one_cat(void) {
  const time_t *day = prv_days();
  shim_set_now(day[0], 12, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->cat_count, 1);
  CHECK(!game_get_state()->is_dead);
}

// Steps walked while another app or face was open still count.
static void test_finished_day_is_judged_on_its_health_total(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  shim_set_now(day[0], 10, 0, 0);
  shim_set_day_steps(day[0], 2000);
  game_init();

  shim_set_day_steps(day[0], 9000);
  shim_set_day_steps(day[1], 300);
  shim_set_now(day[1], 8, 0, 0);
  game_init();

  CHECK(!game_get_state()->is_dead);
  CHECK_EQ(game_get_state()->cat_count, 2);
}

static void test_each_failed_day_while_away_costs_a_cat(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  persist_write_int(PERSIST_KEY_CAT_COUNT, 3);
  shim_set_now(day[0], 23, 0, 0);
  shim_set_day_steps(day[0], 9000);
  game_init();

  shim_set_day_steps(day[1], 500);
  shim_set_day_steps(day[2], 500);
  shim_set_day_steps(day[3], 100);
  shim_set_now(day[3], 9, 0, 0);
  game_init();

  CHECK_EQ(game_get_state()->cat_count, 1);
}

static void test_days_away_that_meet_the_goal_earn_cats(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  shim_set_now(day[0], 9, 0, 0);
  shim_set_day_steps(day[0], 1000);
  game_init();

  shim_set_day_steps(day[0], 9000);
  shim_set_day_steps(day[1], 9000);
  shim_set_day_steps(day[2], 100);
  shim_set_now(day[2], 9, 0, 0);
  game_init();

  CHECK_EQ(game_get_state()->cat_count, 3);
}

// Around midnight Health can briefly report yesterday's total as today's.
static void test_stale_steps_right_after_midnight_do_not_earn_a_cat(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  shim_set_now(day[0], 23, 59, 0);
  shim_set_day_steps(day[0], 9000);
  game_init();
  CHECK_EQ(game_get_state()->cat_count, 2);

  shim_set_now(day[1], 0, 0, 30);
  shim_set_day_steps(day[1], 9000);
  game_update();
  CHECK_EQ(game_get_state()->cat_count, 2);

  shim_set_now(day[1], 0, 2, 0);
  shim_set_day_steps(day[1], 0);
  game_update();
  CHECK_EQ(game_get_state()->cat_count, 2);
}

// A cat brought back mid-day is not judged on the day it spent dead.
static void test_revival_day_is_not_held_against_the_cat(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  persist_write_int(PERSIST_KEY_CAT_COUNT, 0);
  shim_set_now(day[0], 8, 0, 0);
  shim_set_day_steps(day[0], 200);
  game_init();
  CHECK(game_get_state()->is_dead);

  shim_set_now(day[0], 10, 0, 0);
  shim_set_day_steps(day[0], 1200);
  game_update();
  CHECK_EQ(game_get_state()->cat_count, 1);

  shim_set_day_steps(day[0], 3000);
  shim_set_day_steps(day[1], 100);
  shim_set_now(day[1], 9, 0, 0);
  game_init();
  CHECK(!game_get_state()->is_dead);
  CHECK_EQ(game_get_state()->cat_count, 1);
}

// Without Health's record of a day, the face's own snapshot is only a lower
// bound: it can save a cat but never cost one.
static void test_partial_snapshot_alone_never_costs_a_cat(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  shim_set_now(day[0], 10, 0, 0);
  shim_set_day_steps(day[0], 2000);
  game_init();

  shim_set_health_available(false);
  shim_set_now(day[1], 9, 0, 0);
  game_init();
  CHECK(!game_get_state()->is_dead);
  CHECK_EQ(game_get_state()->cat_count, 1);
}

static void test_day_away_with_enough_steps_revives_and_rewards(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  persist_write_int(PERSIST_KEY_CAT_COUNT, 0);
  shim_set_now(day[0], 8, 0, 0);
  shim_set_day_steps(day[0], 200);
  game_init();
  CHECK(game_get_state()->is_dead);

  shim_set_day_steps(day[0], 9000);
  shim_set_now(day[1], 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->cat_count, 2);
}

// Only the last week counts after a long absence.
static void test_days_older_than_a_week_are_not_judged(void) {
  persist_write_int(PERSIST_KEY_STEP_GOAL, 8000);
  persist_write_int(PERSIST_KEY_DIFFICULTY, DIFFICULTY_FORGIVING);
  persist_write_int(PERSIST_KEY_CAT_COUNT, 3);
  shim_set_now(shim_day(2026, 6, 1), 12, 0, 0);
  game_init();

  // June 1-4 would cost every cat; June 5-11 are neither good nor bad.
  for (int d = 5; d <= 11; d++) {
    shim_set_day_steps(shim_day(2026, 6, d), 6000);
  }
  shim_set_now(shim_day(2026, 6, 12), 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->cat_count, 3);
}

static void test_new_year_rollover_judges_new_years_eve(void) {
  prv_use_fixed_goal(8000);
  const time_t eve = shim_day(2026, 12, 31);
  const time_t new_year = shim_day(2027, 1, 1);
  shim_set_now(eve, 10, 0, 0);
  shim_set_day_steps(eve, 1000);
  game_init();

  shim_set_day_steps(eve, 9000);
  shim_set_now(new_year, 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->cat_count, 2);
}

static void test_out_of_range_settings_fall_back_to_defaults(void) {
  game_init();

  DictionaryIterator iter;
  shim_dict_reset(&iter);
  shim_dict_add_cstring(&iter, MESSAGE_KEY_StepGoal, "250000");
  shim_dict_add_cstring(&iter, MESSAGE_KEY_CatBreed, "7");
  shim_dict_add_cstring(&iter, MESSAGE_KEY_Difficulty, "5");
  shim_dict_add_cstring(&iter, MESSAGE_KEY_ActiveStart, "30");
  shim_dict_add_cstring(&iter, MESSAGE_KEY_ActiveEnd, "0");
  game_on_settings_received(&iter);

  const GameSettings *settings = game_get_settings();
  CHECK_EQ(settings->step_goal, 0);
  CHECK_EQ(settings->cat_breed, CAT_BREED_ORANGE);
  CHECK_EQ(settings->difficulty, DIFFICULTY_STRICT);
  CHECK_EQ(settings->active_start, DEFAULT_ACTIVE_START);
  CHECK_EQ(settings->active_end, DEFAULT_ACTIVE_END);
}

// Night shifts: 10 PM to 6 AM is a real choice, not a typo.
static void test_active_hours_can_cross_midnight(void) {
  game_init();

  DictionaryIterator iter;
  shim_dict_reset(&iter);
  shim_dict_add_cstring(&iter, MESSAGE_KEY_ActiveStart, "22");
  shim_dict_add_cstring(&iter, MESSAGE_KEY_ActiveEnd, "6");
  game_on_settings_received(&iter);

  CHECK_EQ(game_get_settings()->active_start, 22);
  CHECK_EQ(game_get_settings()->active_end, 6);
}

// A weather update must not take the settings path, which saves settings and
// redoes today's goal.
static void test_weather_only_message_leaves_game_settings_alone(void) {
  game_init();
  persist_delete(PERSIST_KEY_ANIMATION);

  DictionaryIterator iter;
  shim_dict_reset(&iter);
  shim_dict_add_int32(&iter, MESSAGE_KEY_WeatherTemp, 97);
  CHECK(!game_on_settings_received(&iter));

  CHECK(!persist_exists(PERSIST_KEY_ANIMATION));
}

static void test_scene_animates_every_minute_unless_turned_off(void) {
  game_init();
  CHECK(game_get_settings()->animate_every_minute);

  DictionaryIterator iter;
  shim_dict_reset(&iter);
  shim_dict_add_cstring(&iter, MESSAGE_KEY_Animation, "0");
  game_on_settings_received(&iter);
  CHECK(!game_get_settings()->animate_every_minute);

  game_init();
  CHECK(!game_get_settings()->animate_every_minute);
}

// --- Smart goal ------------------------------------------------------------

// Gives each of the `count` days before `today` the same step total.
static void prv_fill_days(time_t today, int count, int32_t steps) {
  for (int i = 1; i <= count; i++) {
    shim_set_day_steps(today - i * SECONDS_PER_DAY, steps);
  }
}

// June 15, 2026 is a Monday.
static void test_smart_goal_starts_a_little_under_your_typical_day(void) {
  const time_t monday = shim_day(2026, 6, 15);
  prv_fill_days(monday, 28, 8000);
  shim_set_now(monday, 12, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->step_goal, 7200);
}

static void test_smart_goal_ignores_days_without_the_watch(void) {
  const time_t monday = shim_day(2026, 6, 15);
  for (int i = 1; i <= 28; i++) {
    shim_set_day_steps(monday - i * SECONDS_PER_DAY, i % 2 ? 6000 : 150);
  }
  shim_set_now(monday, 12, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->step_goal, 5400);
}

static void prv_fill_weekdays_and_weekends(time_t today, int32_t weekday, int32_t weekend) {
  for (int i = 1; i <= 28; i++) {
    const time_t day = today - i * SECONDS_PER_DAY;
    struct tm *tm_info = gmtime(&day);
    const bool is_weekend = tm_info->tm_wday == 0 || tm_info->tm_wday == 6;
    shim_set_day_steps(day, is_weekend ? weekend : weekday);
  }
}

static void test_smart_goal_judges_weekends_against_weekends(void) {
  const time_t saturday = shim_day(2026, 6, 13);
  prv_fill_weekdays_and_weekends(saturday, 10000, 4000);
  shim_set_now(saturday, 12, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->step_goal, 3600);

  shim_reset();
  const time_t monday = shim_day(2026, 6, 15);
  prv_fill_weekdays_and_weekends(monday, 10000, 4000);
  shim_set_now(monday, 12, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->step_goal, 9000);
}

static void test_smart_goal_rises_after_a_day_you_hit_it(void) {
  const time_t monday = shim_day(2026, 6, 15);
  prv_fill_days(monday, 28, 8000);
  shim_set_now(monday, 8, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->step_goal, 7200);

  shim_set_day_steps(monday, 7500);
  shim_set_now(monday + SECONDS_PER_DAY, 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->step_goal, 7600);
  CHECK_EQ(game_get_state()->goal_trend, 1);
}

static void test_smart_goal_eases_after_a_miss(void) {
  const time_t monday = shim_day(2026, 6, 15);
  prv_fill_days(monday, 28, 8000);
  shim_set_now(monday, 8, 0, 0);
  game_init();

  shim_set_day_steps(monday, 3000);
  shim_set_now(monday + SECONDS_PER_DAY, 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->step_goal, 6800);
  CHECK_EQ(game_get_state()->goal_trend, -1);
}

// With steady days the goal settles where you actually walk.
static void test_smart_goal_settles_on_steady_days(void) {
  const time_t monday = shim_day(2026, 6, 15);
  prv_fill_days(monday, 28, 9000);
  shim_set_now(shim_day(2026, 6, 1), 12, 0, 0);
  game_init();

  shim_set_now(monday, 9, 0, 0);
  game_init();
  CHECK(game_get_state()->step_goal >= 8500);
  CHECK(game_get_state()->step_goal <= 9500);
}

// A big week can't push the goal past 110% of a typical day.
static void test_smart_goal_stops_rising_at_ten_percent_over(void) {
  const time_t monday = shim_day(2026, 6, 15);
  prv_fill_days(monday, 28, 9000);
  prv_fill_days(monday, 7, 20000);
  shim_set_now(shim_day(2026, 6, 1), 12, 0, 0);
  game_init();

  shim_set_now(monday, 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->step_goal, 9900);
}

static void test_fixed_goal_never_moves(void) {
  prv_use_fixed_goal(8000);
  const time_t start = shim_day(2026, 6, 1);
  shim_set_now(start, 12, 0, 0);
  game_init();

  const time_t monday = shim_day(2026, 6, 15);
  prv_fill_days(monday, 28, 12000);
  shim_set_now(monday, 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->step_goal, 8000);
  CHECK_EQ(game_get_state()->goal_trend, 0);
}

// Picking a new breed mid-day mustn't hide that today's goal moved.
static void test_changing_settings_keeps_the_goal_trend(void) {
  const time_t monday = shim_day(2026, 6, 15);
  prv_fill_days(monday, 28, 8000);
  shim_set_now(monday, 8, 0, 0);
  game_init();
  shim_set_day_steps(monday, 7500);
  shim_set_now(monday + SECONDS_PER_DAY, 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->goal_trend, 1);

  shim_set_now(monday + SECONDS_PER_DAY, 12, 0, 0);
  DictionaryIterator iter;
  shim_dict_reset(&iter);
  shim_dict_add_cstring(&iter, MESSAGE_KEY_CatBreed, "2");
  game_on_settings_received(&iter);
  CHECK_EQ(game_get_state()->step_goal, 7600);
  CHECK_EQ(game_get_state()->goal_trend, 1);
}

// --- Mood -----------------------------------------------------------------

// On Forgiving, half the goal keeps the cat alive, so pace is measured
// against that.
static void test_forgiving_mood_tracks_half_the_goal(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(10000);
  persist_write_int(PERSIST_KEY_DIFFICULTY, DIFFICULTY_FORGIVING);
  shim_set_now(day[0], 15, 0, 0);
  shim_set_day_steps(day[0], 3000);
  game_init();
  CHECK_EQ(game_get_state()->pet_state, PET_STATE_ENERGETIC);
}

// The step bar keeps showing pace while the cat is busy charging or asleep.
static void test_pace_is_tracked_while_charging(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  shim_set_now(day[0], 15, 0, 0);
  shim_set_day_steps(day[0], 1000);
  shim_set_battery(50, true, true);
  game_init();
  CHECK_EQ(game_get_state()->pet_state, PET_STATE_CHARGING);
  CHECK_EQ(game_get_state()->pace_state, PET_STATE_DISTRESSED);
}

// From 10 PM to 6 AM a calendar day holds 8 active hours: midnight to 6 AM
// and 10 PM to midnight.
static void test_pace_follows_active_hours_across_midnight(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  persist_write_int(PERSIST_KEY_ACTIVE_START, 22);
  persist_write_int(PERSIST_KEY_ACTIVE_END, 6);
  shim_set_day_steps(day[0], 2000);
  shim_set_now(day[0], 3, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->expected_steps, 3000);
  CHECK_EQ(game_get_state()->pet_state, PET_STATE_DISTRESSED);

  // Midday sits between the two stretches, with 6 of the 8 hours behind you.
  shim_set_day_steps(day[0], 6000);
  shim_set_now(day[0], 12, 0, 0);
  game_update();
  CHECK_EQ(game_get_state()->expected_steps, 6000);
  CHECK_EQ(game_get_state()->pet_state, PET_STATE_ENERGETIC);
}

// The same hour for From and Until wraps all the way round: all day.
static void test_matching_active_hours_mean_all_day(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  persist_write_int(PERSIST_KEY_ACTIVE_START, 9);
  persist_write_int(PERSIST_KEY_ACTIVE_END, 9);
  shim_set_day_steps(day[0], 1000);
  shim_set_now(day[0], 6, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->expected_steps, 2000);
}

// --- Battery and Health ----------------------------------------------------

// Older watches report charge in 10% steps, so 10% is the last reading before
// the empty one that comes just before low-power mode.
static void test_cat_warns_at_the_ten_percent_battery_step(void) {
  shim_set_battery(10, false, false);
  game_init();
  CHECK_EQ(game_get_state()->pet_state, PET_STATE_LOW_BATTERY);

  shim_set_battery(20, false, false);
  game_update();
  CHECK(game_get_state()->pet_state != PET_STATE_LOW_BATTERY);
}

// With tracking switched off, Health still reports days, just with no steps.
static void test_days_without_steps_suggest_health_is_off(void) {
  const time_t *day = prv_days();
  shim_set_day_steps(day[0], 0);
  shim_set_day_steps(day[1], 0);
  shim_set_day_steps(day[2], 0);
  shim_set_now(day[2], 15, 0, 0);
  game_init();
  CHECK(game_get_state()->health_off);
  CHECK(game_get_state()->pet_state != PET_STATE_DISTRESSED);
}

static void test_a_slow_start_is_not_mistaken_for_health_off(void) {
  const time_t *day = prv_days();
  shim_set_day_steps(day[1], 4000);
  shim_set_now(day[2], 9, 0, 0);
  game_init();
  CHECK(!game_get_state()->health_off);

  // Two quiet days, but steps are coming in today.
  shim_reset();
  shim_set_day_steps(day[2], 300);
  shim_set_now(day[2], 9, 0, 0);
  game_init();
  CHECK(!game_get_state()->health_off);
}

// Losing access mid-morning shows at once, not after days of silence.
static void test_denied_health_permission_is_reported(void) {
  const time_t *day = prv_days();
  shim_set_day_steps(day[1], 4000);
  shim_set_now(day[2], 7, 0, 0);
  game_init();
  CHECK(!game_get_state()->health_off);

  shim_set_health_permission(false);
  game_update();
  CHECK(game_get_state()->health_off);
}

// --- Streak ---------------------------------------------------------------

static void test_hit_days_build_a_streak(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  shim_set_now(day[0], 9, 0, 0);
  game_init();

  shim_set_day_steps(day[0], 9000);
  shim_set_day_steps(day[1], 8500);
  shim_set_day_steps(day[2], 100);
  shim_set_now(day[2], 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->streak, 2);

  // Today joins the run once its goal is met.
  shim_set_day_steps(day[2], 8000);
  game_update();
  CHECK_EQ(game_get_state()->streak, 3);
}

static void test_missed_day_ends_the_streak(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  persist_write_int(PERSIST_KEY_STREAK, 4);
  shim_set_now(day[0], 23, 0, 0);
  shim_set_day_steps(day[0], 9000);
  game_init();
  CHECK_EQ(game_get_state()->streak, 5);

  shim_set_day_steps(day[1], 3000);
  shim_set_now(day[2], 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->streak, 0);
}

// A finished day the watch counted nothing on can't be part of a run.
static void test_empty_day_ends_the_streak(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  persist_write_int(PERSIST_KEY_STREAK, 3);
  shim_set_now(day[0], 9, 0, 0);
  game_init();

  shim_set_day_steps(day[0], 0);
  shim_set_now(day[1], 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->streak, 0);
}

// Days older than the week the face catches up on are unknown: the run starts
// again from the days it can see.
static void test_long_absence_ends_the_streak(void) {
  prv_use_fixed_goal(8000);
  persist_write_int(PERSIST_KEY_STREAK, 6);
  shim_set_now(shim_day(2026, 6, 1), 12, 0, 0);
  game_init();

  for (int d = 1; d <= 11; d++) {
    shim_set_day_steps(shim_day(2026, 6, d), 9000);
  }
  shim_set_now(shim_day(2026, 6, 12), 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->streak, 7);
}

// --- Breaks ---------------------------------------------------------------

static void prv_set_break(bool on) {
  DictionaryIterator iter;
  shim_dict_reset(&iter);
  shim_dict_add_cstring(&iter, MESSAGE_KEY_Paused, on ? "1" : "0");
  CHECK(game_on_settings_received(&iter));
}

static void test_break_keeps_the_cats(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  shim_set_now(day[0], 9, 0, 0);
  game_init();
  prv_set_break(true);
  CHECK(game_get_state()->on_break);

  // A miss costs nothing and a hit earns nothing.
  shim_set_day_steps(day[0], 1000);
  shim_set_day_steps(day[1], 9000);
  shim_set_now(day[2], 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->cat_count, 1);
  CHECK(game_get_state()->on_break);
}

static void test_break_switched_on_tonight_covers_today(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  shim_set_now(day[0], 9, 0, 0);
  game_init();

  shim_set_day_steps(day[0], 1000);
  shim_set_now(day[0], 22, 0, 0);
  prv_set_break(true);
  shim_set_now(day[1], 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->cat_count, 1);
}

// Switched off just after midnight, before yesterday was judged: yesterday is
// still covered, and today counts again.
static void test_break_switched_off_this_morning_covers_yesterday(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  shim_set_now(day[0], 9, 0, 0);
  game_init();
  prv_set_break(true);

  shim_set_day_steps(day[0], 1000);
  shim_set_now(day[1], 0, 1, 0);
  game_update();
  prv_set_break(false);
  CHECK(!game_get_state()->on_break);
  shim_set_now(day[1], 0, 3, 0);
  game_update();
  CHECK_EQ(game_get_state()->cat_count, 1);

  shim_set_day_steps(day[1], 1000);
  shim_set_now(day[2], 9, 0, 0);
  game_init();
  CHECK(game_get_state()->is_dead);
}

static void test_break_freezes_the_streak(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  persist_write_int(PERSIST_KEY_STREAK, 4);
  shim_set_now(day[0], 9, 0, 0);
  game_init();
  prv_set_break(true);

  shim_set_day_steps(day[0], 9000);
  shim_set_day_steps(day[1], 1000);
  shim_set_day_steps(day[2], 9000);
  shim_set_now(day[2], 18, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->streak, 4);

  // Back from the break, today's goal counts again.
  prv_set_break(false);
  CHECK_EQ(game_get_state()->streak, 5);
}

// Away longer than the week the face catches up on, with a break on.
static void test_long_break_keeps_the_streak(void) {
  prv_use_fixed_goal(8000);
  persist_write_int(PERSIST_KEY_STREAK, 6);
  shim_set_now(shim_day(2026, 6, 1), 12, 0, 0);
  game_init();
  prv_set_break(true);

  shim_set_now(shim_day(2026, 6, 12), 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->streak, 6);
  CHECK_EQ(game_get_state()->cat_count, 1);
}

// Day numbers jump at the new year; the break's first and last days still
// cover the days between them.
static void test_break_across_new_year(void) {
  prv_use_fixed_goal(8000);
  const time_t dec30 = shim_day(2026, 12, 30);
  const time_t jan2 = shim_day(2027, 1, 2);
  shim_set_now(dec30, 10, 0, 0);
  game_init();
  prv_set_break(true);

  shim_set_day_steps(dec30, 1000);
  shim_set_day_steps(shim_day(2026, 12, 31), 1000);
  shim_set_day_steps(shim_day(2027, 1, 1), 1000);
  shim_set_now(jan2, 0, 1, 0);
  game_update();
  prv_set_break(false);
  shim_set_now(jan2, 0, 3, 0);
  game_update();
  CHECK_EQ(game_get_state()->cat_count, 1);

  shim_set_day_steps(jan2, 9000);
  shim_set_now(shim_day(2027, 1, 3), 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->cat_count, 2);
}

// Weather arrives every half hour and the settings page sends every setting
// on each save; neither may restart a break that's already on.
static void test_other_messages_leave_a_break_alone(void) {
  const time_t *day = prv_days();
  shim_set_now(day[0], 9, 0, 0);
  game_init();
  const int first_day = game_get_day_number();
  prv_set_break(true);

  shim_set_now(day[1], 9, 0, 0);
  game_init();
  DictionaryIterator iter;
  shim_dict_reset(&iter);
  shim_dict_add_int32(&iter, MESSAGE_KEY_WeatherOn, 1);
  game_on_settings_received(&iter);
  prv_set_break(true);
  CHECK(game_get_state()->on_break);
  CHECK_EQ(persist_read_int(PERSIST_KEY_PAUSE_FROM), first_day);
}

static void test_cats_rest_on_a_break(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  shim_set_now(day[0], 18, 0, 0);
  shim_set_day_steps(day[0], 100);
  game_init();
  CHECK_EQ(game_get_state()->pace_state, PET_STATE_DISTRESSED);

  prv_set_break(true);
  CHECK_EQ(game_get_state()->pace_state, PET_STATE_LAZY);

  shim_set_day_steps(day[0], 9000);
  game_update();
  CHECK_EQ(game_get_state()->cat_count, 1);
}

// June 15, 2026 is a Monday.
static void test_break_days_leave_the_smart_goal_alone(void) {
  const time_t monday = shim_day(2026, 6, 15);
  for (int i = 1; i <= 28; i++) {
    shim_set_day_steps(monday - i * SECONDS_PER_DAY, i <= 21 ? 3000 : 8000);
  }
  // Three weeks of short walks with a break on, switched off this morning.
  shim_set_now(monday - 21 * SECONDS_PER_DAY, 8, 0, 0);
  game_init();
  prv_set_break(true);
  shim_set_now(monday, 8, 0, 0);
  game_init();
  prv_set_break(false);
  CHECK_EQ(game_get_state()->step_goal, 7200);
}

// Two sick spells with days off the wrist between them: starting the second
// break mustn't let the first one's short walks back into the goal.
static void test_earlier_breaks_stay_out_of_the_smart_goal(void) {
  const time_t monday = shim_day(2026, 6, 15);
  for (int i = 1; i <= 28; i++) {
    const bool on_break = i <= 7 || (i >= 14 && i <= 21);
    shim_set_day_steps(monday - i * SECONDS_PER_DAY, on_break ? 3000 : (i >= 22 ? 8000 : 0));
  }
  shim_set_now(monday - 21 * SECONDS_PER_DAY, 9, 0, 0);
  game_init();
  prv_set_break(true);
  shim_set_now(monday - 13 * SECONDS_PER_DAY, 9, 0, 0);
  game_init();
  prv_set_break(false);
  shim_set_now(monday - 7 * SECONDS_PER_DAY, 9, 0, 0);
  game_init();
  prv_set_break(true);
  shim_set_now(monday, 9, 0, 0);
  game_init();
  prv_set_break(false);
  CHECK_EQ(game_get_state()->step_goal, 7200);
}

// The watch off the wrist all day, or Health switched off.
static void test_empty_day_costs_no_cat(void) {
  const time_t monday = shim_day(2026, 6, 15);
  prv_fill_days(monday, 28, 8000);
  shim_set_now(monday, 8, 0, 0);
  game_init();

  shim_set_day_steps(monday, 0);
  shim_set_now(monday + SECONDS_PER_DAY, 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->cat_count, 1);
  CHECK_EQ(game_get_state()->step_goal, 7200);
}

// --- Overnight news ---------------------------------------------------------

static void test_losing_a_cat_overnight_is_news(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  persist_write_int(PERSIST_KEY_CAT_COUNT, 2);
  shim_set_now(day[0], 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->news, GAME_NEWS_NONE);

  shim_set_day_steps(day[0], 1000);
  shim_set_now(day[1], 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->news, GAME_NEWS_LOST);
  CHECK_EQ(game_get_state()->news_value, 1);
}

static void test_losing_two_cats_while_away_says_how_many(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  persist_write_int(PERSIST_KEY_CAT_COUNT, 3);
  shim_set_now(day[0], 9, 0, 0);
  game_init();

  shim_set_day_steps(day[0], 1000);
  shim_set_day_steps(day[1], 2000);
  shim_set_now(day[2], 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->news, GAME_NEWS_LOST);
  CHECK_EQ(game_get_state()->news_value, 2);
}

static void test_losing_the_last_cat_is_news(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  shim_set_now(day[0], 9, 0, 0);
  game_init();

  shim_set_day_steps(day[0], 1000);
  shim_set_now(day[1], 9, 0, 0);
  game_init();
  CHECK(game_get_state()->is_dead);
  CHECK_EQ(game_get_state()->news, GAME_NEWS_GONE);
}

// Steps the face never saw live: a cat joins, or comes back, at midnight.
static void test_cat_joining_overnight_is_news(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  shim_set_now(day[0], 9, 0, 0);
  game_init();

  shim_set_day_steps(day[0], 9000);
  shim_set_now(day[1], 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->cat_count, 2);
  CHECK_EQ(game_get_state()->news, GAME_NEWS_JOINED);
}

static void test_cat_coming_back_overnight_is_news(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  persist_write_int(PERSIST_KEY_CAT_COUNT, 0);
  shim_set_now(day[0], 9, 0, 0);
  game_init();

  shim_set_day_steps(day[0], 2000);
  shim_set_now(day[1], 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->cat_count, 1);
  CHECK_EQ(game_get_state()->news, GAME_NEWS_BACK);
}

static void test_seven_day_streak_is_news(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  persist_write_int(PERSIST_KEY_CAT_COUNT, 3);
  persist_write_int(PERSIST_KEY_STREAK, 6);
  shim_set_now(day[0], 9, 0, 0);
  game_init();

  shim_set_day_steps(day[0], 9000);
  shim_set_now(day[1], 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->news, GAME_NEWS_STREAK);
  CHECK_EQ(game_get_state()->news_value, 7);
}

static void test_thirty_day_streak_is_news(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  persist_write_int(PERSIST_KEY_CAT_COUNT, 3);
  persist_write_int(PERSIST_KEY_STREAK, 29);
  shim_set_now(day[0], 9, 0, 0);
  game_init();

  shim_set_day_steps(day[0], 9000);
  shim_set_now(day[1], 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->news, GAME_NEWS_STREAK);
  CHECK_EQ(game_get_state()->news_value, 30);
}

static void test_streak_between_milestones_is_quiet(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  persist_write_int(PERSIST_KEY_CAT_COUNT, 3);
  persist_write_int(PERSIST_KEY_STREAK, 7);
  shim_set_now(day[0], 9, 0, 0);
  game_init();

  shim_set_day_steps(day[0], 9000);
  shim_set_now(day[1], 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->streak, 8);
  CHECK_EQ(game_get_state()->news, GAME_NEWS_NONE);
}

// The most important change is the news: a cat joining outranks the run
// reaching a milestone the same night.
static void test_new_cat_outranks_a_milestone(void) {
  const time_t *day = prv_days();
  prv_use_fixed_goal(8000);
  persist_write_int(PERSIST_KEY_CAT_COUNT, 2);
  persist_write_int(PERSIST_KEY_STREAK, 6);
  shim_set_now(day[0], 9, 0, 0);
  game_init();

  shim_set_day_steps(day[0], 9000);
  shim_set_now(day[1], 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->streak, 7);
  CHECK_EQ(game_get_state()->news, GAME_NEWS_JOINED);
}

static void test_reading_the_news_clears_it(void) {
  test_losing_a_cat_overnight_is_news();
  game_read_news();
  CHECK_EQ(game_get_state()->news, GAME_NEWS_NONE);
  CHECK(!persist_exists(PERSIST_KEY_NEWS));
  CHECK(!persist_exists(PERSIST_KEY_NEWS_VALUE));
  CHECK(!persist_exists(PERSIST_KEY_NEWS_DAY));

  game_init();
  CHECK_EQ(game_get_state()->news, GAME_NEWS_NONE);
}

static void test_news_survives_a_restart(void) {
  test_losing_a_cat_overnight_is_news();
  shim_set_now(prv_days()[1], 12, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->news, GAME_NEWS_LOST);
}

static void test_quiet_night_clears_old_news(void) {
  test_losing_a_cat_overnight_is_news();
  shim_set_day_steps(prv_days()[1], 0);
  shim_set_now(prv_days()[2], 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->news, GAME_NEWS_NONE);
}

static void test_no_news_on_the_first_run(void) {
  shim_set_now(prv_days()[0], 9, 0, 0);
  game_init();
  CHECK_EQ(game_get_state()->news, GAME_NEWS_NONE);
}

// --- Battery saver ----------------------------------------------------------

static void prv_set_saver(const char *value) {
  DictionaryIterator iter;
  shim_dict_reset(&iter);
  shim_dict_add_cstring(&iter, MESSAGE_KEY_BatterySaver, value);
  CHECK(game_on_settings_received(&iter));
}

static void test_saver_follows_the_setting_and_battery(void) {
  shim_set_battery(50, false, false);
  game_init();
  CHECK(!game_get_state()->saving_battery);

  // When low: at 20% or less, unless it's charging.
  shim_set_battery(20, false, false);
  game_update();
  CHECK(game_get_state()->saving_battery);
  shim_set_battery(20, true, true);
  game_update();
  CHECK(!game_get_state()->saving_battery);

  prv_set_saver("0");
  shim_set_battery(10, false, false);
  game_update();
  CHECK(!game_get_state()->saving_battery);

  prv_set_saver("2");
  shim_set_battery(90, false, false);
  game_update();
  CHECK(game_get_state()->saving_battery);
}

static void test_saver_defaults_to_when_low(void) {
  game_init();
  CHECK_EQ(game_get_settings()->battery_saver, BATTERY_SAVER_WHEN_LOW);

  persist_write_int(PERSIST_KEY_BATTERY_SAVER, 7);
  game_init();
  CHECK_EQ(game_get_settings()->battery_saver, BATTERY_SAVER_WHEN_LOW);
}

// --- Heart rate -------------------------------------------------------------

static void test_heart_rate_shows_a_recent_reading(void) {
  shim_set_heart_rate(72, true);
  game_init();
  CHECK(game_get_settings()->show_heart_rate);
  CHECK_EQ(game_get_state()->heart_rate, 72);
}

// Health keeps a reading for at most 15 minutes, then reports none: the watch
// is off the wrist.
static void test_heart_rate_hides_without_a_recent_reading(void) {
  shim_set_heart_rate(0, true);
  game_init();
  CHECK_EQ(game_get_state()->heart_rate, 0);
}

static void test_heart_rate_hides_without_a_sensor(void) {
  shim_set_heart_rate(72, false);
  game_init();
  CHECK_EQ(game_get_state()->heart_rate, 0);
}

static void test_heart_rate_hides_without_permission(void) {
  shim_set_heart_rate(72, true);
  shim_set_health_permission(false);
  game_init();
  CHECK_EQ(game_get_state()->heart_rate, 0);
}

static void test_heart_rate_hides_when_turned_off(void) {
  shim_set_heart_rate(72, true);
  game_init();

  DictionaryIterator iter;
  shim_dict_reset(&iter);
  shim_dict_add_cstring(&iter, MESSAGE_KEY_HeartRate, "0");
  CHECK(game_on_settings_received(&iter));
  CHECK_EQ(game_get_state()->heart_rate, 0);

  game_init();
  CHECK_EQ(game_get_state()->heart_rate, 0);
}

static const TestCase TESTS[] = {
  TEST_CASE(test_heart_rate_shows_a_recent_reading),
  TEST_CASE(test_heart_rate_hides_without_a_recent_reading),
  TEST_CASE(test_heart_rate_hides_without_a_sensor),
  TEST_CASE(test_heart_rate_hides_without_permission),
  TEST_CASE(test_heart_rate_hides_when_turned_off),
  TEST_CASE(test_saver_follows_the_setting_and_battery),
  TEST_CASE(test_saver_defaults_to_when_low),
  TEST_CASE(test_losing_a_cat_overnight_is_news),
  TEST_CASE(test_losing_two_cats_while_away_says_how_many),
  TEST_CASE(test_losing_the_last_cat_is_news),
  TEST_CASE(test_cat_joining_overnight_is_news),
  TEST_CASE(test_cat_coming_back_overnight_is_news),
  TEST_CASE(test_seven_day_streak_is_news),
  TEST_CASE(test_thirty_day_streak_is_news),
  TEST_CASE(test_streak_between_milestones_is_quiet),
  TEST_CASE(test_new_cat_outranks_a_milestone),
  TEST_CASE(test_reading_the_news_clears_it),
  TEST_CASE(test_news_survives_a_restart),
  TEST_CASE(test_quiet_night_clears_old_news),
  TEST_CASE(test_no_news_on_the_first_run),
  TEST_CASE(test_break_keeps_the_cats),
  TEST_CASE(test_break_switched_on_tonight_covers_today),
  TEST_CASE(test_break_switched_off_this_morning_covers_yesterday),
  TEST_CASE(test_break_freezes_the_streak),
  TEST_CASE(test_long_break_keeps_the_streak),
  TEST_CASE(test_break_across_new_year),
  TEST_CASE(test_other_messages_leave_a_break_alone),
  TEST_CASE(test_cats_rest_on_a_break),
  TEST_CASE(test_break_days_leave_the_smart_goal_alone),
  TEST_CASE(test_earlier_breaks_stay_out_of_the_smart_goal),
  TEST_CASE(test_empty_day_costs_no_cat),
  TEST_CASE(test_hit_days_build_a_streak),
  TEST_CASE(test_missed_day_ends_the_streak),
  TEST_CASE(test_empty_day_ends_the_streak),
  TEST_CASE(test_long_absence_ends_the_streak),
  TEST_CASE(test_settings_sent_as_strings_are_parsed),
  TEST_CASE(test_settings_sent_as_integers_are_parsed),
  TEST_CASE(test_garbage_goal_saved_by_old_version_falls_back_to_auto),
  TEST_CASE(test_auto_goal_is_the_average_daily_total),
  TEST_CASE(test_goal_cached_by_old_version_is_recomputed),
  TEST_CASE(test_first_run_starts_with_one_cat),
  TEST_CASE(test_finished_day_is_judged_on_its_health_total),
  TEST_CASE(test_each_failed_day_while_away_costs_a_cat),
  TEST_CASE(test_days_away_that_meet_the_goal_earn_cats),
  TEST_CASE(test_stale_steps_right_after_midnight_do_not_earn_a_cat),
  TEST_CASE(test_revival_day_is_not_held_against_the_cat),
  TEST_CASE(test_partial_snapshot_alone_never_costs_a_cat),
  TEST_CASE(test_day_away_with_enough_steps_revives_and_rewards),
  TEST_CASE(test_days_older_than_a_week_are_not_judged),
  TEST_CASE(test_new_year_rollover_judges_new_years_eve),
  TEST_CASE(test_out_of_range_settings_fall_back_to_defaults),
  TEST_CASE(test_active_hours_can_cross_midnight),
  TEST_CASE(test_weather_only_message_leaves_game_settings_alone),
  TEST_CASE(test_scene_animates_every_minute_unless_turned_off),
  TEST_CASE(test_smart_goal_starts_a_little_under_your_typical_day),
  TEST_CASE(test_smart_goal_ignores_days_without_the_watch),
  TEST_CASE(test_smart_goal_judges_weekends_against_weekends),
  TEST_CASE(test_smart_goal_rises_after_a_day_you_hit_it),
  TEST_CASE(test_smart_goal_eases_after_a_miss),
  TEST_CASE(test_smart_goal_settles_on_steady_days),
  TEST_CASE(test_smart_goal_stops_rising_at_ten_percent_over),
  TEST_CASE(test_fixed_goal_never_moves),
  TEST_CASE(test_changing_settings_keeps_the_goal_trend),
  TEST_CASE(test_forgiving_mood_tracks_half_the_goal),
  TEST_CASE(test_pace_is_tracked_while_charging),
  TEST_CASE(test_pace_follows_active_hours_across_midnight),
  TEST_CASE(test_matching_active_hours_mean_all_day),
  TEST_CASE(test_cat_warns_at_the_ten_percent_battery_step),
  TEST_CASE(test_days_without_steps_suggest_health_is_off),
  TEST_CASE(test_a_slow_start_is_not_mistaken_for_health_off),
  TEST_CASE(test_denied_health_permission_is_reported),
};

int main(void) {
  return run_tests(TESTS, (int)(sizeof(TESTS) / sizeof(TESTS[0]))) ? 1 : 0;
}
