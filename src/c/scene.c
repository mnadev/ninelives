#include "scene.h"
#include "layout.h"
#include "pixel.h"

#define ART_COLS (SCREEN_W / PX + 1)
#define SNAP(v) ((v) / PX * PX)

// The sun and moon rise from behind the hills and peak just under the clock.
#define HORIZON_Y (GROUND_Y - 2 * PX)
#define ZENITH_Y (TIME_Y + TIME_H + 3 * PX)
// On 1-bit screens the ground is a single white line, so it runs under the back
// row of cats instead of behind their middles.
#define HORIZON_LINE_Y PBL_IF_COLOR_ELSE(GROUND_Y, LANE_BACK_Y)
#define SKY_MID_Y SNAP(GROUND_Y * 42 / 100)
#define SKY_LOW_Y SNAP(GROUND_Y * 72 / 100)

#define C(name) { .argb = GColor##name##ARGB8 }

#ifdef PBL_COLOR
static const ScenePalette PALETTES[NUM_SKY_PHASES] = {
  [SKY_NIGHT] = {
    .sky_top = C(OxfordBlue), .sky_mid = C(DukeBlue), .sky_low = C(Indigo),
    .hills = C(OxfordBlue),
    .grass = C(DarkGreen), .grass_light = C(JaegerGreen), .grass_dark = C(Black),
    .text_shadow = C(Black),
  },
  [SKY_DAWN] = {
    .sky_top = C(Liberty), .sky_mid = C(Purpureus), .sky_low = C(Melon),
    .hills = C(ImperialPurple),
    .grass = C(DarkGreen), .grass_light = C(KellyGreen), .grass_dark = C(Black),
    .text_shadow = C(ImperialPurple),
  },
  [SKY_DAY] = {
    .sky_top = C(VividCerulean), .sky_mid = C(PictonBlue), .sky_low = C(Celeste),
    .hills = C(MayGreen),
    .grass = C(IslamicGreen), .grass_light = C(ScreaminGreen), .grass_dark = C(DarkGreen),
    .text_shadow = C(CobaltBlue),
  },
  [SKY_DUSK] = {
    .sky_top = C(Indigo), .sky_mid = C(Purpureus), .sky_low = C(Rajah),
    .hills = C(ImperialPurple),
    .grass = C(DarkGreen), .grass_light = C(KellyGreen), .grass_dark = C(Black),
    .text_shadow = C(ImperialPurple),
  },
};

// Skies that weather turns grey, each by day (also dawn and dusk) and by night.
typedef enum {
  GREY_CLOUDY = 0,  // cloudy and fog
  GREY_RAIN,
  GREY_STORM,
  GREY_SNOW,
  NUM_GREY_SKIES
} GreySky;

static const ScenePalette GREY_PALETTES[NUM_GREY_SKIES][2] = {
  [GREY_CLOUDY] = {
    { .sky_top = C(LightGray), .sky_mid = C(BabyBlueEyes), .sky_low = C(Celeste),
      .hills = C(MayGreen),
      .grass = C(IslamicGreen), .grass_light = C(KellyGreen), .grass_dark = C(DarkGreen),
      .text_shadow = C(DarkGray) },
    { .sky_top = C(Black), .sky_mid = C(OxfordBlue), .sky_low = C(DarkGray),
      .hills = C(Black),
      .grass = C(DarkGreen), .grass_light = C(MidnightGreen), .grass_dark = C(Black),
      .text_shadow = C(Black) },
  },
  [GREY_RAIN] = {
    { .sky_top = C(DarkGray), .sky_mid = C(Liberty), .sky_low = C(LightGray),
      .hills = C(MidnightGreen),
      .grass = C(DarkGreen), .grass_light = C(MayGreen), .grass_dark = C(Black),
      .text_shadow = C(Black) },
    { .sky_top = C(Black), .sky_mid = C(OxfordBlue), .sky_low = C(DarkGray),
      .hills = C(Black),
      .grass = C(DarkGreen), .grass_light = C(MidnightGreen), .grass_dark = C(Black),
      .text_shadow = C(Black) },
  },
  [GREY_STORM] = {
    { .sky_top = C(Black), .sky_mid = C(DarkGray), .sky_low = C(Liberty),
      .hills = C(MidnightGreen),
      .grass = C(DarkGreen), .grass_light = C(MayGreen), .grass_dark = C(Black),
      .text_shadow = C(Black) },
    { .sky_top = C(Black), .sky_mid = C(Black), .sky_low = C(OxfordBlue),
      .hills = C(Black),
      .grass = C(DarkGreen), .grass_light = C(MidnightGreen), .grass_dark = C(Black),
      .text_shadow = C(Black) },
  },
  [GREY_SNOW] = {
    { .sky_top = C(DarkGray), .sky_mid = C(LightGray), .sky_low = C(LightGray),
      .hills = C(Celeste),
      .grass = C(White), .grass_light = C(White), .grass_dark = C(LightGray),
      .text_shadow = C(DarkGray) },
    { .sky_top = C(Black), .sky_mid = C(OxfordBlue), .sky_low = C(DarkGray),
      .hills = C(LightGray),
      .grass = C(LightGray), .grass_light = C(White), .grass_dark = C(DarkGray),
      .text_shadow = C(Black) },
  },
};
#else
// 1-bit screens get a black sky with white line art in every phase.
static const ScenePalette BW_PALETTE = {
  .sky_top = C(Black), .sky_mid = C(Black), .sky_low = C(Black),
  .hills = C(Black),
  .grass = C(Black), .grass_light = C(White), .grass_dark = C(Black),
  .text_shadow = C(Black),
};
#endif

