#pragma once

#include "game/state.h"

[[nodiscard]] Input bot_input(Game_State const *state);
[[nodiscard]] bool bot_finished(Game_State const *state);
