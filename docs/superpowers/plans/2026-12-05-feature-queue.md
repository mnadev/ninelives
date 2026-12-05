# Feature Queue Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add a streak counter, breaks, overnight news, a battery saver, heart rate and Pebble Round 2 support to NineLives.

**Architecture:** Game rules (streak, breaks, news, saver state, heart rate) live in `game.c` and are host-tested through the shim; drawing changes go in `hud.c`/`main.c` and are checked by emulator screenshots; gabbro is a `layout.h` block plus `~gabbro` sprite copies.

**Tech Stack:** Pebble SDK 4.44 (C99), Clay settings page (ES5), Python sprite generator, host tests with the fake SDK in `tests/shim`.

**Spec:** `docs/superpowers/specs/2026-12-05-feature-queue-design.md`

## Global Constraints

- Every platform builds without warnings (the RWX linker note is pre-existing); `./tests/run.sh` stays green.
- No extra animation time; no animation while asleep, on low battery, with Playtime off, or while the battery saver is on.
- Nothing new covers the clock digits, the temperature or a cat; date-row items that don't fit are left out.
- New `messageKeys` go after `TempUnit`: `Paused` 10013, `BatterySaver` 10014, `HeartRate` 10015.
- New persist keys: STREAK 26, PAUSED 27, PAUSE_FROM 28, PAUSE_THROUGH 29, NEWS 30, NEWS_VALUE 31, NEWS_DAY 32, BATTERY_SAVER 33, HEART_RATE 34, and the two breaks before the last in PAUSE_FROM_2/PAUSE_THROUGH_2 35-36, PAUSE_FROM_3/PAUSE_THROUGH_3 37-38.
- Copy, verbatim: "ON A BREAK", "resting", "bye!" (the ghost), "a cat left" ("N cats left" for more), "I'm back!", "new cat!", "N days!" (milestones 7, 30, 100, 365; after a tap, any streak ≥ 2).
- Battery counts as low for the saver at ≤ 20% while not charging; saver weather: refresh 2 h, retry 30 min. Heart rate is fresh for 15 minutes.
- Each feature is committed and pushed (`git push origin main`) when its task is done.

## Review Focus

- A break switched on and off across midnight while the face isn't running: days between `PAUSE_FROM` and `PAUSE_THROUGH` are skipped by the catch-up (test in Task 2).
- New year: day keys jump from yday 364 to 0 with year*400; breaks and the long-gap streak reset must compare keys, never subtract them (test in Task 2 crosses Dec 31).
- Settings messages that only carry weather keys mustn't reset a break's bookkeeping (test in Task 2: a WeatherOn-only message leaves `PAUSE_FROM`).
- Old storage from before these features (no keys 26-34) reads as: streak 0, no break, no news, saver "when low", heart rate shown (test in Task 1/2/4 init paths).
- Heart rate on a watch without the sensor: never shown, never errors (test in Task 5).

---

### Task 1: Streak counter

**Files:** Modify `src/c/game.h`, `src/c/game.c`, `src/c/hud.c`, `src/c/hud.h`, `src/c/main.c`, `src/c/demo.c`; test `tests/test_game.c`.

**Interfaces:**
- Produces: `PERSIST_KEY_STREAK 26`; `GameState.streak` (int: run through yesterday, plus today once met); `hud_draw_status(ctx, now, battery, connected, palette, streak, bpm)` — `bpm` is 0 until Task 5.