static const char SUN[][8] = {
  "..ooo..",
  ".oyyyo.",
  "oyyyyyo",
  "oyyyyyo",
  "oyyyyyo",
  ".oyyyo.",
  "..ooo..",
};

static const char MOON[][8] = {
  "..mmm..",
  ".mmm...",
  "mmm....",
  "mmm....",
  "mmm....",
  ".mmm...",
  "..mmm..",
};

// Clouds drift across colour skies; on 1-bit screens one only covers the sun
// or moon in grey weather.
static const char CLOUD[][12] = {
  "....www....",
  "..wwwwwww..",
  ".wwwwwwwww.",
  "wwwwwwwwwww",
  ".sssssssss.",
};

static const char BOLT[][6] = {
  "...oo",
  "..oo.",
  ".oo..",
  "oooo.",
  "..oo.",
  ".oo..",
  ".o...",
};

typedef struct {
  uint8_t x_pct;
  uint8_t y_pct;
} Star;

static const Star STARS[] = {
  { 4, 8 }, { 14, 30 }, { 23, 12 }, { 31, 46 }, { 40, 4 }, { 47, 26 },
  { 58, 14 }, { 66, 42 }, { 74, 7 }, { 82, 27 }, { 91, 13 }, { 96, 40 },
  { 9, 56 }, { 37, 64 }, { 61, 58 }, { 87, 62 }, { 52, 76 }, { 19, 80 },
};

typedef struct {
  uint8_t center_pct;
  uint8_t radius_pct;
  uint8_t peak;
} Hill;

static const Hill HILLS[] = {
  { 10, 30, 6 },
  { 50, 44, 10 },
  { 92, 30, 7 },
};

static uint8_t s_hill_height[ART_COLS];

// Weather that hides the sun or moon behind a cloud and greys the sky.
static bool prv_covered(WeatherCondition condition) {
  return condition == WEATHER_CLOUDY || condition == WEATHER_FOG || condition == WEATHER_RAIN
      || condition == WEATHER_SNOW || condition == WEATHER_STORM;
}

const ScenePalette *scene_palette(SkyPhase phase, WeatherCondition condition) {
#ifdef PBL_COLOR
  const bool night = phase == SKY_NIGHT;
  switch (condition) {
    case WEATHER_CLOUDY:
    case WEATHER_FOG:
      return &GREY_PALETTES[GREY_CLOUDY][night];
    case WEATHER_RAIN:
      return &GREY_PALETTES[GREY_RAIN][night];
    case WEATHER_STORM:
      return &GREY_PALETTES[GREY_STORM][night];
    case WEATHER_SNOW:
      return &GREY_PALETTES[GREY_SNOW][night];
    default:
      return &PALETTES[phase < NUM_SKY_PHASES ? phase : SKY_DAY];
  }
#else
  (void)phase;
  (void)condition;
  return &BW_PALETTE;
#endif
}

static int prv_isqrt(int value) {
  int root = 0;
  while ((root + 1) * (root + 1) <= value) {
    root++;
  }
  return root;
}

