// NineLives: a watchface whose cats live or die by your daily steps.
#include <pebble.h>
#include <stdlib.h>
#include "game.h"
#include "hud.h"
#include "layout.h"
#include "scene.h"
#include "sprites.h"
#include "weather.h"
#ifdef NINELIVES_DEMO
#include "demo.h"
#endif

#define FRAME_MS 200
// Every minute the scene comes alive for a few seconds.
#define ANIM_FRAMES (4000 / FRAME_MS)
// A tap's speech bubble says how the cat feels, then how far there is to go.
#define BUBBLE_FRAMES (3200 / FRAME_MS)
#define BUBBLE_INFO_FRAMES (BUBBLE_FRAMES / 2)

typedef struct {
  int16_t x;
  int16_t target_x;
  // The stretch of grass this cat wanders, so a group stays spread out.
  int16_t min_x;
  int16_t max_x;
  bool back;
  CatFacing facing;
  uint8_t frame_offset;
} Cat;

static Window *s_window;
// The scene (sky, cats and steps panel), and above it the date and clock.
static Layer *s_canvas;
static Layer *s_clock_layer;
static AppTimer *s_frame_timer;
static uint16_t s_frame;
static uint8_t s_anim_frames_left;
static uint8_t s_bubble_frames_left;
static int8_t s_hop_frame = -1;
static Cat s_cats[MAX_CATS];
static int s_laid_out_count = -1;
static bool s_connected = true;
// How far a Timeline Quick View has pushed the scene and the clock up.
static int16_t s_scene_shift;
static int16_t s_clock_shift;
// Whether the last redraw showed the overnight news: a flick only reads news
// that could be seen, not news a Quick View was hiding.
static bool s_news_on_screen;

// A tap makes every cat hop.
static const int8_t HOP_OFFSETS[] = { -3 * PX, -5 * PX, -4 * PX, -2 * PX };

// --- Inputs (real, or canned scenes in demo builds) -------------------------

static const GameState *prv_state(void) {
#ifdef NINELIVES_DEMO
  return demo_state();
#else
  return game_get_state();
#endif
}

static const GameSettings *prv_settings(void) {
#ifdef NINELIVES_DEMO
  return demo_settings();
#else
  return game_get_settings();
#endif
}

static struct tm prv_now(void) {
#ifdef NINELIVES_DEMO
  return demo_now();
#else
  const time_t now = time(NULL);
  return *localtime(&now);
#endif
}

static BatteryChargeState prv_battery(void) {
#ifdef NINELIVES_DEMO
  return demo_battery();
#else
  return battery_state_service_peek();
#endif
}

static WeatherNow prv_weather(void) {
#ifdef NINELIVES_DEMO
  return demo_weather();
#else
  return weather_now(time(NULL));
#endif
}

// The moment `now` describes: a canned time on today's date in demo builds.
static time_t prv_now_time(const struct tm *now) {
#ifdef NINELIVES_DEMO
  return time_start_of_today() + (now->tm_hour * 60 + now->tm_min) * SECONDS_PER_MINUTE;
#else
  (void)now;
  return time(NULL);
#endif
}

static bool prv_connected(void) {
#ifdef NINELIVES_DEMO
  return demo_connected();
#else
  return s_connected;
#endif
}

// 0: no speech bubble, 1: the mood word, 2: the steps still to go.
static int prv_bubble_phase(void) {
#ifdef NINELIVES_DEMO
  if (demo_bubble()) {
    return demo_bubble();
  }
#endif
  if (s_bubble_frames_left == 0) {
    return 0;
  }
  return s_bubble_frames_left > BUBBLE_INFO_FRAMES ? 1 : 2;
}

// --- Cats -------------------------------------------------------------------

static bool prv_animating(void) {
  return s_anim_frames_left > 0;
}

static int prv_hop_offset(void) {
  return s_hop_frame >= 0 ? HOP_OFFSETS[s_hop_frame] : 0;
}

