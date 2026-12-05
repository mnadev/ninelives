#include "hud.h"
#include "layout.h"
#include "pixel.h"

#define BATTERY_CELLS 5

static const char BATTERY[][9] = {
  "ooooooo.",
  "o.....oo",
  "o.....oo",
  "ooooooo.",
};

// A phone with a cross beside it, as tall as the battery.
static const char PHONE_OFF[][8] = {
  "ooo.x.x",
  "o.o..x.",
  "o.o.x.x",
  "ooo....",
};

// Beside the number of days in a row the goal was reached.
static const char FLAME[][6] = {
  "..o..",
  ".oo..",
  ".oyo.",
  "oyyyo",
  ".ooo.",
};

// Beside the heart rate.
static const char HEART[][6] = {
  "oo.oo",
  "ooooo",
  ".ooo.",
  "..o..",
};

static const char CAT_HEAD[][8] = {
  "o.....o",
  "oo...oo",
  "ooooooo",
  "o.ooo.o",
  "ooooooo",
  ".ooooo.",
};

static const char CAT_HEAD_EMPTY[][8] = {
  "o.....o",
  "oo...oo",
  "o.ooo.o",
  "o.....o",
  "o.....o",
  ".ooooo.",
};

static const char TREND_UP[][6] = {
  "..o..",
  ".ooo.",
  "ooooo",
};

static const char TREND_DOWN[][6] = {
  "ooooo",
  ".ooo.",
  "..o..",
};

static void prv_uppercase(char *text) {
  for (; *text; text++) {
    if (*text >= 'a' && *text <= 'z') {
      *text -= 'a' - 'A';
    }
  }
}

// 12345 -> "12,345"
static void prv_format_count(char *buffer, size_t size, int32_t value) {
  char digits[12];
  snprintf(digits, sizeof(digits), "%ld", (long)(value < 0 ? 0 : value));
  const int length = strlen(digits);
  size_t out = 0;
  for (int i = 0; i < length && out + 1 < size; i++) {
    if (i > 0 && (length - i) % 3 == 0 && out + 2 < size) {
      buffer[out++] = ',';
    }
    buffer[out++] = digits[i];
  }
  buffer[out] = '\0';
}

static GSize prv_text_size(const char *text, GFont font) {
  return graphics_text_layout_get_content_size(text, font, GRect(0, 0, SCREEN_W, 64),
                                               GTextOverflowModeFill, GTextAlignmentLeft);
}

static void prv_draw_text(GContext *ctx, const char *text, GFont font, GRect box,
                          GTextAlignment align, GColor color) {
  graphics_context_set_text_color(ctx, color);
  graphics_draw_text(ctx, text, font, box, GTextOverflowModeFill, align, NULL);
}

// White text with a hard drop shadow so it reads on any sky.
static void prv_draw_on_sky(GContext *ctx, const char *text, GFont font, GRect box,
                            GTextAlignment align, GColor shadow, int offset) {
#ifdef PBL_COLOR
  const GRect shadow_box = GRect(box.origin.x + offset, box.origin.y + offset,
                                 box.size.w, box.size.h);
  prv_draw_text(ctx, text, font, shadow_box, align, shadow);
#endif
  prv_draw_text(ctx, text, font, box, align, GColorWhite);
}

GSize hud_battery_size(void) {
  return pixel_size(PIXEL_ART(BATTERY), PX);
}

void hud_draw_battery(GContext *ctx, GPoint origin, BatteryChargeState battery) {
  const PixelInk inks[] = { { 'o', GColorWhite } };
  pixel_draw(ctx, PIXEL_ART(BATTERY), origin, PX, inks, ARRAY_LENGTH(inks));

  int cells = (battery.charge_percent + 19) / 20;
  cells = cells < 1 ? 1 : (cells > BATTERY_CELLS ? BATTERY_CELLS : cells);
  GColor fill = GColorWhite;
#ifdef PBL_COLOR
  if (battery.is_charging || battery.is_plugged) {
    fill = GColorMalachite;
  } else if (battery.charge_percent <= 20) {
    fill = GColorRed;
  }
#endif
  graphics_context_set_fill_color(ctx, fill);
  graphics_fill_rect(ctx, GRect(origin.x + PX, origin.y + PX, cells * PX, 2 * PX), 0, GCornerNone);
}

