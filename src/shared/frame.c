#include "shared/frame.h"

SoundRequest sound_request(int sound, SoundGroup group) {
  return (SoundRequest){.sound = sound, .group = group, .gain = 1, .pan = 0, .pitch = 1};
}

void frame_clear(Frame *frame) {
  frame->sound_count = 0;
  frame->loop_count = 0;
  frame->paused = false;
  frame->quit = false;
  frame->capturing = false;
}

void frame_sound(Frame *frame, SoundRequest request) {
  GUARD(frame->sound_count < MAX_SOUNDS);
  frame->sounds[frame->sound_count] = request;
  frame->sound_count += 1;
}

void frame_loop(Frame *frame, LoopID id, SoundRequest request) {
  GUARD(frame->loop_count < MAX_LOOPS);
  frame->loops[frame->loop_count] = (LoopRequest){id, request};
  frame->loop_count += 1;
}