- [x] Write failing tests in `tests/test_game.c`: `test_hit_days_build_a_streak` (two hit days → streak 2 at the next morning, 3 once today's goal is met), `test_missed_day_ends_the_streak`, `test_empty_day_ends_the_streak` (a finished 0-step day), `test_long_absence_ends_the_streak` (face off 10 days).
- [x] Run `./tests/run.sh` — those four fail (no `streak` field / wrong values).
- [x] Implement in `game.c`: judged hit day → +1, judged miss or unknown day → 0, gap past `MAX_CATCHUP_DAYS` → 0; `streak` in `game_update`; write the key only when it changes.
- [x] Run tests — green.
- [x] Draw it: a flame `PixelArt` and the number in the date row from 2 up (fit-or-skip, right of the date, left of the icons); bubble phase 2 says `"%d days!"` when today's goal is met and the streak ≥ 2. Demo scene with a 12-day streak.
- [x] Builds clean; screenshots on basalt, chalk, emery, diorite: flame shows on rect screens, is left out where it doesn't fit.
- [x] Commit "Count the days in a row the goal was reached." and push.

### Task 2: Taking a break, and empty days that cost nothing

**Files:** Modify `src/c/game.h`, `src/c/game.c`, `src/c/hud.c`, `src/c/main.c`, `src/c/demo.c`, `src/pkjs/config.js`, `package.json` (messageKeys); test `tests/test_game.c`.

**Interfaces:**
- Consumes: Task 1's streak.
- Produces: `GameSettings.paused` (bool); `GameState.on_break` (bool); `PERSIST_KEY_PAUSED 27`, `PERSIST_KEY_PAUSE_FROM 28`, `PERSIST_KEY_PAUSE_THROUGH 29`; message key `Paused`.

- [x] Failing tests: `test_break_keeps_the_cats`, `test_break_switched_off_this_morning_covers_yesterday` (and today counts again), `test_break_switched_on_tonight_covers_today`, `test_break_freezes_the_streak`, `test_long_break_keeps_the_streak`, `test_break_across_new_year` (on Dec 30, off Jan 2: Dec 30-Jan 1 skipped, Jan 2 judged), `test_other_messages_leave_a_break_alone` (weather, and a re-save with the break still on), `test_break_days_leave_the_smart_goal_alone`, `test_empty_day_costs_no_cat` (complete 0-step day: cat count and smart level unchanged), `test_cats_rest_on_a_break` (pace never distressed, `on_break` true, no live reward at the goal).
- [x] Run — fail.
- [x] Implement: `prv_on_break(int day)` from the setting and the two keys; `prv_judge_day` returns early on a break day and on a complete 0-step day (streak → 0 for the latter); the catch-up's unknown days don't reset the streak on break days; switching on sets FROM = today and clears THROUGH, switching off sets THROUGH = today; live reward/revive skipped on a break; pace LAZY on a break.
- [x] Run — green.
- [x] Settings page: "Take a break" select (Off/On) in the Goal section with the description from the spec; `Paused` in messageKeys. Panel row 2 "ON A BREAK"; bubble "resting". Demo scene on a break.
- [x] Builds clean; screenshots on four platforms; send `Paused=1` on basalt (`pebble send-app-message --int 10013=1`) and check the panel.
- [x] Commit "Let a break pause the game, and spare days the watch counted nothing." and push.

### Task 3: Overnight news

**Files:** Modify `src/c/game.h`, `src/c/game.c`, `src/c/main.c`, `src/c/demo.c`; test `tests/test_game.c`.

**Interfaces:**
- Produces: `typedef enum { GAME_NEWS_NONE, GAME_NEWS_STREAK, GAME_NEWS_JOINED, GAME_NEWS_BACK, GAME_NEWS_LOST, GAME_NEWS_GONE } GameNews;`, `GameState.news`, `GameState.news_value`, `void game_read_news(void);`, keys 30-32.

- [x] Failing tests: `test_losing_a_cat_overnight_is_news`, `test_losing_two_cats_while_away_says_how_many`, `test_losing_the_last_cat_is_news`, `test_cat_joining_overnight_is_news`, `test_cat_coming_back_overnight_is_news`, `test_reading_the_news_clears_it`, `test_quiet_night_clears_old_news`, `test_seven_day_streak_is_news`, `test_news_survives_a_restart`, `test_no_news_on_the_first_run`.
- [x] Run — fail.
- [x] Implement: compare cats and streak before/after the catch-up loop in `prv_on_day_change`; most important change wins; persist with today's day key; load only when the stored day is today.
- [x] Run — green.
- [x] `main.c`: with news unread and no tap bubble, draw a still bubble with the news text; a tap calls `game_read_news()` before the usual bubble. Demo scenes: a cat left; bye (ghost); a 30-day run; a new cat over sleeping cats.
- [x] Builds clean; screenshots; check a tap clears it in the real build (send weather-free messages, use `pebble emu-tap`).
- [x] Commit "Tell the morning what happened overnight." and push.

### Task 4: Battery saver

**Files:** Modify `src/c/game.h`, `src/c/game.c`, `src/c/weather.c`, `src/c/weather.h`, `src/c/main.c`, `src/pkjs/config.js`, `package.json`; tests `tests/test_game.c`, `tests/test_weather.c`.

**Interfaces:**
- Produces: `typedef enum { BATTERY_SAVER_OFF, BATTERY_SAVER_WHEN_LOW, BATTERY_SAVER_ALWAYS } BatterySaver;`, `GameSettings.battery_saver`, `GameState.saving_battery`, `bool weather_should_request(time_t now, bool saving)` (the saver's state passed on each ask), key 33, message key `BatterySaver`.

- [x] Failing tests: `test_saver_follows_the_setting_and_battery` (off → never; when low → at 20% unplugged only; always → always), `test_saver_defaults_to_when_low`, `test_saving_asks_every_two_hours_retrying_every_thirty` (refresh at 2 h, retry at 30 min).
- [x] Run — fail. Implement. Run — green.
- [x] `main.c`: minute animation also needs `!saving_battery`; pass it to `weather_should_request()`. Settings page select in the Cats section after Playtime.
- [x] Builds clean; on basalt `pebble emu-battery --percent 20` and check the minute animation stops.
- [x] Commit "Save battery when it runs low: no minute play, weather every two hours." and push.

### Task 5: Heart rate

**Files:** Modify `tests/shim/pebble.h`, `tests/shim/pebble_shim.c`, `tests/shim/shim.h`, `src/c/game.h`, `src/c/game.c`, `src/c/main.c`, `src/c/demo.c`, `src/pkjs/config.js`, `package.json`; test `tests/test_game.c`.

**Interfaces:**
- Produces: `GameState.heart_rate` (0 = leave out), `GameSettings.show_heart_rate`; key 34; message key `HeartRate`; shim `shim_set_heart_rate(int32_t bpm, bool sensor)` and `health_service_peek_current_value()`. Health's `HealthMetricHeartRateBPM` is a filtered value at most 15 minutes old, so no `heart.c` keeps time.

- [x] Failing tests in `tests/test_game.c`: `test_heart_rate_shows_a_recent_reading`, `test_heart_rate_hides_without_a_recent_reading`, `test_heart_rate_hides_without_a_sensor`, `test_heart_rate_hides_without_permission`, `test_heart_rate_hides_when_turned_off`.
- [x] Run — fail. Implement `prv_heart_rate()` in `game.c` (accessible now, then `health_service_peek_current_value`). Run — green.
- [x] `main.c`: pass it to the date row, where the heart wins over the streak when only one fits; the minute tick refreshes it (no redraw per reading). Settings page section. Demo scenes 40-41.
- [x] Builds clean; emery real build with `pebble emu-heart-rate --emulator emery 72` shows it from the next minute.
- [x] Commit "Show the heart rate on watches that measure it." and push.

### Task 6: Pebble Round 2 (gabbro)

**Files:** Modify `package.json` (targetPlatforms, far targetPlatforms), `tools/generate_sprites.py`, `src/c/layout.h`, `src/c/sprites.c`, `src/c/demo.c` if needed, `CLAUDE.md`; generated `resources/images/*~gabbro.png`.

- [x] Generator writes `~gabbro` copies of every 3x image and targets `_far` copies at emery and gabbro; regenerate; existing images unchanged.
- [x] `layout.h` gabbro block (round, PX 3, LECO 42 clock, Gothic 18/24 text) ahead of emery's, whose height test would catch gabbro; `FAR_CATS` in both 3x blocks, which `sprites.c` uses instead of `PBL_PLATFORM_EMERY`.
- [x] Builds clean for all six platforms; every demo scene and Quick View on the gabbro emulator: nothing clipped by the circle, nothing over the clock (under gabbro's tall Quick View the cats step out; on every watch a ghost pushed behind the digits stays out of sight).
- [x] CLAUDE.md lists gabbro. Commit "Run on Pebble Round 2." and push.

### Review follow-ups

The final review (5fe609e..151ca99) found one Important issue and four Minor ones.

- [x] Important: only the latest break was remembered, so starting a second break let the first one's days back into the smart goal's history. The last three breaks are kept now (keys 35-38); `test_earlier_breaks_stay_out_of_the_smart_goal` failed first (goal 2700, expected 7200).
- [x] Minor: clearing the news left `NEWS_VALUE` and `NEWS_DAY` behind; all three go together now, and only when there's news stored. `test_reading_the_news_clears_it` checks the keys.
- [x] Minor: milestone news keeps the overnight number even after today's goal adds one to the flame; kept as is and written into the spec.
- [x] Minor: news tests for the 30-day milestone, a quiet night between milestones, and a new cat outranking a milestone.
- [x] Declined: a host test for the date row's fit-or-skip. `hud.c` is drawing code outside the host tests; the cases were checked in screenshots on every platform (demo scenes 33, 34, 40, 41).
- [x] From the review's notes: under Pebble Round 2's Quick View the news is hidden, and a flick there used to read it unseen; a flick now only reads news that was on screen (checked on the gabbro emulator).