// An icon in the date row with a number after it, like the streak's flame.
typedef struct {
  PixelArt art;
  PixelInk inks[2];
  char text[12];
  int text_w;
} StatusBadge;

static int prv_badge_width(const StatusBadge *badge) {
  return badge->text[0] ? pixel_size(badge->art, PX).w + PX + badge->text_w : 0;
}

// Icons sit on the battery's bottom row; the number lines up with the date.
static void prv_draw_badge(GContext *ctx, const StatusBadge *badge, int x, GFont font,
                           const ScenePalette *palette) {
  const GSize icon = pixel_size(badge->art, PX);
  pixel_draw(ctx, badge->art, GPoint(x, STATUS_ICON_Y + hud_battery_size().h - icon.h), PX,
             badge->inks, ARRAY_LENGTH(badge->inks));
  prv_draw_on_sky(ctx, badge->text, font,
                  GRect(x + icon.w + PX, STATUS_Y, badge->text_w + 4, STATUS_H),
                  GTextAlignmentLeft, palette->text_shadow, 1);
}

void hud_draw_status(GContext *ctx, const struct tm *now, BatteryChargeState battery,
                     bool connected, const ScenePalette *palette, int streak, int bpm) {
  char weekday[8];
  char month[8];
  char text[24];
  strftime(weekday, sizeof(weekday), "%a", now);
  strftime(month, sizeof(month), "%b", now);
  snprintf(text, sizeof(text), "%s %s %d", weekday, month, now->tm_mday);
  prv_uppercase(text);

  const GFont font = fonts_get_system_font(FONT_STATUS);
  const GSize battery_size = hud_battery_size();
  const PixelArt phone = PIXEL_ART(PHONE_OFF);
  const int phone_w = connected ? 0 : pixel_size(phone, PX).w + 2 * PX;
  const GSize text_size = prv_text_size(text, font);

  // In black and white the flame is an outline, like the sun.
  StatusBadge streak_badge = {
    .art = PIXEL_ART(FLAME),
    .inks = { { 'o', PBL_IF_COLOR_ELSE(GColorOrange, GColorWhite) },
              { 'y', PBL_IF_COLOR_ELSE(GColorYellow, GColorBlack) } },
  };
  StatusBadge heart_badge = {
    .art = PIXEL_ART(HEART),
    .inks = { { 'o', PBL_IF_COLOR_ELSE(GColorRed, GColorWhite) } },
  };
  if (streak >= 2) {
    snprintf(streak_badge.text, sizeof(streak_badge.text), "%d", streak);
    streak_badge.text_w = prv_text_size(streak_badge.text, font).w;
  }
  if (bpm > 0) {
    snprintf(heart_badge.text, sizeof(heart_badge.text), "%d", bpm);
    heart_badge.text_w = prv_text_size(heart_badge.text, font).w;
  }
  // What doesn't fit beside the date is left out, the streak first.
  const int gap = 2 * PX;
  const int room = PBL_IF_ROUND_ELSE(sky_screen_width_at(STATUS_Y + STATUS_H / 2) - 4 * PX,
                                     SCREEN_W - 2 * PANEL_PAD);
  const int fixed_w = text_size.w + gap + phone_w + battery_size.w;
  int streak_w = prv_badge_width(&streak_badge);
  int heart_w = prv_badge_width(&heart_badge);
  if (fixed_w + (heart_w ? heart_w + gap : 0) + (streak_w ? streak_w + gap : 0) > room) {
    streak_w = 0;
  }
  if (fixed_w + (heart_w ? heart_w + gap : 0) > room) {
    heart_w = 0;
  }
  const int badges_w = (streak_w ? streak_w + gap : 0) + (heart_w ? heart_w + gap : 0);

#ifdef PBL_ROUND
  // Date, badges and icons centred as one group.
  const int x = (SCREEN_W - (fixed_w + badges_w)) / 2;
  prv_draw_on_sky(ctx, text, font, GRect(x, STATUS_Y, text_size.w + 4, STATUS_H),
                  GTextAlignmentLeft, palette->text_shadow, 1);
  int badge_x = x + text_size.w + gap;
#else
  prv_draw_on_sky(ctx, text, font,
                  GRect(PANEL_PAD, STATUS_Y, SCREEN_W - 2 * PANEL_PAD, STATUS_H),
                  GTextAlignmentLeft, palette->text_shadow, 1);
  int badge_x = SCREEN_W - PANEL_PAD - phone_w - battery_size.w - badges_w;
#endif
  if (streak_w) {
    prv_draw_badge(ctx, &streak_badge, badge_x, font, palette);
    badge_x += streak_w + gap;
  }
  if (heart_w) {
    prv_draw_badge(ctx, &heart_badge, badge_x, font, palette);
    badge_x += heart_w + gap;
  }
  const int icons_x = badge_x;
  if (!connected) {
    const PixelInk inks[] = {
      { 'o', GColorWhite },
      { 'x', PBL_IF_COLOR_ELSE(GColorRed, GColorWhite) },
    };
    pixel_draw(ctx, phone, GPoint(icons_x, STATUS_ICON_Y), PX, inks, ARRAY_LENGTH(inks));
  }
  hud_draw_battery(ctx, GPoint(icons_x + phone_w, STATUS_ICON_Y), battery);
}