static void prv_pick_target(Cat *cat) {
  cat->target_x = (cat->min_x + rand() % (cat->max_x - cat->min_x + 1)) / PX * PX;
}

static void prv_layout_cats(int count) {
  // Each cat's stretch of the walkable width, in percent, and where it starts.
  // Extra cats stand behind the first, one to each side.
  typedef struct {
    uint8_t from;
    uint8_t to;
    uint8_t start;
  } Zone;
  static const Zone ZONES[MAX_CATS][MAX_CATS] = {
    { { 0, 100, 50 } },
    { { 0, 55, 26 }, { 45, 100, 78 } },
    { { 30, 70, 50 }, { 0, 22, 4 }, { 78, 100, 96 } },
  };
  if (count <= 0 || count > MAX_CATS) {
    return;
  }
  for (int i = 0; i < count; i++) {
    Cat *cat = &s_cats[i];
    const Zone *zone = &ZONES[count - 1][i];
    // Back-row cats can be drawn smaller, which leaves them more room.
    const int w = sprites_cat_width(i);
    const int span = SCREEN_W - w - 2 * CAT_MARGIN;
    cat->min_x = CAT_MARGIN + span * zone->from / 100;
    cat->max_x = CAT_MARGIN + span * zone->to / 100;
    cat->x = (CAT_MARGIN + span * zone->start / 100) / PX * PX;
    cat->back = i > 0;
    cat->facing = cat->x + w / 2 <= SCREEN_W / 2 ? CAT_FACING_RIGHT : CAT_FACING_LEFT;
    cat->frame_offset = i;
    prv_pick_target(cat);
  }
}

static void prv_sync_cats(void) {
  const int count = prv_state()->cat_count;
  if (count != s_laid_out_count) {
    prv_layout_cats(count);
    s_laid_out_count = count;
  }
}

static void prv_wander(Cat *cat) {
  if (cat->x == cat->target_x) {
    prv_pick_target(cat);
    return;
  }
  cat->facing = cat->x < cat->target_x ? CAT_FACING_RIGHT : CAT_FACING_LEFT;
  cat->x += cat->x < cat->target_x ? PX : -PX;
}

static CatPose prv_pose(PetState state) {
  switch (state) {
    case PET_STATE_ENERGETIC:
      return CAT_POSE_WALK;
    case PET_STATE_DISTRESSED:
      return CAT_POSE_DISTRESSED;
    case PET_STATE_SLEEPING:
      return CAT_POSE_SLEEP;
    case PET_STATE_CHARGING:
      return CAT_POSE_BOX;
    default:
      return CAT_POSE_SIT;
  }
}

static CatBreed prv_breed(const GameSettings *settings, int index) {
  return (CatBreed)((settings->cat_breed + index) % NUM_CAT_BREEDS);
}

// What the cats wear outside: a hat in snow, an umbrella in rain and storms.
static CatGear prv_gear(const WeatherNow *weather) {
  if (!weather->current) {
    return CAT_GEAR_NONE;
  }
  switch (weather->condition) {
    case WEATHER_SNOW:
      return CAT_GEAR_HAT;
    case WEATHER_RAIN:
    case WEATHER_STORM:
      return CAT_GEAR_UMBRELLA;
    default:
      return CAT_GEAR_NONE;
  }
}

// The top of the tallest cat on the grass wearing `gear`, whatever its pose.
static int prv_cats_top(const GameState *state, CatGear gear) {
  int top = SCREEN_H;
  for (int i = 0; i < state->cat_count && i < MAX_CATS; i++) {
    const int lane = s_cats[i].back ? LANE_BACK_Y : LANE_FRONT_Y;
    const int cat_top = lane - sprites_cat_reach(i, gear);
    if (cat_top < top) {
      top = cat_top;
    }
  }
  return top;
}

