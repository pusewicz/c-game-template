#include "engine/audio/audio.h"

#include "base/profile.h"
#include "base/types.h"

enum {
  BLOCK_FRAMES = 256
};

static constexpr f32 LIMITER_RELEASE = (f32)(1.0 / (0.2 * SAMPLE_RATE));

[[nodiscard]] static bool check(ma_result result) {
  if (result != MA_SUCCESS) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "miniaudio failed: %s",
                 ma_result_description(result));
    return false;
  }
  return true;
}

static void lock(Audio *audio) ACQUIRES(audio->output) {
  if (audio->output.stream != nullptr) {
    SDL_LockAudioStream(audio->output.stream);
  }
}

static void unlock(Audio *audio) RELEASES(audio->output) {
  if (audio->output.stream != nullptr) {
    SDL_UnlockAudioStream(audio->output.stream);
  }
}

static void limit(f32 *gain, int count, Stereo output[]) {
  for (int index = 0; index < count; index++) {
    Stereo *frame = &output[index];
    *gain += (1 - *gain) * LIMITER_RELEASE;
    f32 const peak = float_max(SDL_fabsf(frame->left), SDL_fabsf(frame->right));
    if (peak * *gain > LIMITER_CEILING) {
      *gain = LIMITER_CEILING / peak;
    }
    frame->left *= *gain;
    frame->right *= *gain;
  }
}

void audio_render(Audio *audio, int count, Stereo output[]) {
  PROFILE_ZONE("Render sound");
  ma_uint64 read = 0;
  if (ma_engine_read_pcm_frames(&audio->engine, output, (ma_uint64)count, &read) != MA_SUCCESS) {
    read = 0;
  }
  for (int index = (int)read; index < count; index++) {
    output[index] = (Stereo){};
  }
  limit(&audio->limiter_gain, count, output);
}

static void SDLCALL output_callback(void *user_data, SDL_AudioStream *stream, int additional,
                                    int total) {
  (void)total;
  Stereo frames[BLOCK_FRAMES];
  for (int left = additional; left > 0; left -= (int)sizeof frames) {
    audio_render(user_data, BLOCK_FRAMES, frames);
    if (!SDL_PutAudioStreamData(stream, frames, sizeof frames)) {
      return;
    }
  }
}

[[nodiscard]] static bool create_groups(Audio *audio) {
  for (int group = 0; group < SOUND_GROUP_COUNT; group++) {
    ma_sound_group_config config = ma_sound_group_config_init_2(&audio->engine);
    config.volumeSmoothTimeInPCMFrames = SMOOTH_FRAMES;
    config.flags = MA_SOUND_FLAG_NO_SPATIALIZATION | MA_SOUND_FLAG_NO_PITCH;
    if (!check(ma_sound_group_init_ex(&audio->engine, &config, &audio->groups[group]))) {
      return false;
    }
    audio->group_count += 1;
  }
  return true;
}

bool audio_init(Audio *audio, ma_allocation_callbacks const *allocations) {
  audio->limiter_gain = 1;
  ma_resource_manager_config resources = ma_resource_manager_config_init();
  resources.jobThreadCount = 0;
  resources.flags = MA_RESOURCE_MANAGER_FLAG_NON_BLOCKING | MA_RESOURCE_MANAGER_FLAG_NO_THREADING;
  ma_engine_config config = ma_engine_config_init();
  config.noDevice = MA_TRUE;
  config.channels = 2;
  config.sampleRate = SAMPLE_RATE;
  config.pResourceManager = &audio->resources;
  if (allocations != nullptr) {
    resources.allocationCallbacks = *allocations;
    config.allocationCallbacks = *allocations;
  }
  audio->resources_ready = check(ma_resource_manager_init(&resources, &audio->resources));
  audio->engine_ready = audio->resources_ready && check(ma_engine_init(&config, &audio->engine));
  return audio->engine_ready && create_groups(audio);
}

bool audio_open_output(Audio *audio) {
  if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot start the sound system: %s", SDL_GetError());
    return false;
  }
  audio->system = true;
  SDL_AudioSpec const spec = {.format = SDL_AUDIO_F32, .channels = 2, .freq = SAMPLE_RATE};
  audio->output.stream =
      SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, output_callback, audio);
  if (audio->output.stream == nullptr || !SDL_ResumeAudioStreamDevice(audio->output.stream)) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot open the sound output: %s", SDL_GetError());
    return false;
  }
  return true;
}

