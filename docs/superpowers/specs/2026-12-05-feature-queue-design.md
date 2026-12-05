# The feature queue: streaks, breaks, overnight news, battery saver, heart rate and Pebble Round 2

The owner picked these six features from the batch-1 list and, asked how they
pictured two of them, chose to hand every decision to the builder ("this
too"). Every behaviour below is therefore the builder's call, written down so
it can be checked. The features are independent; they're built in this order,
each tested, committed and pushed on its own: streak counter, breaks, overnight
news, battery saver, heart rate, Pebble Round 2.

Shared rules for all six:

- Every platform builds without warnings (the toolchain's RWX linker note is
  pre-existing). `./tests/run.sh` stays green.
- No extra animation time, and no animation while the existing rules stop it
  (asleep, low battery, Playtime off).
- Nothing new covers the clock digits, the temperature or a cat.
- New settings go in `messageKeys` after `TempUnit`, so they number from 10013.
  New persist keys continue from 26.

## 1. Streak counter

*Why:* a run of good days is the reward the game doesn't show today; seeing
"5" in a row makes the sixth day matter.

- The streak is how many days in a row you reached your goal. Today joins it
  the moment you reach today's goal; until then it shows the run through
  yesterday, which isn't lost until today ends without the goal.
- A missed day, or a finished day with no step count at all, ends it. Days on a
  break (feature 2) neither add to it nor end it. If the face wasn't running
  for longer than the 7-day catch-up window, the unseen days end it too, unless
  a break was on.
- Shown in the date row as a small flame and the number, right of the date and
  left of the phone and battery icons, from 2 days up. Where the row is too
  narrow for it (round screens, long dates), it's left out rather than squeezed.
- After a tap, once today's goal is met, the speech bubble's second phase says
  "5 days!" instead of nothing.
- Data: `PERSIST_KEY_STREAK 26`, the run through the last judged day.
- Tests (`tests/test_game.c`): a hit day extends it, today counts once met, a
  miss and an empty day reset it, a break freezes it, a long gap resets it.

## 2. Taking a break (vacation and sick days)

*Why:* a game that punishes a week of flu or a holiday without the watch gets
uninstalled. Separately, a user with Health tracking off loses a cat every
night today, because Health reports such days as 0 steps.

- A "Take a break" setting (On/Off, default Off) in the Goal section. While a
  break is on, finished days aren't judged: no cat leaves or joins, the streak
  and the smart goal stay as they are.
- A break covers whole days: from the day it's switched on through the day
  before it's switched off. Switching it on in the evening spares today;
  switching it off in the morning still covers yesterday, and today counts
  again, so what the face shows all day matches what midnight decides.
- Days on a break are left out of the smart goal's history, so a sick week
  doesn't lower the goal afterwards. The last three breaks are remembered for
  this, which covers the goal's four weeks of history in practice.
- During a break the cats sit contentedly (never distressed) and the panel's
  second row reads "ON A BREAK" instead of the bar; the tap bubble says
  "resting".
- Without a break: a finished day Health counted no steps at all costs no cat
  and doesn't move the smart goal (the watch was off the wrist or Health was
  off). It still ends a streak.
- Data: message key `Paused` (10013); `PERSIST_KEY_PAUSED 27`,
  `PERSIST_KEY_PAUSE_FROM 28`, `PERSIST_KEY_PAUSE_THROUGH 29` (day keys; day keys
  are ordered, so "from ≤ day ≤ through" works across a new year), and the two
  breaks before it in 35-38.
- Tests: a day on a break keeps the cats, a break switched off this morning
  still covers yesterday and lets today count, a break switched on tonight
  covers today, a break freezes the streak (also across a long absence and the
  new year), saving settings again doesn't restart a break, break days don't
  move the smart goal, a zero-step day keeps the cats and the smart level.

## 3. Overnight news

*Why:* the cats change at midnight while you sleep, and in the morning a cat
is simply gone with no explanation.

- When the midnight settlement changes something, the face keeps one piece of
  news until you flick your wrist: the main cat (or the ghost) holds a still
  speech bubble saying it. No animation; it's drawn with the minute redraws.