// The smallest box holding both `a` and `b`.
static GRect prv_union(GRect a, GRect b) {
  const int left = a.origin.x < b.origin.x ? a.origin.x : b.origin.x;
  const int top = a.origin.y < b.origin.y ? a.origin.y : b.origin.y;
  const int a_right = a.origin.x + a.size.w;
  const int b_right = b.origin.x + b.size.w;
  const int a_bottom = a.origin.y + a.size.h;
  const int b_bottom = b.origin.y + b.size.h;
  return GRect(left, top, (a_right > b_right ? a_right : b_right) - left,
               (a_bottom > b_bottom ? a_bottom : b_bottom) - top);
}

// A sleeping cat's Zzz, over its gear; returns `box` grown to hold it.
static GRect prv_draw_zzz(GContext *ctx, int index, uint8_t frame, GRect cat, GRect box) {
  GPoint origin;
  GBitmap *zzz = sprites_zzz(index, frame, &origin);
  if (!zzz) {
    return box;
  }
  const GSize size = gbitmap_get_bounds(zzz).size;
  const GRect rect = GRect(cat.origin.x + origin.x, cat.origin.y + origin.y, size.w, size.h);
  graphics_draw_bitmap_in_rect(ctx, zzz, rect);
  return prv_union(box, rect);
}

// Draws a cat with its gear on its head and, asleep, its Zzz over both;
// returns the box around them.
static GRect prv_draw_cat(GContext *ctx, int index, const GameState *state,
                          const GameSettings *settings, CatGear gear) {
  const Cat *cat = &s_cats[index];
  const CatPose pose = prv_pose(state->pet_state);
  const CatFacing facing = sprites_facing(pose, cat->facing);
  const uint8_t frame = prv_animating()
      ? (s_frame + cat->frame_offset) % sprites_pose_frames(pose)
      : (pose == CAT_POSE_WALK ? 1 : 0);
  GBitmap *bitmap = sprites_cat(index, prv_breed(settings, index), pose, frame, facing);
  if (!bitmap) {
    return GRectZero;
  }
  const GSize size = gbitmap_get_bounds(bitmap).size;
  const int lane_y = cat->back ? LANE_BACK_Y : LANE_FRONT_Y;
  const GRect frame_rect = GRect(cat->x, lane_y - size.h + prv_hop_offset(), size.w, size.h);
  graphics_draw_bitmap_in_rect(ctx, bitmap, frame_rect);

  GRect box = frame_rect;
  GPoint anchor;
  GBitmap *worn = sprites_gear(index, gear, facing, &anchor);
  if (worn) {
    const GPoint head = sprites_cat_head(index, pose, frame, facing);
    const GSize worn_size = gbitmap_get_bounds(worn).size;
    const GRect worn_rect = GRect(frame_rect.origin.x + head.x - anchor.x,
                                  frame_rect.origin.y + head.y - anchor.y,
                                  worn_size.w, worn_size.h);
    graphics_draw_bitmap_in_rect(ctx, worn, worn_rect);
    box = prv_union(box, worn_rect);
  }
  if (pose == CAT_POSE_SLEEP) {
    box = prv_draw_zzz(ctx, index, frame, frame_rect, box);
  }
  return box;
}

static void prv_draw_butterfly(GContext *ctx, GRect cat) {
  GBitmap *bitmap = sprites_butterfly(s_frame);
  if (!bitmap) {
    return;
  }
  const GSize size = gbitmap_get_bounds(bitmap).size;
  const bool right = cat.origin.x + cat.size.w + size.w + 4 * PX < SCREEN_W;
  const int x = right ? cat.origin.x + cat.size.w - 2 * PX + (s_frame % 3) * PX
                      : cat.origin.x - size.w + 2 * PX - (s_frame % 3) * PX;
  const int y = cat.origin.y - 2 * PX - (s_frame % 2) * 2 * PX;
  graphics_draw_bitmap_in_rect(ctx, bitmap, GRect(x, y, size.w, size.h));
}