static const char *prv_clock_text(const struct tm *now) {
  static char text[8];
  const bool is_24h = clock_is_24h_style();
  strftime(text, sizeof(text), is_24h ? "%H:%M" : "%I:%M", now);
  return (!is_24h && text[0] == '0') ? text + 1 : text;
}

void hud_draw_clock(GContext *ctx, const struct tm *now, const ScenePalette *palette) {
  prv_draw_on_sky(ctx, prv_clock_text(now), fonts_get_system_font(FONT_TIME),
                  GRect(0, TIME_Y, SCREEN_W, TIME_H), GTextAlignmentCenter,
                  palette->text_shadow, 2);
}

GRect hud_clock_rect(const struct tm *now) {
  const GSize size = prv_text_size(prv_clock_text(now), fonts_get_system_font(FONT_TIME));
  return GRect((SCREEN_W - size.w) / 2, TIME_Y, size.w, TIME_H);
}

GRect hud_temperature_rect(GRect beside, int16_t degrees, GRect clock, GRect avoid,
                           int16_t lowest_bottom) {
  // Room for "-32768" and the two bytes of "°".
  char text[12];
  snprintf(text, sizeof(text), "%d°", degrees);
  const GSize size = prv_text_size(text, fonts_get_system_font(FONT_STATUS));
  const GRect box = sky_label_rect(beside, size, clock, avoid, lowest_bottom);
  if (box.size.w == 0) {
    return GRectZero;
  }
  // With its one-pixel shadow.
  return GRect(box.origin.x, box.origin.y, box.size.w + 1, box.size.h + 1);
}

void hud_draw_temperature(GContext *ctx, GRect box, int16_t degrees,
                          const ScenePalette *palette) {
  char text[12];
  snprintf(text, sizeof(text), "%d°", degrees);
  prv_draw_on_sky(ctx, text, fonts_get_system_font(FONT_STATUS),
                  GRect(box.origin.x, box.origin.y, box.size.w + 1, box.size.h - 1),
                  GTextAlignmentLeft, palette->text_shadow, 1);
}

