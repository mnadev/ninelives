#pragma once

#include <pebble.h>
#include "sky.h"

// The weather, as the phone sends it in WeatherCondition.
typedef enum {
  WEATHER_UNKNOWN = 0,
  WEATHER_CLEAR = 1,
  WEATHER_PARTLY_CLOUDY = 2,
  WEATHER_CLOUDY = 3,
  WEATHER_FOG = 4,
  WEATHER_RAIN = 5,
  WEATHER_SNOW = 6,
  WEATHER_STORM = 7,
} WeatherCondition;

typedef enum {
  TEMP_UNIT_CELSIUS = 0,
  TEMP_UNIT_FAHRENHEIT = 1,
} TempUnit;

// What the face should show at a moment.
typedef struct {
  // Weather is on and the last update is under three hours old.
  bool current;
  // WEATHER_UNKNOWN unless current.
  WeatherCondition condition;
  // Whole degrees in the chosen unit; only meaningful when current.
  int16_t degrees;
  // The stored sun times can place the sky now.
  bool has_sun;
  SunTimes sun;
} WeatherNow;

// game.h uses keys 1-17.
#define PERSIST_KEY_WEATHER_ON 18
#define PERSIST_KEY_TEMP_UNIT 19
#define PERSIST_KEY_WEATHER_TENTHS 20
#define PERSIST_KEY_WEATHER_CONDITION 21
#define PERSIST_KEY_SUNRISE 22
#define PERSIST_KEY_SUNSET 23
#define PERSIST_KEY_WEATHER_AT 24
#define PERSIST_KEY_WEATHER_UTC_OFFSET 25

void weather_init(void);
// Takes the weather settings and any complete weather update from a received
// message, and ignores everything else.
void weather_on_message(DictionaryIterator *iter);
WeatherNow weather_now(time_t now);
// Whether to ask the phone for fresh weather now; less often while `saving`
// battery.
bool weather_should_request(time_t now, bool saving);
void weather_note_request(time_t now);