// Draws the cats, back row first; returns the main cat's box, gear included.
static GRect prv_draw_cats(GContext *ctx, const GameState *state, const GameSettings *settings,
                           CatGear gear) {
  GRect main_cat = GRectZero;
  for (int pass = 0; pass < 2; pass++) {
    for (int i = 0; i < state->cat_count && i < MAX_CATS; i++) {
      if (s_cats[i].back == (pass == 0)) {
        const GRect rect = prv_draw_cat(ctx, i, state, settings, gear);
        if (i == 0) {
          main_cat = rect;
        }
      }
    }
  }

  if (state->pet_state == PET_STATE_ENERGETIC && prv_animating()) {
    prv_draw_butterfly(ctx, main_cat);
  }
  if (state->pet_state == PET_STATE_LOW_BATTERY && (!prv_animating() || (s_frame / 2) % 2)) {
    const GSize size = hud_battery_size();
    hud_draw_battery(ctx, GPoint(main_cat.origin.x + main_cat.size.w / 2 - size.w / 2 + 2 * PX,
                                 main_cat.origin.y - size.h - PX),
                     prv_battery());
  }
  return main_cat;
}

static uint8_t prv_ghost_frame(void) {
  return prv_animating() ? s_frame / 2 : 0;
}

// The ghost floats `lift` art pixels over the tombstone, bobbing between 1 and 2.
static GRect prv_ghost_rect(GSize stone, GSize ghost, int lift) {
  return GRect((SCREEN_W - ghost.w) / 2 / PX * PX, LANE_FRONT_Y - stone.h - ghost.h - lift * PX,
               ghost.w, ghost.h);
}

// The sky the ghost takes up as it bobs, which the temperature keeps off.
static GRect prv_ghost_space(void) {
  GBitmap *stone = sprites_tombstone();
  GBitmap *ghost = sprites_ghost(prv_ghost_frame());
  if (!stone || !ghost) {
    return GRectZero;
  }
  const GRect high = prv_ghost_rect(gbitmap_get_bounds(stone).size,
                                    gbitmap_get_bounds(ghost).size, 2);
  return GRect(high.origin.x, high.origin.y, high.size.w, high.size.h + PX);
}

// A tombstone with the cat's ghost bobbing above it; returns the ghost's frame.
// The ghost floats just under the clock, so a Quick View can push it behind
// the digits ending at `digits_bottom`; then it stays out of sight and the
// stone is the one that speaks.
static GRect prv_draw_grave(GContext *ctx, int digits_bottom) {
  GBitmap *stone = sprites_tombstone();
  if (!stone) {
    return GRectZero;
  }
  const GSize stone_size = gbitmap_get_bounds(stone).size;
  const int stone_x = (SCREEN_W - stone_size.w) / 2 / PX * PX;
  const int stone_y = LANE_FRONT_Y - stone_size.h;
  graphics_draw_bitmap_in_rect(ctx, stone, GRect(stone_x, stone_y, stone_size.w, stone_size.h));

  const uint8_t ghost_frame = prv_ghost_frame();
  GBitmap *ghost = sprites_ghost(ghost_frame);
  if (!ghost || prv_ghost_space().origin.y < digits_bottom) {
    return GRect(stone_x, stone_y, stone_size.w, stone_size.h);
  }
  const GRect ghost_rect = prv_ghost_rect(stone_size, gbitmap_get_bounds(ghost).size,
                                          ghost_frame % 2 ? 2 : 1);
  graphics_draw_bitmap_in_rect(ctx, ghost, ghost_rect);
  return ghost_rect;
}

// --- Speech bubble ----------------------------------------------------------