static void voice_stop(Voice *voice) {
  if (voice->active) {
    ma_sound_uninit(&voice->sound);
    ma_audio_buffer_ref_uninit(&voice->source);
    *voice = (Voice){};
  }
}

static void stop_everything(Audio *audio) REQUIRES(audio->output) {
  for (int index = 0; index < VOICE_COUNT; index++) {
    voice_stop(&audio->voices[index]);
  }
  for (int index = 0; index < LOOP_COUNT; index++) {
    voice_stop(&audio->loops[index]);
  }
}

static void delete_clips(int count, Clip *clips) {
  for (int index = 0; index < count; index++) {
    ma_free(clips[index].frames, nullptr);
  }
  SDL_free(clips);
}

void audio_destroy(Audio *audio) {
  if (audio->output.stream != nullptr) {
    SDL_DestroyAudioStream(audio->output.stream);
    audio->output.stream = nullptr;
  }
  if (audio->system) {
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
  }
  lock(audio);
  stop_everything(audio);
  unlock(audio);
  for (int group = 0; group < audio->group_count; group++) {
    ma_sound_group_uninit(&audio->groups[group]);
  }
  if (audio->engine_ready) {
    ma_engine_uninit(&audio->engine);
  }
  if (audio->resources_ready) {
    ma_resource_manager_uninit(&audio->resources);
  }
  delete_clips(audio->clip_count, audio->clips);
  *audio = (Audio){};
}

bool audio_decode(Bytes file, Clip *clip) {
  ma_decoder_config config = ma_decoder_config_init(ma_format_f32, 2, SAMPLE_RATE);
  ma_uint64 count = 0;
  void *frames = nullptr;
  if (!check(ma_decode_memory(file.data, file.count, &config, &count, &frames))) {
    return false;
  }
  *clip = (Clip){.count = (usize)count, .frames = frames};
  return true;
}

bool audio_set_sounds(Audio *audio, Byte_Files files) {
  int const count = (int)files.count;
  Clip *clips = SDL_calloc((usize)count, sizeof *clips);
  GUARD(clips != nullptr);
  for (int index = 0; index < count; index++) {
    if (!audio_decode(slice_at(files, (usize)index), &clips[index])) {
      SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot read the sound %d", index);
      delete_clips(count, clips);
      return false;
    }
  }
  lock(audio);
  stop_everything(audio);
  delete_clips(audio->clip_count, audio->clips);
  audio->clip_count = count;
  audio->clips = clips;
  unlock(audio);
  return true;
}

static Voice *oldest_voice(int count, Voice voices[]) {
  Voice *chosen = &voices[0];
  for (int index = 0; index < count; index++) {
    if (!voices[index].active) {
      return &voices[index];
    }
    if (voices[index].started < chosen->started) {
      chosen = &voices[index];
    }
  }
  return chosen;
}

static void voice_adjust(Voice *voice, Sound_Request request) {
  ma_sound_set_volume(&voice->sound, request.gain);
  ma_sound_set_pan(&voice->sound, request.pan);
  ma_sound_set_pitch(&voice->sound, request.pitch);
}

[[nodiscard]] static bool voice_start(Audio *audio, Voice *voice, Sound_Request request,
                                      bool looping) REQUIRES(audio->output) {
  voice_stop(voice);
  GUARD(request.sound >= 0 && request.sound < audio->clip_count);
  Clip const *clip = &audio->clips[request.sound];
  if (!check(
          ma_audio_buffer_ref_init(ma_format_f32, 2, clip->frames, clip->count, &voice->source))) {
    return false;
  }
  if (!check(ma_sound_init_from_data_source(&audio->engine, &voice->source,
                                            MA_SOUND_FLAG_NO_SPATIALIZATION,
                                            &audio->groups[request.group], &voice->sound))) {
    ma_audio_buffer_ref_uninit(&voice->source);
    return false;
  }
  audio->play_count += 1;
  voice->active = true;
  voice->started = audio->play_count;
  voice_adjust(voice, request);
  if (looping) {
    ma_sound_set_looping(&voice->sound, MA_TRUE);
    ma_sound_set_fade_in_pcm_frames(&voice->sound, 0, 1, FADE_FRAMES);
  }
  return check(ma_sound_start(&voice->sound));
}

