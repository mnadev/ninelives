// Host-side tests for the sun-time arithmetic in src/c/sky.c.
// Run with tests/run.sh.
#include "check.h"
#include "sky.h"

// 2026-12-04: sunrise 07:00, sunset 16:30.
static SunTimes prv_dec4(void) {
  const time_t day = shim_day(2026, 12, 4);
  return (SunTimes){ day + 7 * SECONDS_PER_HOUR, day + 16 * SECONDS_PER_HOUR + 30 * SECONDS_PER_MINUTE };
}
static time_t prv_at(int dec_day, int h, int m) {
  return shim_day(2026, 12, dec_day) + h * SECONDS_PER_HOUR + m * SECONDS_PER_MINUTE;
}
#define AT(d, h, m) prv_at(d, h, m), (h) * 60 + (m)

static void test_phases_follow_real_sunrise_and_sunset(void) {
  const SunTimes sun = prv_dec4();
  CHECK_EQ(sky_state(AT(4, 6, 14), &sun).phase, SKY_NIGHT);
  CHECK_EQ(sky_state(AT(4, 6, 16), &sun).phase, SKY_DAWN);
  CHECK_EQ(sky_state(AT(4, 7, 44), &sun).phase, SKY_DAWN);
  CHECK_EQ(sky_state(AT(4, 7, 46), &sun).phase, SKY_DAY);
  CHECK_EQ(sky_state(AT(4, 15, 44), &sun).phase, SKY_DAY);
  CHECK_EQ(sky_state(AT(4, 15, 46), &sun).phase, SKY_DUSK);
  CHECK_EQ(sky_state(AT(4, 17, 14), &sun).phase, SKY_DUSK);
  CHECK_EQ(sky_state(AT(4, 17, 16), &sun).phase, SKY_NIGHT);
}

static void test_sun_and_moon_cross_between_real_times(void) {
  const SunTimes sun = prv_dec4();
  SkyState s = sky_state(AT(4, 11, 45), &sun);
  CHECK(s.sun_up);
  CHECK_EQ(s.arc_permille, 500);
  s = sky_state(AT(4, 16, 30), &sun);
  CHECK(!s.sun_up);
  CHECK_EQ(s.arc_permille, 0);
  // The night runs 16:30 to 07:00; midnight is 7.5 of its 14.5 hours in.
  s = sky_state(AT(5, 0, 0), &sun);
  CHECK(!s.sun_up);
  CHECK_EQ(s.arc_permille, 517);
}

// Before today's sunrise the night began at yesterday's sunset: today's minus a day.
static void test_early_morning_moon_uses_the_previous_sunset(void) {
  const SunTimes sun = prv_dec4();
  const SkyState s = sky_state(AT(4, 3, 0), &sun);
  CHECK(!s.sun_up);
  CHECK_EQ(s.arc_permille, 724);
}

static void test_old_sun_times_shift_by_whole_days(void) {
  const SunTimes sun = prv_dec4();
  const SkyState s = sky_state(AT(7, 11, 45), &sun);
  CHECK(s.sun_up);
  CHECK_EQ(s.arc_permille, 500);
  CHECK_EQ(sky_state(AT(7, 17, 16), &sun).phase, SKY_NIGHT);
}

static void test_sun_times_older_than_two_weeks_use_the_fixed_sky(void) {
  const SunTimes sun = prv_dec4();
  CHECK(sky_sun_times_usable(&sun, prv_at(17, 18, 0)));
  CHECK(!sky_sun_times_usable(&sun, prv_at(20, 18, 0)));
  // The fixed schedule at 18:00: dusk, with the sun up until 20:00.
  const SkyState s = sky_state(AT(20, 18, 0), &sun);
  CHECK_EQ(s.phase, SKY_DUSK);
  CHECK(s.sun_up);
  CHECK_EQ(s.arc_permille, 857);
}

static void test_missing_or_odd_sun_times_use_the_fixed_sky(void) {
  const time_t day = shim_day(2026, 12, 4);
  const SunTimes none = { 0, 0 };
  const SunTimes backwards = { day + 16 * SECONDS_PER_HOUR, day + 7 * SECONDS_PER_HOUR };
  const SunTimes too_short = { day + 12 * SECONDS_PER_HOUR, day + 12 * SECONDS_PER_HOUR + 30 * SECONDS_PER_MINUTE };
  const SunTimes too_long = { day, day + 23 * SECONDS_PER_HOUR + 30 * SECONDS_PER_MINUTE };
  const time_t at = prv_at(4, 18, 0);
  CHECK(!sky_sun_times_usable(&none, at));
  CHECK(!sky_sun_times_usable(&backwards, at));
  CHECK(!sky_sun_times_usable(&too_short, at));
  CHECK(!sky_sun_times_usable(&too_long, at));
  CHECK_EQ(sky_state(AT(4, 18, 0), NULL).phase, SKY_DUSK);
  CHECK_EQ(sky_state(AT(4, 18, 0), &too_short).phase, SKY_DUSK);
}

static const GRect CLOCK_BOX = { { 17, 14 }, { 110, 38 } };