void scene_init(void) {
  for (int col = 0; col < ART_COLS; col++) {
    int height = 0;
    for (unsigned i = 0; i < ARRAY_LENGTH(HILLS); i++) {
      const int radius = HILLS[i].radius_pct * ART_COLS / 100;
      const int dx = col - HILLS[i].center_pct * ART_COLS / 100;
      if (dx * dx >= radius * radius) {
        continue;
      }
      const int cap = prv_isqrt(radius * radius - dx * dx) - (radius - HILLS[i].peak);
      if (cap > height) {
        height = cap;
      }
    }
    s_hill_height[col] = height;
  }
}

static void prv_fill(GContext *ctx, GRect rect, GColor color) {
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_rect(ctx, rect, 0, GCornerNone);
}

#ifdef PBL_COLOR
// One PX-tall row where `color` covers every other cell, to soften a band edge.
static void prv_dither_row(GContext *ctx, int y, GColor color) {
  graphics_context_set_fill_color(ctx, color);
  for (int x = (y / PX) % 2 * PX; x < SCREEN_W; x += 2 * PX) {
    graphics_fill_rect(ctx, GRect(x, y, PX, PX), 0, GCornerNone);
  }
}
#endif

static void prv_draw_sky(GContext *ctx, const ScenePalette *palette) {
  prv_fill(ctx, GRect(0, 0, SCREEN_W, SKY_MID_Y), palette->sky_top);
  prv_fill(ctx, GRect(0, SKY_MID_Y, SCREEN_W, SKY_LOW_Y - SKY_MID_Y), palette->sky_mid);
  prv_fill(ctx, GRect(0, SKY_LOW_Y, SCREEN_W, GROUND_Y - SKY_LOW_Y), palette->sky_low);
#ifdef PBL_COLOR
  prv_dither_row(ctx, SKY_MID_Y - PX, palette->sky_mid);
  prv_dither_row(ctx, SKY_MID_Y, palette->sky_top);
  prv_dither_row(ctx, SKY_LOW_Y - PX, palette->sky_low);
  prv_dither_row(ctx, SKY_LOW_Y, palette->sky_mid);
#endif
}

// Close enough to `rect` to crowd it: within a twinkling star's arms above and
// below, and further to the sides, where a star by the last digit reads as a
// full stop.
static bool prv_near(GRect rect, int x, int y) {
  return x >= rect.origin.x - 4 * PX && x < rect.origin.x + rect.size.w + 4 * PX
      && y >= rect.origin.y - 2 * PX && y < rect.origin.y + rect.size.h + 2 * PX;
}

// Whether `art` at `origin` would sit behind the clock's digits, as the sun,
// moon and clouds can when a Quick View squeezes the sky. The clock's box ends
// a little below the digits, so that strip doesn't count.
static bool prv_behind_clock(PixelArt art, GPoint origin, GRect clock) {
  const GSize size = pixel_size(art, PX);
  return origin.x < clock.origin.x + clock.size.w && clock.origin.x < origin.x + size.w
      && origin.y < clock.origin.y + clock.size.h - 2 * PX && clock.origin.y < origin.y + size.h;
}

static void prv_draw_stars(GContext *ctx, bool twinkle, GRect clock) {
  // Below the date line, above the hills.
  const int top = STATUS_Y + STATUS_H;
  const int sky_h = HORIZON_Y - 4 * PX - top;
  for (unsigned i = 0; i < ARRAY_LENGTH(STARS); i++) {
    const int x = SNAP(STARS[i].x_pct * SCREEN_W / 100);
    const int y = SNAP(top + STARS[i].y_pct * sky_h / 100);
    // A star beside a digit reads as a stray mark in the time.
    if (prv_near(clock, x, y)) {
      continue;
    }
    const GColor color = PBL_IF_COLOR_ELSE(i % 3 ? GColorLightGray : GColorWhite, GColorWhite);
    if (twinkle && i % 3 == 0) {
      prv_fill(ctx, GRect(x - PX, y, 3 * PX, PX), color);
      prv_fill(ctx, GRect(x, y - PX, PX, 3 * PX), color);
    } else {
      prv_fill(ctx, GRect(x, y, PX, PX), color);
    }
  }
}

