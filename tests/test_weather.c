// Host-side tests for the weather store in src/c/weather.c.
// Run with tests/run.sh.
#include "check.h"
#include "weather.h"

#define H SECONDS_PER_HOUR
#define M SECONDS_PER_MINUTE

static time_t prv_day(void) { return shim_day(2026, 12, 4); }

static void prv_send(int32_t tenths, int32_t condition, time_t sunrise, time_t sunset, int32_t unit) {
  DictionaryIterator iter;
  shim_dict_reset(&iter);
  shim_dict_add_int32(&iter, MESSAGE_KEY_WeatherTemp, tenths);
  shim_dict_add_int32(&iter, MESSAGE_KEY_WeatherCondition, condition);
  shim_dict_add_int32(&iter, MESSAGE_KEY_Sunrise, (int32_t)sunrise);
  shim_dict_add_int32(&iter, MESSAGE_KEY_Sunset, (int32_t)sunset);
  shim_dict_add_int32(&iter, MESSAGE_KEY_TempUnit, unit);
  weather_on_message(&iter);
}

static void prv_send_setting(uint32_t key, int32_t value) {
  DictionaryIterator iter;
  shim_dict_reset(&iter);
  shim_dict_add_int32(&iter, key, value);
  weather_on_message(&iter);
}

// A rainy 9.7°C, sunrise 07:00 and sunset 16:30, arriving at noon.
static void prv_rainy_noon(void) {
  shim_set_now(prv_day(), 12, 0, 0);
  weather_init();
  prv_send(97, WEATHER_RAIN, prv_day() + 7 * H, prv_day() + 16 * H + 30 * M, TEMP_UNIT_CELSIUS);
}

static void test_weather_update_shows_for_three_hours(void) {
  prv_rainy_noon();
  WeatherNow w = weather_now(prv_day() + 14 * H + 59 * M);
  CHECK(w.current);
  CHECK_EQ(w.condition, WEATHER_RAIN);
  CHECK_EQ(w.degrees, 10);
  CHECK(w.has_sun);
  w = weather_now(prv_day() + 15 * H + 1 * M);
  CHECK(!w.current);
  CHECK_EQ(w.condition, WEATHER_UNKNOWN);
  CHECK(w.has_sun);
}

static void test_incomplete_weather_update_is_ignored(void) {
  shim_set_now(prv_day(), 12, 0, 0);
  weather_init();
  DictionaryIterator iter;
  shim_dict_reset(&iter);
  shim_dict_add_int32(&iter, MESSAGE_KEY_WeatherTemp, 97);
  shim_dict_add_int32(&iter, MESSAGE_KEY_WeatherCondition, WEATHER_RAIN);
  shim_dict_add_int32(&iter, MESSAGE_KEY_Sunrise, (int32_t)(prv_day() + 7 * H));
  weather_on_message(&iter);
  const WeatherNow w = weather_now(prv_day() + 12 * H + 1 * M);
  CHECK(!w.current);
  CHECK(!w.has_sun);
}

static void test_temperatures_round_to_whole_degrees(void) {
  static const struct { int32_t tenths; int32_t unit; int16_t degrees; } CASES[] = {
    { 97, TEMP_UNIT_CELSIUS, 10 }, { -4, TEMP_UNIT_CELSIUS, 0 }, { -5, TEMP_UNIT_CELSIUS, -1 },
    { -20, TEMP_UNIT_CELSIUS, -2 }, { 97, TEMP_UNIT_FAHRENHEIT, 49 },
    { -20, TEMP_UNIT_FAHRENHEIT, 28 }, { -6, TEMP_UNIT_FAHRENHEIT, 31 },
    { -400, TEMP_UNIT_FAHRENHEIT, -40 },
  };
  shim_set_now(prv_day(), 12, 0, 0);
  weather_init();
  for (unsigned i = 0; i < sizeof(CASES) / sizeof(CASES[0]); i++) {
    prv_send(CASES[i].tenths, WEATHER_CLEAR, prv_day() + 7 * H, prv_day() + 16 * H, CASES[i].unit);
    CHECK_EQ(weather_now(prv_day() + 12 * H).degrees, CASES[i].degrees);
  }
}

