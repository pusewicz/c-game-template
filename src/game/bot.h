#pragma once

#include "game/state.h"

[[nodiscard]] Input bot_input(GameState const *state);
[[nodiscard]] bool bot_finished(GameState const *state);