- The news compares the cats before and after the night's judging. In order
  of importance it is: "bye!" from the ghost (the last cat left; the ghost
  floats just under the clock, so its bubble sits beside it and must be
  short), "a cat left" (or "2 cats left" after days away), "I'm back!"
  (revived while you weren't looking), "new cat!" (joined while you weren't
  looking), and a streak milestone ("7 days!", "30 days!", "100 days!",
  "365 days!") when nothing else changed.
- A flick clears it and shows the usual bubble, but only if the news was on
  screen: under Pebble Round 2's Quick View it's hidden, and a flick there
  leaves it for later. The next midnight replaces it, or clears it if nothing
  happened.
- Milestone news keeps the number the run reached overnight, even after
  today's goal adds one to the flame beside the date.
- Data: `PERSIST_KEY_NEWS 30` (kind), `PERSIST_KEY_NEWS_VALUE 31` (the streak),
  `PERSIST_KEY_NEWS_DAY 32`.
- Tests: losing a cat overnight makes "a cat left" news (with the count after
  days away), losing the last makes "bye!" news, a cat joining or coming back
  unseen is news, reading it clears it, it survives a restart, a quiet night
  clears old news, a 7-day streak makes milestone news, the first run has
  none.

## 4. Battery saver

*Why:* Playtime already lets you stop the minute animation by hand; the saver
does more, automatically, when it matters.

- "Battery saver": Off / When the battery is low (default) / Always. The
  battery counts as low at 20% or below while not charging.
- While saving: the cats don't play every minute (a flick still wakes them),
  and the watch asks the phone for weather every 2 hours instead of every 30
  minutes, retrying after 30 minutes instead of 10.
- Data: message key `BatterySaver` (10014); `PERSIST_KEY_BATTERY_SAVER 33`.
- Tests: the saver's state follows the setting and the battery; weather asks
  every 2 hours while saving.

## 5. Heart rate

*Why:* on watches that measure it, your heart rate is the other number you
glance at while walking.

- On watches whose Health can read heart rate, the date row shows a small heart
  and the latest beats per minute, e.g. "♥72", while a reading arrived in the
  last 15 minutes; otherwise (no sensor, off the wrist, permission refused) it's
  left out. Same fit-or-skip rule as the streak; the heart wins over the streak
  when only one fits.
- A "Heart rate" setting: Show (default) / Hide.
- The face never asks for more frequent readings (that costs battery), and
  doesn't redraw for every reading either: the minute tick picks up the latest.
- Data: message key `HeartRate` (10015); `PERSIST_KEY_HEART_RATE 34`.
  `game.c` reads Health's `HealthMetricHeartRateBPM`, which the SDK documents
  as a filtered value at most 15 minutes old, so the face keeps no timing of
  its own.
- Tests (`tests/test_game.c`): shows a recent reading, hides when Health has
  none, hides without the sensor, without permission or with the setting off.

## 6. Pebble Round 2 (gabbro)

*Why:* the new round watch (260x260, colour) can't install the face today.

- `gabbro` joins `targetPlatforms`. It gets its own `layout.h` block: round like
  chalk, art pixels of 3 like emery, fonts and spacing scaled up.
- Sprites: the generator writes `~gabbro` copies of the 3x art, and the smaller
  back-row cats emery uses go to gabbro too.
- Non-goal: touch. A flick already wakes the cats on every watch, and keeping
  the touch sensor on for a watchface costs battery.
- A Timeline Quick View covers about 109 of gabbro's 260 rows (chalk never
  shows one), which leaves no room for both the cats and the panel under the
  clock: the cats, or the grave, step out until it closes, and the clock and
  panel stay. On every watch, a ghost pushed behind the clock's digits by a
  Quick View stays out of sight, and the tombstone speaks instead.
- Done when every demo scene, Quick View and the real weather look right on the
  gabbro emulator, with nothing clipped by the circle.

## Anti-goals (for all six)

- A busier face: the date row never gets crowded; things that don't fit are
  left out.
- Nagging: a break means the cats stop asking for walks.
- Battery: no new animation, no new sensors switched on.
