#pragma once

#include <pebble.h>
#include "sky.h"
#include "weather.h"

typedef struct {
  GColor sky_top;
  GColor sky_mid;
  GColor sky_low;
  GColor hills;
  GColor grass;
  GColor grass_light;
  GColor grass_dark;
  GColor text_shadow;
} ScenePalette;

// Everything the scene depends on for one frame.
typedef struct {
  SkyState sky;
  // WEATHER_UNKNOWN draws a clear sky.
  WeatherCondition condition;
  // Minutes since local midnight; clouds drift with it.
  int local_minute;
  // Stars twinkle only while the scene animates, stepped by `frame`.
  bool animating;
  uint16_t frame;
} SceneInput;

const ScenePalette *scene_palette(SkyPhase phase, WeatherCondition condition);

void scene_init(void);
// Sky with sun or moon, clouds or stars, then hills and grass. `clock` is the
// box of the clock's digits, which the sky keeps clear of. Returns the box of
// the sun or moon, or GRectZero when it isn't drawn.
GRect scene_draw(GContext *ctx, const SceneInput *in, GRect clock);
