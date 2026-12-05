#include "sky.h"
#include "layout.h"

// Dawn and dusk run this long either side of sunrise and sunset.
#define TWILIGHT_S (45 * SECONDS_PER_MINUTE)
// Sun times move a minute or two a day, so they stay close enough this long.
#define SUN_TIMES_MAX_AGE_S (14 * SECONDS_PER_DAY)
// Days outside these lengths (polar summers and winters) use the fixed sky.
#define MIN_DAY_S SECONDS_PER_HOUR
#define MAX_DAY_S (23 * SECONDS_PER_HOUR)

// The fixed schedule, on the local clock.
#define FIXED_SUN_RISE_MIN (6 * 60)
#define FIXED_SUN_SET_MIN (20 * 60)

bool sky_sun_times_usable(const SunTimes *sun, time_t now) {
  if (!sun || sun->sunrise <= 0 || sun->sunset <= 0) {
    return false;
  }
  const time_t day = sun->sunset - sun->sunrise;
  return day >= MIN_DAY_S && day <= MAX_DAY_S && now - sun->sunrise <= SUN_TIMES_MAX_AGE_S;
}

static int16_t prv_permille(time_t part, time_t whole) {
  return whole > 0 ? (int16_t)(part * 1000 / whole) : 0;
}

static bool prv_within(time_t a, time_t b, time_t span) {
  return (a > b ? a - b : b - a) < span;
}

static SkyState prv_fixed_state(int minute) {
  const int hour = minute / 60;
  SkyState state;
  state.phase = hour >= 5 && hour < 7 ? SKY_DAWN
              : hour >= 7 && hour < 17 ? SKY_DAY
              : hour >= 17 && hour < 20 ? SKY_DUSK : SKY_NIGHT;
  state.sun_up = minute >= FIXED_SUN_RISE_MIN && minute < FIXED_SUN_SET_MIN;
  if (state.sun_up) {
    state.arc_permille = prv_permille(minute - FIXED_SUN_RISE_MIN,
                                      FIXED_SUN_SET_MIN - FIXED_SUN_RISE_MIN);
  } else {
    const int night = MINUTES_PER_DAY - FIXED_SUN_SET_MIN + FIXED_SUN_RISE_MIN;
    state.arc_permille = prv_permille((minute - FIXED_SUN_SET_MIN + MINUTES_PER_DAY) % MINUTES_PER_DAY,
                                      night);
  }
  return state;
}

SkyState sky_state(time_t now, int local_minute, const SunTimes *sun) {
  if (!sky_sun_times_usable(sun, now)) {
    return prv_fixed_state(local_minute);
  }
  // The latest sunrise at or before now, and the sunset after it.
  const time_t since = now - sun->sunrise;
  const time_t days = since >= 0 ? since / SECONDS_PER_DAY
                                 : -((-since + SECONDS_PER_DAY - 1) / SECONDS_PER_DAY);
  const time_t rise = sun->sunrise + days * SECONDS_PER_DAY;
  const time_t set = sun->sunset + days * SECONDS_PER_DAY;

  SkyState state;
  state.sun_up = now < set;
  state.arc_permille = state.sun_up ? prv_permille(now - rise, set - rise)
                                    : prv_permille(now - set, rise + SECONDS_PER_DAY - set);
  if (prv_within(now, rise, TWILIGHT_S) || prv_within(now, rise + SECONDS_PER_DAY, TWILIGHT_S)) {
    state.phase = SKY_DAWN;
  } else if (prv_within(now, set, TWILIGHT_S) || prv_within(now, set - SECONDS_PER_DAY, TWILIGHT_S)) {
    state.phase = SKY_DUSK;
  } else {
    state.phase = state.sun_up ? SKY_DAY : SKY_NIGHT;
  }
  return state;
}

#ifdef PBL_ROUND
static int prv_isqrt(int value) {
  int root = 0;
  while ((root + 1) * (root + 1) <= value) {
    root++;
  }
  return root;
}
#endif

// Whether two boxes share a pixel; an empty box shares none.
static bool prv_overlap(GRect a, GRect b) {
  return a.size.w > 0 && a.size.h > 0 && b.size.w > 0 && b.size.h > 0
      && a.origin.x < b.origin.x + b.size.w && b.origin.x < a.origin.x + a.size.w
      && a.origin.y < b.origin.y + b.size.h && b.origin.y < a.origin.y + a.size.h;
}

int sky_screen_width_at(int y) {
#ifdef PBL_ROUND
  const int radius = SCREEN_W / 2;
  const int dy = y - SCREEN_H / 2;
  return dy * dy >= radius * radius ? 0 : 2 * prv_isqrt(radius * radius - dy * dy);
#else
  (void)y;
  return SCREEN_W;
#endif
}

// Puts a label with its top at `y` right of `beside`, or left of it when the
// right side would cross the screen's edge or land on `avoid`.
static bool prv_place_x(GRect beside, GSize label, int y, GRect avoid, int *x) {
  const int width = sky_screen_width_at(y + label.h / 2);
  if (width <= 0) {
    return false;
  }
  const int left_edge = (SCREEN_W - width) / 2 + PX;
  const int right_edge = (SCREEN_W + width) / 2 - PX;
  *x = beside.origin.x + beside.size.w + PX;
  if (*x + label.w <= right_edge && !prv_overlap(GRect(*x, y, label.w, label.h), avoid)) {
    return true;
  }
  *x = beside.origin.x - PX - label.w;
  return *x >= left_edge && !prv_overlap(GRect(*x, y, label.w, label.h), avoid);
}

GRect sky_label_rect(GRect beside, GSize label, GRect clock, GRect avoid, int16_t lowest_bottom) {
  int y = beside.origin.y + beside.size.h / 2 - label.h / 2;
  if (y + label.h > lowest_bottom) {
    y = lowest_bottom - label.h;
  }
  int x;
  if (!prv_place_x(beside, label, y, avoid, &x)) {
    return GRectZero;
  }
  if (prv_overlap(GRect(x, y, label.w, label.h), clock)) {
    y = clock.origin.y + clock.size.h;
    if (y + label.h > lowest_bottom || !prv_place_x(beside, label, y, avoid, &x)) {
      return GRectZero;
    }
  }
  return GRect(x, y, label.w, label.h);
}

static int prv_clamp(int value, int low, int high) {
  return value < low ? low : (value > high ? high : value);
}

GRect sky_bubble_rect(GRect speaker, GSize size, int16_t clock_bottom, GRect avoid) {
  const int center_x = speaker.origin.x + speaker.size.w / 2;
  const int max_x = SCREEN_W - 2 * PX - size.w;
  const GRect above = GRect(prv_clamp(center_x - size.w / 2, 2 * PX, max_x),
                            speaker.origin.y - size.h - PX, size.w, size.h);
  if (above.origin.y >= clock_bottom && !prv_overlap(above, avoid)) {
    return above;
  }
  const int right_x = speaker.origin.x + speaker.size.w + PX;
  const int x = right_x + size.w <= SCREEN_W - 2 * PX ? right_x : speaker.origin.x - PX - size.w;
  return GRect(prv_clamp(x, 2 * PX, max_x),
               speaker.origin.y < clock_bottom ? clock_bottom : speaker.origin.y, size.w, size.h);
}
