#include "view/menu.h"

#include "base/types.h"
#include "view/atlas.h"
#include "view/font.h"
#include "view/sounds.h"
#include "view/text.h"

enum {
  ROW_HEIGHT = 15,
  MENU_WIDTH = 210
};

typedef enum Item {
  ITEM_CONTINUE,
  ITEM_SETTINGS,
  ITEM_CONTROLS,
  ITEM_QUIT,
  ITEM_MASTER,
  ITEM_EFFECTS,
  ITEM_MUSIC,
  ITEM_INTERFACE,
  ITEM_FULL_SCREEN,
  ITEM_LANGUAGE,
  ITEM_UP,
  ITEM_DOWN,
  ITEM_LEFT,
  ITEM_RIGHT,
  ITEM_PRIMARY,
  ITEM_MENU,
  ITEM_RESET_CONTROLS,
  ITEM_BACK,
} Item;

typedef struct {
  Item first;
  Item last;
} Item_Range;

static_assert(ITEM_FULL_SCREEN - ITEM_MASTER == VOLUME_COUNT);
static_assert(ITEM_RESET_CONTROLS - ITEM_UP == ACTION_COUNT);

static Text page_title(Page page) {
  switch (page) {
  case PAGE_CLOSED:
  case PAGE_MAIN:
  case PAGE_COUNT:
    return TEXT_PAUSED;
  case PAGE_SETTINGS:
    return TEXT_SETTINGS;
  case PAGE_CONTROLS:
    return TEXT_CONTROLS;
  }
  unreachable();
}

static Text item_text(Item item) {
  switch (item) {
  case ITEM_CONTINUE:
    return TEXT_CONTINUE;
  case ITEM_SETTINGS:
    return TEXT_SETTINGS;
  case ITEM_CONTROLS:
    return TEXT_CONTROLS;
  case ITEM_QUIT:
    return TEXT_QUIT;
  case ITEM_MASTER:
    return TEXT_VOLUME_MASTER;
  case ITEM_EFFECTS:
    return TEXT_VOLUME_EFFECTS;
  case ITEM_MUSIC:
    return TEXT_VOLUME_MUSIC;
  case ITEM_INTERFACE:
    return TEXT_VOLUME_INTERFACE;
  case ITEM_FULL_SCREEN:
    return TEXT_FULL_SCREEN;
  case ITEM_LANGUAGE:
    return TEXT_LANGUAGE;
  case ITEM_UP:
    return TEXT_ACTION_UP;
  case ITEM_DOWN:
    return TEXT_ACTION_DOWN;
  case ITEM_LEFT:
    return TEXT_ACTION_LEFT;
  case ITEM_RIGHT:
    return TEXT_ACTION_RIGHT;
  case ITEM_PRIMARY:
    return TEXT_ACTION_PRIMARY;
  case ITEM_MENU:
    return TEXT_ACTION_MENU;
  case ITEM_RESET_CONTROLS:
    return TEXT_RESET_CONTROLS;
  case ITEM_BACK:
    return TEXT_BACK;
  }
  unreachable();
}

static Item_Range page_items(Page page) {
  switch (page) {
  case PAGE_CLOSED:
  case PAGE_MAIN:
  case PAGE_COUNT:
    return (Item_Range){ITEM_CONTINUE, ITEM_QUIT};
  case PAGE_SETTINGS:
    return (Item_Range){ITEM_MASTER, ITEM_LANGUAGE};
  case PAGE_CONTROLS:
    return (Item_Range){ITEM_UP, ITEM_RESET_CONTROLS};
  }
  unreachable();
}

static int item_count(Page page) {
  Item_Range const range = page_items(page);
  int const count = (int)range.last - (int)range.first + 1;
  return page == PAGE_MAIN ? count : count + 1;
}

static Item item_at(Page page, int index) {
  Item_Range const range = page_items(page);
  int const item = (int)range.first + index;
  return item <= (int)range.last ? (Item)item : ITEM_BACK;
}

static int volume_index(Item item) {
  return (int)item - ITEM_MASTER;
}

