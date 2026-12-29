#include "shared/frame.h"

Sound_Request sound_request(int sound, Sound_Group group) {
  return (Sound_Request){.sound = sound, .group = group, .gain = 1, .pan = 0, .pitch = 1};
}

void frame_clear(Frame *frame, Picture_Layout layout) {
  picture_clear(&frame->picture, layout);
  frame->sound_count = 0;
  frame->loop_count = 0;
  frame->paused = false;
  frame->quit = false;
  frame->capturing = false;
}

void frame_sound(Frame *frame, Sound_Request request) {
  GUARD(frame->sound_count < MAX_SOUNDS);
  frame->sounds[frame->sound_count] = request;
  frame->sound_count += 1;
}

void frame_loop(Frame *frame, Loop_Id id, Sound_Request request) {
  GUARD(frame->loop_count < MAX_LOOPS);
  frame->loops[frame->loop_count] = (Loop_Request){id, request};
  frame->loop_count += 1;
}