static const char *prv_bubble_text(const GameState *state) {
  if (state->is_dead) {
    return "boo!";
  }
  switch (state->pet_state) {
    case PET_STATE_SLEEPING:
      return "zzz";
    case PET_STATE_CHARGING:
      return "cozy!";
    case PET_STATE_LOW_BATTERY:
      return "low!";
    case PET_STATE_DISTRESSED:
      return "walk!";
    case PET_STATE_LAZY:
      return state->on_break ? "resting" : (state->health_off ? "meow?" : "walk?");
    default:
      return state->steps >= state->step_goal ? "yum!" : "meow!";
  }
}

// "1.2k to go": what's left of today's goal, or of the walk to bring a cat
// back; once the goal is met, "5 days!" for a run of days. False when there's
// nothing worth saying.
static bool prv_bubble_info(const GameState *state, char *buffer, size_t size) {
  if (state->health_off || state->on_break || state->pet_state == PET_STATE_SLEEPING) {
    return false;
  }
  const int32_t left = state->is_dead ? state->resurrection_goal - state->resurrection_progress
                                      : state->step_goal - state->steps;
  if (left <= 0) {
    if (state->is_dead || state->streak < 2) {
      return false;
    }
    snprintf(buffer, size, "%d days!", state->streak);
    return true;
  }
  if (left < 1000) {
    snprintf(buffer, size, "%ld to go", (long)left);
  } else if (left < 10000 && (left + 50) / 100 % 10) {
    const long tenths = (left + 50) / 100;
    snprintf(buffer, size, "%ld.%ldk to go", tenths / 10, tenths % 10);
  } else {
    snprintf(buffer, size, "%ldk to go", (long)((left + 500) / 1000));
  }
  return true;
}

// What changed overnight, said until a tap reads it; NULL when nothing did.
static const char *prv_news_text(const GameState *state, char *buffer, size_t size) {
  switch (state->news) {
    // The ghost floats just under the clock, so its bubble goes beside it and
    // has to be short.
    case GAME_NEWS_GONE:
      return "bye!";
    case GAME_NEWS_LOST:
      if (state->news_value > 1) {
        snprintf(buffer, size, "%d cats left", state->news_value);
        return buffer;
      }
      return "a cat left";
    case GAME_NEWS_BACK:
      return "I'm back!";
    case GAME_NEWS_JOINED:
      return "new cat!";
    case GAME_NEWS_STREAK:
      snprintf(buffer, size, "%d days!", state->news_value);
      return buffer;
    default:
      return NULL;
  }
}

static int prv_clamp(int value, int low, int high) {
  return value < low ? low : (value > high ? high : value);
}

// Above the speaker when there's room under the clock and off the
// temperature's `label`, otherwise beside it, its tail pointing at the speaker.
static void prv_draw_bubble(GContext *ctx, GRect speaker, const char *text, int clock_bottom,
                            GRect label) {
  const GFont font = fonts_get_system_font(FONT_BUBBLE);
  const GSize text_size = graphics_text_layout_get_content_size(
      text, font, GRect(0, 0, SCREEN_W, 40), GTextOverflowModeFill, GTextAlignmentCenter);
  const GSize size = GSize((text_size.w + 6 * PX) / PX * PX, (text_size.h + 2 * PX) / PX * PX);
  const GRect box = sky_bubble_rect(speaker, size, clock_bottom, label);
  const int bottom = box.origin.y + box.size.h;

  GRect tail;
  if (bottom <= speaker.origin.y) {
    const int center_x = speaker.origin.x + speaker.size.w / 2;
    tail = GRect(prv_clamp(center_x, box.origin.x + 2 * PX, box.origin.x + box.size.w - 3 * PX),
                 bottom, PX, PX);
  } else {
    const bool right = box.origin.x >= speaker.origin.x + speaker.size.w;
    tail = GRect(right ? box.origin.x - PX : box.origin.x + box.size.w, bottom - 2 * PX, PX, PX);
  }

  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, box, PX * 2, GCornersAll);
  graphics_fill_rect(ctx, tail, 0, GCornerNone);
  graphics_context_set_text_color(ctx, GColorBlack);
  graphics_draw_text(ctx, text, font, GRect(box.origin.x, box.origin.y - 1, box.size.w, box.size.h),
                     GTextOverflowModeFill, GTextAlignmentCenter, NULL);
}

