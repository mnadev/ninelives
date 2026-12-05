#include "weather.h"
#include "message.h"

// An update shows for CURRENT_FOR_S. The phone is asked again once it's
// REFRESH_AFTER_S old, and an ask that got no answer is retried after
// RETRY_AFTER_S; while saving battery, after the SAVING_ times, which still
// leave time for a retry before the weather goes stale.
#define CURRENT_FOR_S (3 * SECONDS_PER_HOUR)
#define REFRESH_AFTER_S (30 * SECONDS_PER_MINUTE)
#define RETRY_AFTER_S (10 * SECONDS_PER_MINUTE)
#define SAVING_REFRESH_AFTER_S (2 * SECONDS_PER_HOUR)
#define SAVING_RETRY_AFTER_S (30 * SECONDS_PER_MINUTE)
// No place on Earth is hotter or colder than 100°C, in tenths: past that the
// message is garbled.
#define TENTHS_LIMIT 1000

static bool s_on;
static TempUnit s_unit;
static bool s_have_update;
static int32_t s_tenths;
static WeatherCondition s_condition;
static SunTimes s_sun;
static time_t s_arrived;
static int32_t s_utc_offset;
static bool s_requested;
static time_t s_last_request;
// Weather was just turned on, so ask without waiting for the usual checks.
static bool s_request_now;

static int32_t prv_read_int_or(uint32_t key, int32_t fallback) {
  return persist_exists(key) ? persist_read_int(key) : fallback;
}

// Writes `value` unless it's already stored, sparing the flash.
static void prv_save(uint32_t key, int32_t value) {
  if (!persist_exists(key) || persist_read_int(key) != value) {
    persist_write_int(key, value);
  }
}

static WeatherCondition prv_condition(int32_t value) {
  return value >= WEATHER_UNKNOWN && value <= WEATHER_STORM ? (WeatherCondition)value
                                                             : WEATHER_UNKNOWN;
}

// Days from 1970-01-01 to a date (Howard Hinnant's days_from_civil).
static int32_t prv_days_from_civil(int year, int month, int day) {
  year -= month <= 2;
  const int era = (year >= 0 ? year : year - 399) / 400;
  const int year_of_era = year - era * 400;
  const int day_of_year = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
  const int day_of_era = year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year;
  return era * 146097 + day_of_era - 719468;
}

// How far the local clock runs from UTC, date included, so zones that read
// the same a day apart (+14 and -10) still differ.
static int32_t prv_utc_offset(time_t now) {
  const struct tm *local = localtime(&now);
  const int32_t local_seconds =
      prv_days_from_civil(local->tm_year + 1900, local->tm_mon + 1, local->tm_mday) * SECONDS_PER_DAY
      + local->tm_hour * SECONDS_PER_HOUR + local->tm_min * SECONDS_PER_MINUTE + local->tm_sec;
  return local_seconds - (int32_t)now;
}

// Tenths to whole degrees, halves away from zero.
static int16_t prv_round_tenths(int32_t tenths) {
  return (int16_t)(tenths >= 0 ? (tenths + 5) / 10 : (tenths - 5) / 10);
}

void weather_init(void) {
  s_on = prv_read_int_or(PERSIST_KEY_WEATHER_ON, 1) != 0;
  s_unit = prv_read_int_or(PERSIST_KEY_TEMP_UNIT, TEMP_UNIT_CELSIUS) == TEMP_UNIT_FAHRENHEIT
           ? TEMP_UNIT_FAHRENHEIT : TEMP_UNIT_CELSIUS;
  s_have_update = persist_exists(PERSIST_KEY_WEATHER_AT);
  s_tenths = prv_read_int_or(PERSIST_KEY_WEATHER_TENTHS, 0);
  s_condition = prv_condition(prv_read_int_or(PERSIST_KEY_WEATHER_CONDITION, WEATHER_UNKNOWN));
  s_sun = (SunTimes){ prv_read_int_or(PERSIST_KEY_SUNRISE, 0), prv_read_int_or(PERSIST_KEY_SUNSET, 0) };
  s_arrived = prv_read_int_or(PERSIST_KEY_WEATHER_AT, 0);
  s_utc_offset = prv_read_int_or(PERSIST_KEY_WEATHER_UTC_OFFSET, 0);
  s_requested = false;
  s_request_now = false;
}