static void test_switching_units_applies_at_once(void) {
  prv_rainy_noon();
  prv_send_setting(MESSAGE_KEY_TempUnit, TEMP_UNIT_FAHRENHEIT);
  CHECK_EQ(weather_now(prv_day() + 12 * H).degrees, 49);
}

static void test_unknown_condition_still_shows_the_temperature(void) {
  shim_set_now(prv_day(), 12, 0, 0);
  weather_init();
  prv_send(97, WEATHER_UNKNOWN, prv_day() + 7 * H, prv_day() + 16 * H, TEMP_UNIT_CELSIUS);
  const WeatherNow w = weather_now(prv_day() + 12 * H);
  CHECK(w.current);
  CHECK_EQ(w.condition, WEATHER_UNKNOWN);
  CHECK_EQ(w.degrees, 10);
}

static void test_missing_sun_times_keep_the_weather(void) {
  shim_set_now(prv_day(), 12, 0, 0);
  weather_init();
  prv_send(97, WEATHER_SNOW, 0, 0, TEMP_UNIT_CELSIUS);
  const WeatherNow w = weather_now(prv_day() + 12 * H);
  CHECK(w.current);
  CHECK_EQ(w.condition, WEATHER_SNOW);
  CHECK(!w.has_sun);
}

static void test_update_from_the_future_is_not_current(void) {
  prv_rainy_noon();
  CHECK(!weather_now(prv_day() + 11 * H).current);
  CHECK(weather_should_request(prv_day() + 11 * H, false));
}

static void test_sun_times_are_dropped_after_a_time_zone_change(void) {
  prv_rainy_noon();
  setenv("TZ", "EST5", 1);
  tzset();
  const WeatherNow away = weather_now(prv_day() + 12 * H + 5 * M);
  setenv("TZ", "UTC", 1);
  tzset();
  CHECK(away.current);
  CHECK(!away.has_sun);
  CHECK(weather_now(prv_day() + 12 * H + 5 * M).has_sun);
}

// Kiribati (UTC+14) and Hawaii (UTC-10) read the same on the clock, a day apart.
static void test_sun_times_are_dropped_after_crossing_the_date_line(void) {
  setenv("TZ", "KIR-14", 1);
  tzset();
  prv_rainy_noon();
  setenv("TZ", "HST10", 1);
  tzset();
  const WeatherNow away = weather_now(prv_day() + 12 * H + 5 * M);
  setenv("TZ", "UTC", 1);
  tzset();
  CHECK(away.current);
  CHECK(!away.has_sun);
}

// A temperature no place on Earth has is a garbled message; what was there stays.
static void test_impossible_temperature_is_ignored(void) {
  prv_rainy_noon();
  prv_send(INT32_MAX, WEATHER_CLEAR, prv_day() + 7 * H, prv_day() + 16 * H, TEMP_UNIT_CELSIUS);
  prv_send(INT32_MIN, WEATHER_CLEAR, prv_day() + 7 * H, prv_day() + 16 * H, TEMP_UNIT_CELSIUS);
  const WeatherNow w = weather_now(prv_day() + 12 * H + 1 * M);
  CHECK(w.current);
  CHECK_EQ(w.condition, WEATHER_RAIN);
  CHECK_EQ(w.degrees, 10);
}

// An update that changes nothing but the time only writes the time.
static void test_unchanged_weather_isnt_written_again(void) {
  prv_rainy_noon();
  shim_set_now(prv_day(), 12, 30, 0);
  prv_send(97, WEATHER_RAIN, prv_day() + 7 * H, prv_day() + 16 * H + 30 * M, TEMP_UNIT_CELSIUS);
  CHECK_EQ(shim_persist_writes(PERSIST_KEY_WEATHER_AT), 2);
  CHECK_EQ(shim_persist_writes(PERSIST_KEY_WEATHER_TENTHS), 1);
  CHECK_EQ(shim_persist_writes(PERSIST_KEY_WEATHER_CONDITION), 1);
  CHECK_EQ(shim_persist_writes(PERSIST_KEY_SUNRISE), 1);
  CHECK_EQ(shim_persist_writes(PERSIST_KEY_SUNSET), 1);
  CHECK_EQ(shim_persist_writes(PERSIST_KEY_WEATHER_UTC_OFFSET), 1);
  CHECK_EQ(shim_persist_writes(PERSIST_KEY_TEMP_UNIT), 1);
}