static GColor prv_bar_color(const GameState *state) {
#ifdef PBL_COLOR
  if (state->is_dead) {
    return GColorPictonBlue;
  }
  switch (state->pace_state) {
    case PET_STATE_LAZY:
      return GColorYellow;
    case PET_STATE_DISTRESSED:
      return GColorRed;
    default:
      return GColorMalachite;
  }
#else
  return GColorWhite;
#endif
}

static void prv_draw_bar(GContext *ctx, GRect bar, int32_t value, int32_t total, GColor color,
                         int32_t marker) {
  int fill_w = total > 0 ? (int)((int64_t)bar.size.w * value / total) : 0;
  fill_w = fill_w < 0 ? 0 : (fill_w > bar.size.w ? bar.size.w : fill_w);
  if (value > 0 && fill_w < PX) {
    fill_w = PX;
  }
  fill_w = fill_w / PX * PX;

#ifdef PBL_COLOR
  graphics_context_set_fill_color(ctx, GColorDarkGray);
  graphics_fill_rect(ctx, bar, 0, GCornerNone);
#else
  graphics_context_set_stroke_color(ctx, GColorWhite);
  graphics_draw_rect(ctx, bar);
#endif
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_rect(ctx, GRect(bar.origin.x, bar.origin.y, fill_w, bar.size.h), 0, GCornerNone);

  // The point past which today is safe, when that's short of the goal.
  if (marker > 0 && marker < total) {
    const int x = bar.origin.x + (int)((int64_t)bar.size.w * marker / total) / PX * PX;
    graphics_context_set_fill_color(ctx, GColorWhite);
    graphics_fill_rect(ctx, GRect(x, bar.origin.y - PX, PX, bar.size.h + 2 * PX), 0, GCornerNone);
  }
}

static void prv_draw_lives(GContext *ctx, GPoint origin, int count) {
  const GSize size = pixel_size(PIXEL_ART(CAT_HEAD), PX);
  for (int i = 0; i < MAX_CATS; i++) {
    const bool alive = i < count;
    const PixelInk inks[] = {
      { 'o', alive ? GColorWhite : PBL_IF_COLOR_ELSE(GColorDarkGray, GColorWhite) },
    };
    PixelArt head = PIXEL_ART(CAT_HEAD_EMPTY);
    if (alive) {
      head = PIXEL_ART(CAT_HEAD);
    }
    pixel_draw(ctx, head, GPoint(origin.x + i * (size.w + PX), origin.y), PX, inks,
               ARRAY_LENGTH(inks));
  }
}

static int prv_lives_width(void) {
  return MAX_CATS * pixel_size(PIXEL_ART(CAT_HEAD), PX).w + (MAX_CATS - 1) * PX;
}

void hud_draw_panel(GContext *ctx, const GameState *state) {
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, GRect(0, PANEL_Y, SCREEN_W, SCREEN_H - PANEL_Y), 0, GCornerNone);

  // Dead cats show how far along the walk to bring one back is.
  const bool dead = state->is_dead;
  const int32_t value = dead ? state->resurrection_progress : state->steps;
  const int32_t total = dead ? state->resurrection_goal : state->step_goal;

  char steps_text[16];
  char goal_text[16];
  prv_format_count(steps_text, sizeof(steps_text), dead && value > total ? total : value);
  prv_format_count(goal_text, sizeof(goal_text), total);

  const GFont goal_font = fonts_get_system_font(FONT_GOAL);
  const GFont label_font = fonts_get_system_font(FONT_STATUS);
  const GSize goal_size = prv_text_size(goal_text, goal_font);
  const char *label = "REVIVE";
  const int badge_w = dead ? prv_text_size(label, label_font).w : prv_lives_width();

  // Row 1: today's steps, then the lives (or what reviving means). A huge
  // day drops to smaller type rather than running into them.
  const int gap = 3 * PX;
  GFont steps_font = fonts_get_system_font(FONT_STEPS);
  GSize steps_size = prv_text_size(steps_text, steps_font);
  int steps_y = STEPS_Y;
  if (steps_size.w + gap + badge_w > ROW1_W) {
    steps_font = label_font;
    steps_size = prv_text_size(steps_text, steps_font);
    steps_y = STEPS_Y + STEPS_SMALL_DY;
  }