// Where `art` goes, centred on a point along the sky arc, `t` from 0 (rising)
// to 1000 (setting): GRectZero when the clock hides it.
static GRect prv_arc_rect(PixelArt art, int t_permille, GRect clock) {
  const GSize size = pixel_size(art, PX);
  const int lift = (HORIZON_Y - ZENITH_Y) * 4 * t_permille / 1000 * (1000 - t_permille) / 1000;
  const int cx = t_permille * SCREEN_W / 1000;
  const int cy = HORIZON_Y - lift;
  const GPoint origin = GPoint(SNAP(cx - size.w / 2), SNAP(cy - size.h / 2));
  if (prv_behind_clock(art, origin, clock)) {
    return GRectZero;
  }
  return GRect(origin.x, origin.y, size.w, size.h);
}

// White clouds by day, grey ones in rain and at night. 1-bit clouds are solid
// white, like the ghost.
static void prv_cloud_inks(const SceneInput *in, PixelInk inks[2]) {
#ifdef PBL_COLOR
  const bool grey = in->sky.phase == SKY_NIGHT || in->condition == WEATHER_RAIN
                    || in->condition == WEATHER_STORM;
  inks[0] = (PixelInk){ 'w', grey ? GColorLightGray : GColorWhite };
  inks[1] = (PixelInk){ 's', grey ? GColorDarkGray : GColorBabyBlueEyes };
#else
  (void)in;
  inks[0] = (PixelInk){ 'w', GColorWhite };
  inks[1] = (PixelInk){ 's', GColorWhite };
#endif
}

// The sun or moon, or in grey weather the cloud in front of it. Chosen with
// ifs: the SDK's GCC 4.7 folds a ?: between two PIXEL_ART literals into always
// using the second one.
static PixelArt prv_celestial_art(const SceneInput *in) {
  if (prv_covered(in->condition)) {
    return PIXEL_ART(CLOUD);
  }
  if (in->sky.sun_up) {
    return PIXEL_ART(SUN);
  }
  return PIXEL_ART(MOON);
}

GRect scene_celestial_rect(const SceneInput *in, GRect clock) {
  return prv_arc_rect(prv_celestial_art(in), in->sky.arc_permille, clock);
}

static void prv_draw_celestial(GContext *ctx, const SceneInput *in, GRect clock) {
  const GRect rect = scene_celestial_rect(in, clock);
  if (rect.size.w == 0) {
    return;
  }
  PixelInk inks[2];
  int ink_count = 2;
  if (prv_covered(in->condition)) {
    prv_cloud_inks(in, inks);
  } else if (in->sky.sun_up) {
#ifdef PBL_COLOR
    // A low sun glows orange.
    const bool low = in->sky.phase != SKY_DAY;
    inks[0] = (PixelInk){ 'o', low ? GColorOrange : GColorChromeYellow };
    inks[1] = (PixelInk){ 'y', low ? GColorRajah : GColorYellow };
#else
    inks[0] = (PixelInk){ 'o', GColorWhite };
    inks[1] = (PixelInk){ 'y', GColorBlack };
#endif
  } else {
    inks[0] = (PixelInk){ 'm', PBL_IF_COLOR_ELSE(GColorPastelYellow, GColorWhite) };
    ink_count = 1;
  }
  pixel_draw(ctx, prv_celestial_art(in), rect.origin, PX, inks, ink_count);
}

#ifdef PBL_COLOR
// Where each drifting cloud sits: its row, and its start along the drift as a
// share of the way round plus a few columns. The first two are a clear day's.
typedef struct {
  uint8_t row;
  uint8_t offset_pct;
  uint8_t offset_cols;
} CloudSpot;

static const CloudSpot CLOUD_SPOTS[] = {
  { 0, 0, 0 }, { 1, 50, 7 }, { 2, 25, 0 }, { 0, 62, 0 }, { 2, 80, 0 }, { 1, 12, 0 },
};

// A clear day's two clouds, a few more when partly cloudy, a sky full when grey.
static int prv_cloud_count(const SceneInput *in) {
  if (prv_covered(in->condition)) {
    return ARRAY_LENGTH(CLOUD_SPOTS);
  }
  if (in->condition == WEATHER_PARTLY_CLOUDY) {
    return in->sky.phase == SKY_DAY ? 4 : 2;
  }
  return in->sky.phase == SKY_DAY ? 2 : 0;
}