static Action item_action(Item item) {
  GUARD(item >= ITEM_UP && (int)item < (int)ITEM_UP + (int)ACTION_COUNT);
  return (Action)((int)item - ITEM_UP);
}

[[nodiscard]] static bool menu_equal(Menu a, Menu b) {
  return a.page == b.page && a.item == b.item && a.waiting == b.waiting;
}

static void go_back(Menu *menu) {
  switch (menu->page) {
  case PAGE_CLOSED:
  case PAGE_MAIN:
  case PAGE_COUNT:
    *menu = (Menu){};
    break;
  case PAGE_SETTINGS:
    *menu = (Menu){.page = PAGE_MAIN, .item = ITEM_SETTINGS};
    break;
  case PAGE_CONTROLS:
    *menu = (Menu){.page = PAGE_MAIN, .item = ITEM_CONTROLS};
    break;
  }
}

static Language next_language(Language language, int step) {
  int const next = (int)language + (step != 0 ? step : 1) + LANGUAGE_COUNT;
  return (Language)(next % LANGUAGE_COUNT);
}

static void reset_controls(Settings *settings) {
  for (int action = 0; action < ACTION_COUNT; action++) {
    settings->keys[action] = 0;
    settings->buttons[action] = 0;
  }
}

static void use_item(Menu *menu, int step, bool confirmed, Settings *settings, Frame *frame) {
  Item const item = item_at(menu->page, menu->item);
  switch (item) {
  case ITEM_CONTINUE:
  case ITEM_BACK:
    if (confirmed) {
      go_back(menu);
    }
    break;
  case ITEM_SETTINGS:
    if (confirmed) {
      *menu = (Menu){.page = PAGE_SETTINGS};
    }
    break;
  case ITEM_CONTROLS:
    if (confirmed) {
      *menu = (Menu){.page = PAGE_CONTROLS};
    }
    break;
  case ITEM_QUIT:
    frame->quit = confirmed;
    break;
  case ITEM_MASTER:
  case ITEM_EFFECTS:
  case ITEM_MUSIC:
  case ITEM_INTERFACE: {
    int *volume = &settings->volumes[volume_index(item)];
    *volume = int_clamp(*volume + step, 0, VOLUME_STEPS);
    break;
  }
  case ITEM_FULL_SCREEN:
    settings->full_screen = !settings->full_screen;
    break;
  case ITEM_LANGUAGE:
    settings->language = next_language(settings->language, step);
    break;
  case ITEM_UP:
  case ITEM_DOWN:
  case ITEM_LEFT:
  case ITEM_RIGHT:
  case ITEM_PRIMARY:
  case ITEM_MENU:
    menu->waiting = confirmed;
    break;
  case ITEM_RESET_CONTROLS:
    if (confirmed) {
      reset_controls(settings);
    }
    break;
  }
}

static void move_in_page(Menu *menu, Actions pressed, Settings *settings, Frame *frame) {
  int const count = item_count(menu->page);
  if (actions_have(pressed, ACTION_UP)) {
    menu->item = (menu->item + count - 1) % count;
  }
  if (actions_have(pressed, ACTION_DOWN)) {
    menu->item = (menu->item + 1) % count;
  }
  int const step =
      (int)actions_have(pressed, ACTION_RIGHT) - (int)actions_have(pressed, ACTION_LEFT);
  bool const confirmed = actions_have(pressed, ACTION_PRIMARY);
  if (step != 0 || confirmed) {
    use_item(menu, step, confirmed, settings, frame);
  }
}

void menu_update(Menu *menu, View_Input const *input, Settings *settings, Frame *frame) {
  Menu const before = *menu;
  Settings const previous_settings = *settings;
  if (menu->waiting) {
    menu->waiting = !input->captured;
  } else if (menu->page == PAGE_CLOSED) {
    if (input->interrupted || actions_have(input->pressed, ACTION_MENU)) {
      *menu = (Menu){.page = PAGE_MAIN};
    }
  } else if (actions_have(input->pressed, ACTION_MENU)) {
    go_back(menu);
  } else {
    move_in_page(menu, input->pressed, settings, frame);
  }
  frame->paused = menu->page != PAGE_CLOSED;
  frame->capturing = menu->waiting;
  if (menu->waiting) {
    frame->capture = item_action(item_at(PAGE_CONTROLS, menu->item));
  }
  bool const changed = !menu_equal(*menu, before) || !settings_equal(settings, &previous_settings);
  if (!input->interrupted && changed) {
    Sound_Request request = sound_request(SOUND_BEEP, SOUND_INTERFACE);
    request.gain = 0.3f;
    frame_sound(frame, request);
  }
}