static Voice *find_loop(Audio *audio, Loop_Id id) REQUIRES(audio->output) {
  for (int index = 0; index < LOOP_COUNT; index++) {
    Voice *loop = &audio->loops[index];
    if (loop->active && !loop->ending && loop->loop.value == id.value) {
      return loop;
    }
  }
  return nullptr;
}

[[nodiscard]] static bool is_requested(Loop_Id id, Loop_Requests requests) {
  for (usize index = 0; index < requests.count; index++) {
    if (slice_at(requests, index).id.value == id.value) {
      return true;
    }
  }
  return false;
}

static void end_loops(Audio *audio, Loop_Requests requests) REQUIRES(audio->output) {
  for (int index = 0; index < LOOP_COUNT; index++) {
    Voice *loop = &audio->loops[index];
    if (!loop->active) {
      continue;
    }
    if (loop->ending) {
      if (!ma_sound_is_playing(&loop->sound)) {
        voice_stop(loop);
      }
    } else if (!is_requested(loop->loop, requests)) {
      loop->ending = true;
      ma_sound_stop_with_fade_in_pcm_frames(&loop->sound, FADE_FRAMES);
    }
  }
}

static void start_loops(Audio *audio, Loop_Requests requests) REQUIRES(audio->output) {
  for (usize index = 0; index < requests.count; index++) {
    Loop_Request const wanted = slice_at(requests, index);
    Voice *loop = find_loop(audio, wanted.id);
    if (loop != nullptr) {
      voice_adjust(loop, wanted.request);
      continue;
    }
    loop = oldest_voice(LOOP_COUNT, audio->loops);
    if (voice_start(audio, loop, wanted.request, true)) {
      loop->loop = wanted.id;
    }
  }
}

void audio_update(Audio *audio, Sound_Requests sounds, Loop_Requests loops) {
  lock(audio);
  for (int index = 0; index < VOICE_COUNT; index++) {
    Voice *voice = &audio->voices[index];
    if (voice->active && ma_sound_at_end(&voice->sound)) {
      voice_stop(voice);
    }
  }
  for (usize index = 0; index < sounds.count; index++) {
    (void)voice_start(audio, oldest_voice(VOICE_COUNT, audio->voices), slice_at(sounds, index),
                      false);
  }
  end_loops(audio, loops);
  start_loops(audio, loops);
  unlock(audio);
}

void audio_set_volume(Audio *audio, Audio_Volumes volumes) {
  lock(audio);
  (void)check(ma_engine_set_volume(&audio->engine, volumes.master));
  for (int group = 0; group < SOUND_GROUP_COUNT; group++) {
    ma_sound_group_set_volume(&audio->groups[group], volumes.groups[group]);
  }
  unlock(audio);
}

void audio_set_paused(Audio *audio, bool const paused[SOUND_GROUP_COUNT]) {
  if (SDL_memcmp(paused, audio->paused, sizeof audio->paused) == 0) {
    return;
  }
  lock(audio);
  for (int group = 0; group < SOUND_GROUP_COUNT; group++) {
    ma_sound *sound = &audio->groups[group];
    if (paused[group] && !audio->paused[group]) {
      ma_sound_stop_with_fade_in_pcm_frames(sound, SMOOTH_FRAMES);
    } else if (!paused[group] && audio->paused[group]) {
      ma_sound_reset_stop_time_and_fade(sound);
      ma_sound_set_fade_in_pcm_frames(sound, 0, 1, SMOOTH_FRAMES);
      (void)check(ma_sound_start(sound));
    }
    audio->paused[group] = paused[group];
  }
  unlock(audio);
}

void audio_set_output_active(Audio *audio, bool active) {
  SDL_AudioStream *stream = audio->output.stream;
  if (stream == nullptr || SDL_AudioStreamDevicePaused(stream) == !active) {
    return;
  }
  bool const changed =
      active ? SDL_ResumeAudioStreamDevice(stream) : SDL_PauseAudioStreamDevice(stream);
  if (!changed) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot pause or resume the sound output: %s",
                SDL_GetError());
  }
}
