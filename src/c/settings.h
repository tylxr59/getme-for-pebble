#pragma once
#include <pebble.h>

// Watch-side copies of the phone settings, saved so they apply before the
// phone connects (for example, right after a Quick Launch). The phone sends
// them as a bitfield in KEY_WATCH_SETTINGS.
#define SETTINGS_FLAG_QUICK_LAUNCH_VOICE (1 << 0)
#define SETTINGS_FLAG_WRAP_AROUND        (1 << 1)
#define SETTINGS_FLAG_LARGER_FONT        (1 << 2)

bool settings_quick_launch_voice(void);
bool settings_wrap_around(void);
bool settings_larger_font(void);

// Saves a bitfield from the phone. Returns true if anything changed.
bool settings_apply(int32_t flags);
