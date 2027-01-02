#pragma once

#include "game/state.h"
#include "shared/api.h"

typedef struct {
  bool paused;
} ViewState;

void view_init(ViewState *state, GameState const *rules);
void view_update(ViewState *state, GameState const *rules, ViewInput const *input,
                 Settings *settings, Frame *frame);
