#!/bin/sh
# Builds and runs the host-side tests.
set -e
cd "$(dirname "$0")/.."
mkdir -p build/tests
CC_FLAGS="-std=gnu99 -Wall -Wextra -Wno-unused-parameter -Itests/shim -Isrc/c"
cc $CC_FLAGS tests/test_game.c tests/shim/pebble_shim.c src/c/game.c src/c/message.c \
  -o build/tests/test_game
cc $CC_FLAGS tests/test_sky.c tests/shim/pebble_shim.c src/c/sky.c \
  -o build/tests/test_sky
cc $CC_FLAGS tests/test_weather.c tests/shim/pebble_shim.c src/c/weather.c src/c/sky.c \
  src/c/message.c -o build/tests/test_weather

status=0
./build/tests/test_game || status=1
./build/tests/test_sky || status=1
./build/tests/test_weather || status=1
if command -v node >/dev/null 2>&1; then
  node tests/test_weather.js || status=1
  node tests/test_index.js || status=1
else
  echo "skipped tests/test_weather.js and tests/test_index.js: node isn't installed"
fi
if python3 -I -c "import PIL" >/dev/null 2>&1; then
  python3 -I tests/test_sprite_anchors.py || status=1
else
  echo "skipped tests/test_sprite_anchors.py: Pillow isn't installed"
fi
exit $status