static void test_label_sits_beside_the_sun(void) {
  const GRect r = sky_label_rect(GRect(40, 58, 14, 14), GSize(22, 14), CLOCK_BOX, GRectZero, 78);
  CHECK_EQ(r.origin.x, 56);
  CHECK_EQ(r.origin.y, 58);
  CHECK_EQ(r.size.w, 22);
}

static void test_label_flips_left_at_the_screen_edge(void) {
  CHECK_EQ(sky_label_rect(GRect(124, 60, 14, 14), GSize(22, 14), CLOCK_BOX, GRectZero, 78).origin.x,
           100);
}

static void test_wide_label_flips_to_fit(void) {
  CHECK_EQ(sky_label_rect(GRect(100, 60, 14, 14), GSize(34, 14), CLOCK_BOX, GRectZero, 78).origin.x,
           64);
}

static void test_label_stays_above_the_cats(void) {
  CHECK_EQ(sky_label_rect(GRect(20, 96, 14, 14), GSize(22, 14), CLOCK_BOX, GRectZero, 78).origin.y,
           64);
}

static void test_label_under_the_clock_moves_below_it(void) {
  CHECK_EQ(sky_label_rect(GRect(40, 44, 14, 14), GSize(22, 14), CLOCK_BOX, GRectZero, 78).origin.y,
           52);
}

// In the Quick View layout the clock sits low in the scene and nothing fits.
static void test_label_with_no_room_is_dropped(void) {
  const GRect low_clock = GRect(17, 45, 110, 44);
  CHECK_EQ(sky_label_rect(GRect(40, 58, 14, 14), GSize(22, 14), low_clock, GRectZero, 78).size.w, 0);
}

// A dead cat's ghost floats just under the clock: the label takes the sun's
// other side to keep off it, and hides when neither side is clear.
static void test_label_keeps_off_the_ghost(void) {
  const GRect ghost = GRect(52, 50, 40, 32);
  const GRect beside_left = sky_label_rect(GRect(30, 58, 14, 14), GSize(22, 14), CLOCK_BOX, ghost, 78);
  CHECK_EQ(beside_left.origin.x, 6);
  CHECK_EQ(beside_left.origin.y, 58);
  CHECK_EQ(sky_label_rect(GRect(65, 58, 14, 14), GSize(22, 14), CLOCK_BOX, ghost, 78).size.w, 0);
  // Moved below the clock, it still keeps off the ghost.
  const GRect below = sky_label_rect(GRect(40, 44, 14, 14), GSize(22, 14), CLOCK_BOX, ghost, 78);
  CHECK_EQ(below.origin.x, 16);
  CHECK_EQ(below.origin.y, 52);
}

static void test_bubble_sits_above_the_speaker(void) {
  const GRect r = sky_bubble_rect(GRect(40, 80, 48, 40), GSize(40, 18), 52, GRectZero);
  CHECK_EQ(r.origin.x, 44);
  CHECK_EQ(r.origin.y, 60);
}

// No room above under the clock: beside the speaker, to the left at the edge.
static void test_bubble_goes_beside_under_the_clock(void) {
  const GRect right = sky_bubble_rect(GRect(40, 60, 48, 40), GSize(40, 18), 52, GRectZero);
  CHECK_EQ(right.origin.x, 90);
  CHECK_EQ(right.origin.y, 60);
  const GRect left = sky_bubble_rect(GRect(90, 60, 48, 40), GSize(40, 18), 52, GRectZero);
  CHECK_EQ(left.origin.x, 48);
  CHECK_EQ(left.origin.y, 60);
}

// Above an umbrella the bubble would land on the temperature: it goes beside.
static void test_bubble_keeps_off_the_temperature(void) {
  const GRect label = GRect(40, 58, 22, 14);
  const GRect r = sky_bubble_rect(GRect(40, 80, 48, 40), GSize(40, 18), 52, label);
  CHECK_EQ(r.origin.x, 90);
  CHECK_EQ(r.origin.y, 80);
}

static const TestCase TESTS[] = {
  TEST_CASE(test_phases_follow_real_sunrise_and_sunset),
  TEST_CASE(test_sun_and_moon_cross_between_real_times),
  TEST_CASE(test_early_morning_moon_uses_the_previous_sunset),
  TEST_CASE(test_old_sun_times_shift_by_whole_days),
  TEST_CASE(test_sun_times_older_than_two_weeks_use_the_fixed_sky),
  TEST_CASE(test_missing_or_odd_sun_times_use_the_fixed_sky),
  TEST_CASE(test_label_sits_beside_the_sun),
  TEST_CASE(test_label_flips_left_at_the_screen_edge),
  TEST_CASE(test_wide_label_flips_to_fit),
  TEST_CASE(test_label_stays_above_the_cats),
  TEST_CASE(test_label_under_the_clock_moves_below_it),
  TEST_CASE(test_label_with_no_room_is_dropped),
  TEST_CASE(test_label_keeps_off_the_ghost),
  TEST_CASE(test_bubble_sits_above_the_speaker),
  TEST_CASE(test_bubble_goes_beside_under_the_clock),
  TEST_CASE(test_bubble_keeps_off_the_temperature),
};

int main(void) {
  return run_tests(TESTS, (int)(sizeof(TESTS) / sizeof(TESTS[0]))) ? 1 : 0;
}