#ifdef PBL_ROUND
  const int steps_x = (SCREEN_W - steps_size.w - gap - badge_w) / 2;
  const int badge_x = steps_x + steps_size.w + gap;
#else
  const int steps_x = PANEL_PAD;
  const int badge_x = SCREEN_W - PANEL_PAD - badge_w;
#endif
  prv_draw_text(ctx, steps_text, steps_font, GRect(steps_x, steps_y, steps_size.w + 2, 36),
                GTextAlignmentLeft, GColorWhite);
  if (dead) {
    prv_draw_text(ctx, label, label_font, GRect(badge_x, LIVES_Y - 4, badge_w + 2, 24),
                  GTextAlignmentLeft, PBL_IF_COLOR_ELSE(GColorPictonBlue, GColorWhite));
  } else {
    prv_draw_lives(ctx, GPoint(badge_x, LIVES_Y), state->cat_count);
  }

  // Row 2 on a break, or without a step count to fill the bar: a word instead.
  const char *note = state->on_break ? "ON A BREAK"
                     : (state->health_off && !dead ? "IS HEALTH ON?" : NULL);
  if (note) {
    prv_draw_text(ctx, note, label_font,
                  PBL_IF_ROUND_ELSE(GRect(0, GOAL_Y, SCREEN_W, 24),
                                    GRect(PANEL_PAD, GOAL_Y, SCREEN_W - 2 * PANEL_PAD, 24)),
                  PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft),
                  PBL_IF_COLOR_ELSE(GColorPictonBlue, GColorWhite));
    return;
  }

  // Row 2: the bar, ending in the number it's heading for, with an arrow when
  // the smart goal moved since yesterday.
  const int trend = dead ? 0 : state->goal_trend;
  // Chosen with an if: the SDK's GCC 4.7 folds a ?: between two PIXEL_ART
  // literals into always using the second one.
  PixelArt arrow = PIXEL_ART(TREND_DOWN);
  if (trend > 0) {
    arrow = PIXEL_ART(TREND_UP);
  }
  const GSize arrow_size = pixel_size(arrow, PX);
  const int goal_gap = 2 * PX;
  const int arrow_w = trend ? arrow_size.w + PX : 0;
  const int bar_w = (SCREEN_W - 2 * PANEL_PAD - goal_size.w - goal_gap - arrow_w) / PX * PX;
  const int32_t marker = dead ? 0 : state->survival_steps;
  prv_draw_bar(ctx, GRect(PANEL_PAD, BAR_Y, bar_w, BAR_H), value, total, prv_bar_color(state),
               marker);
  const int goal_x = PANEL_PAD + bar_w + goal_gap;
  if (trend) {
    const PixelInk inks[] = {
      { 'o', trend > 0 ? PBL_IF_COLOR_ELSE(GColorMalachite, GColorWhite)
                       : PBL_IF_COLOR_ELSE(GColorLightGray, GColorWhite) },
    };
    pixel_draw(ctx, arrow, GPoint(goal_x, BAR_Y + (BAR_H - arrow_size.h) / 2 / PX * PX), PX,
               inks, ARRAY_LENGTH(inks));
  }
  prv_draw_text(ctx, goal_text, goal_font, GRect(goal_x + arrow_w, GOAL_Y, goal_size.w + 2, 24),
                GTextAlignmentLeft, PBL_IF_COLOR_ELSE(GColorLightGray, GColorWhite));
}
