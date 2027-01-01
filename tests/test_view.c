#include "base/types.h"
#include "game/state.h"
#include "view/sounds.h"
#include "view/view.h"

typedef struct {
  Game_State rules;
  View_State view;
  Settings settings;
  Frame frame;
} Fixture;

static Fixture fixture_create(void) {
  Fixture fixture = {.settings = settings_default()};
  game_init(&fixture.rules, 1);
  view_init(&fixture.view, &fixture.rules);
  return fixture;
}

static void fixture_step(Fixture *fixture, View_Input input) {
  input.seconds = (f32)TICK_SECONDS;
  frame_clear(&fixture->frame);
  view_update(&fixture->view, &fixture->rules, &input, &fixture->settings, &fixture->frame);
}

static void test_one_press_makes_one_beep(void) {
  Fixture fixture = fixture_create();
  fixture_step(&fixture, (View_Input){});
  GUARD(fixture.frame.sound_count == 0);
  game_step(&fixture.rules, (Input){.pressed = action_bit(ACTION_PRIMARY)});
  fixture_step(&fixture, (View_Input){});
  GUARD(fixture.frame.sound_count == 1);
  GUARD(fixture.frame.sounds[0].sound == SOUND_BEEP);
  fixture_step(&fixture, (View_Input){});
  GUARD(fixture.frame.sound_count == 0);
}

static void test_the_menu_action_pauses_and_continues(void) {
  Fixture fixture = fixture_create();
  fixture_step(&fixture, (View_Input){});
  GUARD(!fixture.frame.paused);
  fixture_step(&fixture, (View_Input){.pressed = action_bit(ACTION_MENU)});
  GUARD(fixture.frame.paused);
  fixture_step(&fixture, (View_Input){});
  GUARD(fixture.frame.paused);
  fixture_step(&fixture, (View_Input){.pressed = action_bit(ACTION_MENU)});
  GUARD(!fixture.frame.paused);
}

static void test_an_interruption_pauses_and_never_continues(void) {
  Fixture fixture = fixture_create();
  for (int step = 0; step < 2; step++) {
    fixture_step(&fixture, (View_Input){.pressed = action_bit(ACTION_MENU), .interrupted = true});
    GUARD(fixture.frame.paused);
  }
}

int main(void) {
  test_one_press_makes_one_beep();
  test_the_menu_action_pauses_and_continues();
  test_an_interruption_pauses_and_never_continues();
  return 0;
}
