#pragma once

#include <pebble.h>

// Reads an integer from a received message, whether it came as a string (Clay
// sends selects and text inputs that way) or as a signed or unsigned integer.
// False when `key` isn't in the message or holds something else.
bool message_int(DictionaryIterator *iter, uint32_t key, int32_t *out);