static void draw_volume(Frame *frame, int volume, Vec2 right, Color color) {
  for (int step = 0; step < VOLUME_STEPS; step++) {
    f32 const left = right.x - (f32)(VOLUME_STEPS - step) * 6;
    Color const shade = step < volume ? color : (Color){1, 1, 1, 0.2f};
    draw_box(frame, (Vec2){left, right.y + 3}, (Vec2){4, 7}, shade);
  }
}

static void draw_value(Item item, bool waiting, Vec2 right, Color color, View_Input const *input,
                       Settings const *settings, Frame *frame) {
  Language const language = settings->language;
  switch (item) {
  case ITEM_MASTER:
  case ITEM_EFFECTS:
  case ITEM_MUSIC:
  case ITEM_INTERFACE:
    draw_volume(frame, settings->volumes[volume_index(item)], right, color);
    break;
  case ITEM_FULL_SCREEN:
    draw_right(frame, text_get(language, settings->full_screen ? TEXT_ON : TEXT_OFF), right, color);
    break;
  case ITEM_LANGUAGE:
    draw_right(frame, text_get(language, TEXT_LANGUAGE_NAME), right, color);
    break;
  case ITEM_UP:
  case ITEM_DOWN:
  case ITEM_LEFT:
  case ITEM_RIGHT:
  case ITEM_PRIMARY:
  case ITEM_MENU:
    if (waiting) {
      draw_right(frame, text_get(language, TEXT_PRESS_NEW), right, color);
    } else {
      Prompt const *prompt = &input->prompts[item_action(item)];
      draw_prompt(frame, prompt, (Vec2){right.x - prompt_width(prompt), right.y - 1});
    }
    break;
  case ITEM_CONTINUE:
  case ITEM_SETTINGS:
  case ITEM_CONTROLS:
  case ITEM_QUIT:
  case ITEM_RESET_CONTROLS:
  case ITEM_BACK:
    break;
  }
}

void menu_draw(Menu const *menu, View_Input const *input, Settings const *settings, Frame *frame) {
  if (menu->page == PAGE_CLOSED) {
    return;
  }
  Vec2 const canvas = picture_canvas(&frame->picture);
  int const count = item_count(menu->page);
  Vec2 const size = {MENU_WIDTH, (f32)(count * ROW_HEIGHT + 22)};
  Vec2 const corner = vec2_floor(vec2_divide(vec2_subtract(canvas, size), 2));
  draw_box(frame, (Vec2){}, canvas, (Color){0, 0, 0, 0.5f});
  draw_box(frame, (Vec2){corner.x - 1, corner.y - 1}, (Vec2){size.x + 2, size.y + 2}, ACCENT);
  draw_box(frame, corner, size, DARK);
  draw_centered(frame, text_get(settings->language, page_title(menu->page)), corner.y + 2, ACCENT);
  for (int index = 0; index < count; index++) {
    f32 const top = corner.y + 19 + (f32)(index * ROW_HEIGHT);
    Item const item = item_at(menu->page, index);
    bool const selected = index == menu->item;
    if (selected) {
      Vec2 const row = {corner.x + 4, top - 1};
      draw_box(frame, row, (Vec2){size.x - 8, ROW_HEIGHT}, (Color){1, 1, 1, 0.12f});
    }
    Color const color = selected ? ACCENT : LIGHT;
    draw_text(frame, text_get(settings->language, item_text(item)), (Vec2){corner.x + 10, top},
              color);
    Vec2 const right = {corner.x + size.x - 10, top};
    draw_value(item, selected && menu->waiting, right, color, input, settings, frame);
  }
}