void weather_on_message(DictionaryIterator *iter) {
  int32_t value;
  if (message_int(iter, MESSAGE_KEY_WeatherOn, &value)) {
    const bool on = value != 0;
    if (on && !s_on) {
      s_request_now = true;
    }
    s_on = on;
    prv_save(PERSIST_KEY_WEATHER_ON, on);
  }
  if (message_int(iter, MESSAGE_KEY_TempUnit, &value)) {
    s_unit = value == TEMP_UNIT_FAHRENHEIT ? TEMP_UNIT_FAHRENHEIT : TEMP_UNIT_CELSIUS;
    prv_save(PERSIST_KEY_TEMP_UNIT, s_unit);
  }

  // Only a whole, believable update counts, so a new temperature never meets
  // old sun times.
  int32_t tenths, condition, sunrise, sunset;
  if (!message_int(iter, MESSAGE_KEY_WeatherTemp, &tenths)
      || !message_int(iter, MESSAGE_KEY_WeatherCondition, &condition)
      || !message_int(iter, MESSAGE_KEY_Sunrise, &sunrise)
      || !message_int(iter, MESSAGE_KEY_Sunset, &sunset)
      || tenths < -TENTHS_LIMIT || tenths > TENTHS_LIMIT) {
    return;
  }
  const time_t now = time(NULL);
  s_have_update = true;
  s_tenths = tenths;
  s_condition = prv_condition(condition);
  s_sun = (SunTimes){ sunrise, sunset };
  s_arrived = now;
  s_utc_offset = prv_utc_offset(now);
  prv_save(PERSIST_KEY_WEATHER_TENTHS, s_tenths);
  prv_save(PERSIST_KEY_WEATHER_CONDITION, s_condition);
  prv_save(PERSIST_KEY_SUNRISE, sunrise);
  prv_save(PERSIST_KEY_SUNSET, sunset);
  prv_save(PERSIST_KEY_WEATHER_AT, (int32_t)now);
  prv_save(PERSIST_KEY_WEATHER_UTC_OFFSET, s_utc_offset);
}

WeatherNow weather_now(time_t now) {
  WeatherNow result = { .condition = WEATHER_UNKNOWN, .sun = s_sun };
  if (!s_on || !s_have_update) {
    return result;
  }
  const time_t age = now - s_arrived;
  result.current = age >= 0 && age < CURRENT_FOR_S;
  if (result.current) {
    result.condition = s_condition;
    result.degrees = prv_round_tenths(s_unit == TEMP_UNIT_FAHRENHEIT ? s_tenths * 9 / 5 + 320
                                                                     : s_tenths);
  }
  // Sun times from another time zone would put the wrong place's sky up.
  result.has_sun = prv_utc_offset(now) == s_utc_offset && sky_sun_times_usable(&s_sun, now);
  return result;
}

bool weather_should_request(time_t now, bool saving) {
  if (!s_on) {
    return false;
  }
  if (s_request_now) {
    return true;
  }
  if (s_requested && now - s_last_request < (saving ? SAVING_RETRY_AFTER_S : RETRY_AFTER_S)) {
    return false;
  }
  // An update from the future means the clock moved back; it's stale too.
  const time_t age = now - s_arrived;
  return !s_have_update || age < 0
         || age >= (saving ? SAVING_REFRESH_AFTER_S : REFRESH_AFTER_S);
}

void weather_note_request(time_t now) {
  s_requested = true;
  s_last_request = now;
  s_request_now = false;
}