// --- Drawing ----------------------------------------------------------------

// The sky at `now`: real sunrise and sunset when the weather brought them.
static SceneInput prv_scene_input(const struct tm *now, const WeatherNow *weather) {
  const int minute = now->tm_hour * 60 + now->tm_min;
  return (SceneInput) {
    .sky = sky_state(prv_now_time(now), minute, weather->has_sun ? &weather->sun : NULL),
    .condition = weather->condition,
    .local_minute = minute,
    .animating = prv_animating(),
    .frame = s_frame,
  };
}

// Everything but the date and clock, drawn shifted up by s_scene_shift.
static void prv_canvas_update(Layer *layer, GContext *ctx) {
  const GameState *state = prv_state();
  const struct tm now = prv_now();
  const WeatherNow weather = prv_weather();
  const SceneInput scene = prv_scene_input(&now, &weather);
  // Where the clock layer's digits land in this layer's coordinates.
  const int clock_dy = s_scene_shift - s_clock_shift;
  GRect clock = hud_clock_rect(&now);
  clock.origin.y += clock_dy;

  CatGear gear = state->is_dead ? CAT_GEAR_NONE : prv_gear(&weather);
  // A Timeline Quick View can bring the clock's digits down to the cats'
  // heads; then they go without hats and umbrellas rather than wear them
  // behind the digits. On a round screen it can leave no room under the
  // clock even for bare cats or the grave: they step out until it closes.
  const int digits_bottom = clock.origin.y + TIME_DIGITS_H;
  if (prv_cats_top(state, gear) < digits_bottom) {
    gear = CAT_GEAR_NONE;
  }
  const bool cats_shown = PBL_IF_ROUND_ELSE(
      (state->is_dead ? prv_ghost_space().origin.y : prv_cats_top(state, CAT_GEAR_NONE))
          >= digits_bottom,
      true);
  // The temperature beside the sun or moon is placed before the sky is drawn,
  // so the drifting clouds can keep off it.
  GRect label = GRectZero;
  const GRect sky_body = weather.current ? scene_celestial_rect(&scene, clock) : GRectZero;
  if (sky_body.size.w) {
    // Above the tallest cat, hat or umbrella included, and off a dead cat's ghost.
    const int cats_line = prv_cats_top(state, gear) - PX;
    label = hud_temperature_rect(sky_body, weather.degrees, clock,
                                 state->is_dead ? prv_ghost_space() : GRectZero,
                                 cats_line < SKY_LABEL_LOWEST_Y ? cats_line : SKY_LABEL_LOWEST_Y);
  }
  scene_draw(ctx, &scene, clock, label);
  if (label.size.w) {
    hud_draw_temperature(ctx, label, weather.degrees,
                         scene_palette(scene.sky.phase, scene.condition));
  }

  hud_draw_panel(ctx, state);
  s_news_on_screen = false;
  if (!cats_shown) {
    return;
  }
  graphics_context_set_compositing_mode(ctx, GCompOpSet);
  const GRect speaker = state->is_dead ? prv_draw_grave(ctx, digits_bottom)
                                       : prv_draw_cats(ctx, state, prv_settings(), gear);
  graphics_context_set_compositing_mode(ctx, GCompOpAssign);

  // A tap's bubble, or else the overnight news, held still until a tap.
  char info[24];
  const int phase = prv_bubble_phase();
  const char *text = prv_news_text(state, info, sizeof(info));
  s_news_on_screen = text && !phase;
  if (phase) {
    text = phase == 2 && prv_bubble_info(state, info, sizeof(info))
           ? info : prv_bubble_text(state);
  }
  if (text) {
    prv_draw_bubble(ctx, speaker, text, CLOCK_BOTTOM + clock_dy, label);
  }
}

