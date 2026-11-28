#include "settings.h"

#define PERSIST_KEY_SETTINGS 60
#define SETTINGS_DEFAULTS SETTINGS_FLAG_WRAP_AROUND

static int32_t s_flags = -1;

static int32_t flags(void) {
  if (s_flags < 0) {
    s_flags = persist_exists(PERSIST_KEY_SETTINGS)
                  ? persist_read_int(PERSIST_KEY_SETTINGS)
                  : SETTINGS_DEFAULTS;
  }
  return s_flags;
}

bool settings_quick_launch_voice(void) {
  return (flags() & SETTINGS_FLAG_QUICK_LAUNCH_VOICE) != 0;
}

bool settings_wrap_around(void) {
  return (flags() & SETTINGS_FLAG_WRAP_AROUND) != 0;
}

bool settings_larger_font(void) {
  return (flags() & SETTINGS_FLAG_LARGER_FONT) != 0;
}

bool settings_apply(int32_t new_flags) {
  new_flags &= SETTINGS_FLAG_QUICK_LAUNCH_VOICE | SETTINGS_FLAG_WRAP_AROUND |
               SETTINGS_FLAG_LARGER_FONT;
  if (new_flags == flags()) return false;
  s_flags = new_flags;
  persist_write_int(PERSIST_KEY_SETTINGS, new_flags);
  return true;
}
