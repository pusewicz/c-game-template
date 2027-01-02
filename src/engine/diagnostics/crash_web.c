#include "base/types.h"
#include "engine/diagnostics/crash_internal.h"

#ifdef __EMSCRIPTEN__

#include <SDL3/SDL.h>
#include <emscripten.h>

#include "engine/storage/storage.h"

void crash_install_handlers(void) {
}

int crash_capture_stack(int limit, uptr frames[], void *fault) {
  (void)limit;
  (void)frames;
  (void)fault;
  return 0;
}

usize crash_system_stack(usize size, char text[]) {
  int const needed = emscripten_get_callstack(EM_LOG_JS_STACK | EM_LOG_NO_PATHS, text, (int)size);
  return needed > 0 ? SDL_strnlen(text, size) : 0;
}

void crash_address_owner(uptr address, Address_Owner *owner) {
  (void)address;
  *owner = (Address_Owner){.module = "unknown", .procedure = ""};
}

void crash_write_report(char const *path, usize size, char const text[]) {
  (void)file_write(path, (Bytes){.count = size, .data = (u8 const *)text});
}

void crash_exit(int code) {
  emscripten_force_exit(code);
}

#endif
