#include "shared/settings.h"

Settings settings_default(void) {
  return (Settings){.volumes = {
                        [VOLUME_MASTER] = 8,
                        [VOLUME_EFFECTS] = 10,
                        [VOLUME_MUSIC] = 8,
                        [VOLUME_INTERFACE] = 8,
                    }};
}

bool settings_equal(Settings const *a, Settings const *b) {
  bool equal = a->full_screen == b->full_screen && a->language == b->language;
  for (int volume = 0; volume < VOLUME_COUNT; volume++) {
    equal = equal && a->volumes[volume] == b->volumes[volume];
  }
  for (int action = 0; action < ACTION_COUNT; action++) {
    equal = equal && a->keys[action] == b->keys[action];
    equal = equal && a->buttons[action] == b->buttons[action];
  }
  return equal;
}