static void test_weather_off_hides_everything_and_stops_requests(void) {
  prv_rainy_noon();
  prv_send_setting(MESSAGE_KEY_WeatherOn, 0);
  const WeatherNow w = weather_now(prv_day() + 12 * H + 1 * M);
  CHECK(!w.current);
  CHECK(!w.has_sun);
  CHECK(!weather_should_request(prv_day() + 13 * H, false));
}

static void test_first_request_goes_out_at_once(void) {
  shim_set_now(prv_day(), 12, 0, 0);
  weather_init();
  CHECK(weather_should_request(prv_day() + 12 * H, false));
}

static void test_requests_every_thirty_minutes_retrying_every_ten(void) {
  prv_rainy_noon();
  CHECK(!weather_should_request(prv_day() + 12 * H + 29 * M, false));
  CHECK(weather_should_request(prv_day() + 12 * H + 30 * M, false));
  weather_note_request(prv_day() + 12 * H + 30 * M);
  CHECK(!weather_should_request(prv_day() + 12 * H + 35 * M, false));
  CHECK(weather_should_request(prv_day() + 12 * H + 40 * M, false));
}

// Saving battery, the watch asks every two hours and retries after thirty
// minutes.
static void test_saving_asks_every_two_hours_retrying_every_thirty(void) {
  prv_rainy_noon();
  CHECK(!weather_should_request(prv_day() + 12 * H + 30 * M, true));
  CHECK(!weather_should_request(prv_day() + 13 * H + 59 * M, true));
  CHECK(weather_should_request(prv_day() + 14 * H, true));
  weather_note_request(prv_day() + 14 * H);
  CHECK(!weather_should_request(prv_day() + 14 * H + 29 * M, true));
  CHECK(weather_should_request(prv_day() + 14 * H + 30 * M, true));
}

// Even with fresh data and a request a minute ago.
static void test_turning_weather_back_on_asks_at_once(void) {
  prv_rainy_noon();
  weather_note_request(prv_day() + 12 * H);
  prv_send_setting(MESSAGE_KEY_WeatherOn, 0);
  prv_send_setting(MESSAGE_KEY_WeatherOn, 1);
  CHECK(weather_should_request(prv_day() + 12 * H + 1 * M, false));
  weather_note_request(prv_day() + 12 * H + 1 * M);
  CHECK(!weather_should_request(prv_day() + 12 * H + 2 * M, false));
}

static void test_weather_survives_a_restart(void) {
  prv_rainy_noon();
  weather_init();
  const WeatherNow w = weather_now(prv_day() + 12 * H + 1 * M);
  CHECK(w.current);
  CHECK_EQ(w.degrees, 10);
  CHECK(w.has_sun);
}

static const TestCase TESTS[] = {
  TEST_CASE(test_weather_update_shows_for_three_hours),
  TEST_CASE(test_incomplete_weather_update_is_ignored),
  TEST_CASE(test_temperatures_round_to_whole_degrees),
  TEST_CASE(test_switching_units_applies_at_once),
  TEST_CASE(test_unknown_condition_still_shows_the_temperature),
  TEST_CASE(test_missing_sun_times_keep_the_weather),
  TEST_CASE(test_update_from_the_future_is_not_current),
  TEST_CASE(test_sun_times_are_dropped_after_a_time_zone_change),
  TEST_CASE(test_sun_times_are_dropped_after_crossing_the_date_line),
  TEST_CASE(test_impossible_temperature_is_ignored),
  TEST_CASE(test_unchanged_weather_isnt_written_again),
  TEST_CASE(test_weather_off_hides_everything_and_stops_requests),
  TEST_CASE(test_first_request_goes_out_at_once),
  TEST_CASE(test_requests_every_thirty_minutes_retrying_every_ten),
  TEST_CASE(test_saving_asks_every_two_hours_retrying_every_thirty),
  TEST_CASE(test_turning_weather_back_on_asks_at_once),
  TEST_CASE(test_weather_survives_a_restart),
};

int main(void) {
  return run_tests(TESTS, (int)(sizeof(TESTS) / sizeof(TESTS[0]))) ? 1 : 0;
}
