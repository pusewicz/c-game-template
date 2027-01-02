#include "module/module.h"

#include "base/types.h"
#include "game/bot.h"
#include "game/state.h"
#include "layouts.h"
#include "view/sounds.h"
#include "view/view.h"

static void init_game(void *game, u64 seed) {
  game_init(game, seed);
}

static void step_game(void *game, Input input) {
  PROFILE_ZONE("Rules");
  game_step(game, input);
}

static Input ask_bot(void const *game) {
  return bot_input(game);
}

static Status game_status(void const *game) {
  Game_State const *state = game;
  return (Status){
      .seed = state->seed,
      .tick = state->tick,
      .hash = game_hash(state),
      .valid = game_is_valid(state),
      .bot_finished = bot_finished(state),
      .save_revision = state->save_revision,
  };
}

static void write_save(void const *game, usize size, void *data) {
  Game_State const *state = game;
  save_write(&state->save, size, data);
}

[[nodiscard]] static bool read_save(void *game, u32 version, Bytes data) {
  Game_State *state = game;
  return save_read(&state->save, version, data);
}

static void init_view(void *view, void const *game) {
  view_init(view, game);
}

static void update_view(void *view, void const *game, View_Input const *input, Settings *settings,
                        Frame *frame) {
  PROFILE_ZONE("View");
  view_update(view, game, input, settings, frame);
}

u64 module_layout(void) {
  return LAYOUT_API;
}

Api module_api(Guard_Handler handler, Profiler profiler) {
  guard_set_handler(handler);
  profiler_set(profiler);
  return (Api){
      .assets = {.sounds = sound_files()},
      .game = {sizeof(Game_State), alignof(Game_State), LAYOUT_GAME},
      .view = {sizeof(View_State), alignof(View_State), LAYOUT_VIEW},
      .save = {SAVE_VERSION, sizeof(Save), LAYOUT_SAVE},
      .game_init = init_game,
      .game_step = step_game,
      .game_bot = ask_bot,
      .game_status = game_status,
      .game_save = write_save,
      .game_load = read_save,
      .view_init = init_view,
      .view_update = update_view,
  };
}