// Whether `art` at `origin` would cover any of `box`.
static bool prv_covers(PixelArt art, GPoint origin, GRect box) {
  const GSize size = pixel_size(art, PX);
  return box.size.w > 0 && box.size.h > 0
      && origin.x < box.origin.x + box.size.w && box.origin.x < origin.x + size.w
      && origin.y < box.origin.y + box.size.h && box.origin.y < origin.y + size.h;
}

// Clouds drift behind neither the clock nor the temperature at `label`: white
// digits on a white cloud would be lost.
static void prv_draw_clouds(GContext *ctx, const SceneInput *in, GRect clock, GRect label) {
  const PixelArt cloud = PIXEL_ART(CLOUD);
  PixelInk inks[2];
  prv_cloud_inks(in, inks);
  const int wrap = ART_COLS + cloud.width;
  const int drift = in->local_minute / 2;
  const int rows[] = { SNAP(ZENITH_Y - 2 * PX), SNAP((ZENITH_Y + HORIZON_Y) / 2),
                       SNAP((ZENITH_Y + HORIZON_Y) / 2 - 7 * PX) };
  for (int i = 0; i < prv_cloud_count(in); i++) {
    const CloudSpot *spot = &CLOUD_SPOTS[i];
    const int col = (drift + wrap * spot->offset_pct / 100 + spot->offset_cols) % wrap - cloud.width;
    const GPoint origin = GPoint(col * PX, rows[spot->row]);
    if (!prv_behind_clock(cloud, origin, clock) && !prv_covers(cloud, origin, label)) {
      pixel_draw(ctx, cloud, origin, PX, inks, ARRAY_LENGTH(inks));
    }
  }
}
#endif

// A bolt on two of every eight animation frames, while the scene plays.
static void prv_draw_lightning(GContext *ctx, const SceneInput *in, GRect clock) {
  if (in->condition != WEATHER_STORM || !in->animating || in->frame % 8 > 1) {
    return;
  }
  const PixelArt bolt = PIXEL_ART(BOLT);
  const GPoint origin = GPoint(SNAP(SCREEN_W * 68 / 100), SNAP(ZENITH_Y));
  if (!prv_behind_clock(bolt, origin, clock)) {
    const PixelInk inks[] = { { 'o', PBL_IF_COLOR_ELSE(GColorIcterine, GColorWhite) } };
    pixel_draw(ctx, bolt, origin, PX, inks, ARRAY_LENGTH(inks));
  }
}

static void prv_draw_hills(GContext *ctx, const ScenePalette *palette, bool snow_caps) {
  for (int col = 0; col < ART_COLS; col++) {
    const int height = s_hill_height[col];
    if (height <= 0) {
      continue;
    }
    const int top = HORIZON_LINE_Y - height * PX;
    prv_fill(ctx, GRect(col * PX, top, PX, height * PX), palette->hills);
#ifdef PBL_COLOR
    if (snow_caps) {
      prv_fill(ctx, GRect(col * PX, top, PX, PX), GColorWhite);
    }
#else
    // Outline only: run down far enough to meet the lower neighbour. Hills
    // carry on past the screen edges rather than dropping to the ground there.
    const int left = col > 0 ? s_hill_height[col - 1] : height;
    const int right = col + 1 < ART_COLS ? s_hill_height[col + 1] : height;
    const int lowest = left < right ? left : right;
    int span = lowest < height ? height - lowest : 1;
    // Snow lies thick along the tops.
    if (snow_caps && span < 3) {
      span = height < 3 ? height : 3;
    }
    prv_fill(ctx, GRect(col * PX, top, PX, span * PX), GColorWhite);
#endif
  }
}