static void prv_clock_update(Layer *layer, GContext *ctx) {
  const struct tm now = prv_now();
  const WeatherNow weather = prv_weather();
  const SceneInput scene = prv_scene_input(&now, &weather);
  const ScenePalette *palette = scene_palette(scene.sky.phase, scene.condition);
  // Pushed up by a Quick View, the date row would only show as a sliver.
  if (s_clock_shift == 0) {
    const GameState *state = prv_state();
    hud_draw_status(ctx, &now, prv_battery(), prv_connected(), palette, state->streak,
                    state->heart_rate);
  }
  hud_draw_clock(ctx, &now, palette);
}

// --- Animation --------------------------------------------------------------

static void prv_frame_tick(void *data);

static void prv_schedule_frame(void) {
  if (!s_frame_timer) {
    s_frame_timer = app_timer_register(FRAME_MS, prv_frame_tick, NULL);
  }
}

static void prv_animate(void) {
  s_anim_frames_left = ANIM_FRAMES;
  prv_schedule_frame();
  layer_mark_dirty(s_canvas);
}

static void prv_frame_tick(void *data) {
  s_frame_timer = NULL;
  s_frame++;
  if (s_hop_frame >= 0 && ++s_hop_frame >= (int)ARRAY_LENGTH(HOP_OFFSETS)) {
    s_hop_frame = -1;
  }
  if (s_bubble_frames_left > 0) {
    s_bubble_frames_left--;
  }
  if (s_anim_frames_left > 0) {
    s_anim_frames_left--;
    const GameState *state = prv_state();
    if (state->pet_state == PET_STATE_ENERGETIC) {
      for (int i = 0; i < state->cat_count && i < MAX_CATS; i++) {
        prv_wander(&s_cats[i]);
      }
    }
  }
  layer_mark_dirty(s_canvas);
  if (s_anim_frames_left > 0 || s_bubble_frames_left > 0 || s_hop_frame >= 0) {
    prv_schedule_frame();
  }
}

// --- Events -----------------------------------------------------------------

static void prv_refresh(void) {
  prv_sync_cats();
  layer_mark_dirty(s_canvas);
}

// Asks the phone for fresh weather when it's due and the phone is in reach.
static void prv_maybe_request_weather(void) {
#ifdef NINELIVES_DEMO
  return;
#endif
  const time_t now = time(NULL);
  if (!connection_service_peek_pebble_app_connection()
      || !weather_should_request(now, prv_state()->saving_battery)) {
    return;
  }
  DictionaryIterator *out;
  if (app_message_outbox_begin(&out) != APP_MSG_OK) {
    return;
  }
  dict_write_uint8(out, MESSAGE_KEY_WeatherRequest, 1);
  if (app_message_outbox_send() == APP_MSG_OK) {
    weather_note_request(now);
  }
}

static void prv_tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  game_update();
  prv_refresh();
  // Let the battery rest while you sleep, while it's low or being saved, or
  // when playtime is turned off. A ghost or a cat in a box would otherwise
  // play all night.
  const GameState *state = prv_state();
  if (prv_settings()->animate_every_minute && !state->is_low_battery && !state->saving_battery
      && !state->is_sleeping && state->pet_state != PET_STATE_SLEEPING) {
    prv_animate();
  }
  prv_maybe_request_weather();
}

static void prv_health_handler(HealthEventType event, void *context) {
  if (event == HealthEventMovementUpdate || event == HealthEventSignificantUpdate
      || event == HealthEventSleepUpdate) {
    game_update();
    prv_refresh();
  }
}

static void prv_battery_handler(BatteryChargeState charge) {
  game_update();
  prv_refresh();
}

static void prv_connection_handler(bool connected) {
  s_connected = connected;
  layer_mark_dirty(s_clock_layer);
}

