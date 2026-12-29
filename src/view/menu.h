#pragma once

#include "shared/api.h"

typedef enum Page {
  PAGE_CLOSED,
  PAGE_MAIN,
  PAGE_SETTINGS,
  PAGE_CONTROLS,
  PAGE_COUNT,
} Page;

typedef struct {
  Page page;
  int item;
  bool waiting;
} Menu;

void menu_update(Menu *menu, View_Input const *input, Settings *settings, Frame *frame);
void menu_draw(Menu const *menu, View_Input const *input, Settings const *settings, Frame *frame);