static void prv_draw_ground(GContext *ctx, const ScenePalette *palette, bool snow) {
  const int ground_h = PANEL_Y - HORIZON_LINE_Y;
  prv_fill(ctx, GRect(0, HORIZON_LINE_Y, SCREEN_W, ground_h), palette->grass);
  prv_fill(ctx, GRect(0, HORIZON_LINE_Y, SCREEN_W, PX), palette->grass_light);
#ifdef PBL_COLOR
  // The snow palette already whitens the grass.
  (void)snow;
#else
  // Snow on the ground as a speckle that white sprites and the speech bubble
  // still stand out against.
  if (snow) {
    for (int row = 2; row < ground_h / PX - 1; row += 2) {
      for (int col = (row / 2) % 2; col < ART_COLS; col += 2) {
        prv_fill(ctx, GRect(col * PX, HORIZON_LINE_Y + row * PX, PX, PX), GColorWhite);
      }
    }
    return;
  }
#endif

  // Scattered blades of grass, the same every frame.
  const int rows = ground_h / PX;
  for (int col = 0; col < ART_COLS; col++) {
    const int hash = (col * 37 + 11) % 17;
    if (hash < 3 && rows > 3) {
      const int row = 2 + (col * 7) % (rows - 3);
      prv_fill(ctx, GRect(col * PX, HORIZON_LINE_Y + row * PX, PX, PX),
               hash == 0 ? palette->grass_light : palette->grass_dark);
    }
  }
  prv_fill(ctx, GRect(0, PANEL_Y - PX, SCREEN_W, PX), palette->grass_dark);
}

// A pale band over the hills, sparse at the top and thicker near the ground.
static void prv_draw_fog(GContext *ctx, const SceneInput *in) {
  if (in->condition != WEATHER_FOG) {
    return;
  }
  graphics_context_set_fill_color(
      ctx, PBL_IF_COLOR_ELSE(in->sky.phase == SKY_NIGHT ? GColorDarkGray : GColorWhite,
                             GColorWhite));
  const int top = HORIZON_LINE_Y - 12 * PX;
  for (int row = 0; row < 12; row++) {
    if (row < 6 && row % 2) {
      continue;
    }
    const int y = top + row * PX;
    for (int x = row % 2 * PX; x < SCREEN_W; x += 2 * PX) {
      graphics_fill_rect(ctx, GRect(x, y, PX, PX), 0, GCornerNone);
    }
  }
}

static uint32_t prv_scatter(uint32_t value) {
  value ^= value >> 16;
  value *= 0x45d9f3b;
  value ^= value >> 16;
  return value;
}

// Rain or snow: a fixed scatter that falls a step each animation frame and
// holds still between. It stays out of the date row and the clock's digits,
// stops above the steps panel, and goes behind the cats, drawn after it.
static void prv_draw_precipitation(GContext *ctx, const SceneInput *in, GRect clock) {
  const bool snow = in->condition == WEATHER_SNOW;
  if (!snow && in->condition != WEATHER_RAIN && in->condition != WEATHER_STORM) {
    return;
  }
  const int top = STATUS_Y + STATUS_H;
  const int span = PANEL_Y - top;
  const int count = SCREEN_W / (snow ? 5 : 4);
  const int h = snow ? PX : 2 * PX;
  const int fall = (snow ? 1 : 3) * PX;
  graphics_context_set_fill_color(
      ctx, snow ? GColorWhite : PBL_IF_COLOR_ELSE(GColorBabyBlueEyes, GColorWhite));
  for (int i = 0; i < count; i++) {
    int x = SNAP(prv_scatter(i + 1) % SCREEN_W);
    const int y = top + SNAP((prv_scatter(i + 1000) % span + in->frame * fall) % span);
    if (snow && (in->frame / 2 + i) % 2) {
      x += PX;
    }
    if (y + h > PANEL_Y || prv_near(clock, x, y)) {
      continue;
    }
    graphics_fill_rect(ctx, GRect(x, y, PX, h), 0, GCornerNone);
  }
}

void scene_draw(GContext *ctx, const SceneInput *in, GRect clock, GRect label) {
  const SkyPhase phase = in->sky.phase;
  const ScenePalette *palette = scene_palette(phase, in->condition);

  prv_draw_sky(ctx, palette);
  if (phase == SKY_NIGHT && !prv_covered(in->condition)) {
    prv_draw_stars(ctx, in->animating && (in->frame / 2) % 2, clock);
  }
  prv_draw_celestial(ctx, in, clock);
#ifdef PBL_COLOR
  prv_draw_clouds(ctx, in, clock, label);
#else
  (void)label;
#endif
  prv_draw_lightning(ctx, in, clock);
  prv_draw_hills(ctx, palette, in->condition == WEATHER_SNOW);
  prv_draw_fog(ctx, in);
  prv_draw_ground(ctx, palette, in->condition == WEATHER_SNOW);
  prv_draw_precipitation(ctx, in, clock);
}