// A Timeline Quick View covers the bottom of the screen: slide the scene up so
// the cats and the steps panel stay in view, and the clock up to make room.
static void prv_fit_unobstructed(void) {
  Layer *root = window_get_root_layer(s_window);
  const GRect bounds = layer_get_bounds(root);
  const int covered = bounds.size.h - layer_get_unobstructed_bounds(root).size.h;
  s_scene_shift = covered;
  s_clock_shift = covered < CLOCK_COMPACT_DY ? covered : CLOCK_COMPACT_DY;
  layer_set_frame(s_canvas, GRect(0, -s_scene_shift, bounds.size.w, bounds.size.h));
  layer_set_frame(s_clock_layer, GRect(0, -s_clock_shift, bounds.size.w, bounds.size.h));
}

static void prv_unobstructed_change(AnimationProgress progress, void *context) {
  prv_fit_unobstructed();
}

static void prv_tap_handler(AccelAxisType axis, int32_t direction) {
#ifdef NINELIVES_DEMO
  demo_next();
  prv_refresh();
  return;
#endif
  if (s_news_on_screen) {
    game_read_news();
  }
  s_hop_frame = 0;
  s_bubble_frames_left = BUBBLE_FRAMES;
  prv_animate();
}

// Weather updates and the settings page both arrive here; only a settings
// change gets the little burst of animation that says it was received.
static void prv_inbox_received(DictionaryIterator *iter, void *context) {
  weather_on_message(iter);
  const bool settings = game_on_settings_received(iter);
  prv_refresh();
  if (settings) {
    prv_animate();
  }
  prv_maybe_request_weather();
}

static void prv_inbox_dropped(AppMessageResult reason, void *context) {
  APP_LOG(APP_LOG_LEVEL_WARNING, "Inbox dropped: %d", reason);
}

static void prv_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  const GRect bounds = layer_get_bounds(root);
  s_canvas = layer_create(bounds);
  layer_set_update_proc(s_canvas, prv_canvas_update);
  layer_add_child(root, s_canvas);
  s_clock_layer = layer_create(bounds);
  layer_set_update_proc(s_clock_layer, prv_clock_update);
  layer_add_child(root, s_clock_layer);
  prv_fit_unobstructed();

  srand((unsigned int)time(NULL));
  scene_init();
  prv_refresh();
  prv_animate();
}

static void prv_window_unload(Window *window) {
  if (s_frame_timer) {
    app_timer_cancel(s_frame_timer);
    s_frame_timer = NULL;
  }
  layer_destroy(s_clock_layer);
  layer_destroy(s_canvas);
  sprites_deinit();
}

static void prv_init(void) {
  game_init();
  weather_init();
#ifdef NINELIVES_DEMO
  demo_init();
#endif

  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = prv_window_load,
    .unload = prv_window_unload,
  });
  window_stack_push(s_window, true);

  tick_timer_service_subscribe(MINUTE_UNIT, prv_tick_handler);
  health_service_events_subscribe(prv_health_handler, NULL);
  battery_state_service_subscribe(prv_battery_handler);
  accel_tap_service_subscribe(prv_tap_handler);
  s_connected = connection_service_peek_pebble_app_connection();
  connection_service_subscribe((ConnectionHandlers) {
    .pebble_app_connection_handler = prv_connection_handler,
  });
  unobstructed_area_service_subscribe((UnobstructedAreaHandlers) {
    .change = prv_unobstructed_change,
  }, NULL);

  app_message_register_inbox_received(prv_inbox_received);
  app_message_register_inbox_dropped(prv_inbox_dropped);
  app_message_open(256, 64);
}

static void prv_deinit(void) {
  unobstructed_area_service_unsubscribe();
  connection_service_unsubscribe();
  accel_tap_service_unsubscribe();
  battery_state_service_unsubscribe();
  health_service_events_unsubscribe();
  tick_timer_service_unsubscribe();
  game_deinit();
  window_destroy(s_window);
}

int main(void) {
  prv_init();
  app_event_loop();
  prv_deinit();
}
