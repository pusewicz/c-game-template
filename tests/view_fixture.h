#pragma once

#include <stdlib.h>

#include "base/types.h"
#include "game/state.h"
#include "view/view.h"

typedef struct {
  Game_State rules;
  View_State view;
  Settings settings;
  Frame frame;
} Fixture;

static inline Fixture *fixture_create(void) {
  Fixture *fixture = calloc(1, sizeof *fixture);
  GUARD(fixture != nullptr);
  fixture->settings = settings_default();
  game_init(&fixture->rules, 1);
  view_init(&fixture->view, &fixture->rules);
  return fixture;
}

static inline void fixture_update(Fixture *fixture, View_Input input, Picture_Layout layout) {
  frame_clear(&fixture->frame, layout);
  view_update(&fixture->view, &fixture->rules, &input, &fixture->settings, &fixture->frame);
}

static inline void fixture_step(Fixture *fixture, View_Input input) {
  input.seconds = (f32)TICK_SECONDS;
  fixture_update(fixture, input, (Picture_Layout){CANVAS_SMALLEST, CANVAS_SMALLEST, 1});
}

static inline void fixture_press(Fixture *fixture, Action action) {
  fixture_step(fixture, (View_Input){.pressed = action_bit(action)});
}
