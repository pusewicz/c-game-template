#include "base/types.h"
#include "engine/diagnostics/crash_internal.h"

#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)

#include <SDL3/SDL.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef __APPLE__
#include <libunwind.h>
#include <mach/thread_status.h>
#include <pthread.h>
#include <sys/ucontext.h>
#else
#include <execinfo.h>
#endif

enum {
  SIGNAL_STACK_SIZE = 256 * 1024
};

static int const SIGNALS[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT, SIGTRAP};

static char signal_stack[SIGNAL_STACK_SIZE];

static char const *signal_name(int number) {
  switch (number) {
  case SIGSEGV:
    return "SIGSEGV";
  case SIGBUS:
    return "SIGBUS";
  case SIGILL:
    return "SIGILL";
  case SIGFPE:
    return "SIGFPE";
  case SIGABRT:
    return "SIGABRT";
  case SIGTRAP:
    return "SIGTRAP";
  default:
    return "unknown";
  }
}

static void handle_signal(int number, siginfo_t *info, void *user_context) {
  signal(number, SIG_DFL);
  char message[128];
  SDL_snprintf(message, sizeof message, "Signal %s at address 0x%" SDL_PRIx64, signal_name(number),
               (u64)(uptr)info->si_addr);
  crash_write(message, user_context);
}

void crash_install_handlers(void) {
  stack_t const stack = {.ss_sp = signal_stack, .ss_size = SIGNAL_STACK_SIZE};
  sigaltstack(&stack, nullptr);
  struct sigaction action = {.sa_flags = SA_SIGINFO | SA_ONSTACK};
  action.sa_sigaction = handle_signal;
  for (usize index = 0; index < SDL_arraysize(SIGNALS); index++) {
    sigaction(SIGNALS[index], &action, nullptr);
  }
}

#ifdef __APPLE__

static constexpr uptr ADDRESS_MASK = 0x7fffffffffff;

typedef struct {
  uptr next;
  uptr caller;
} Frame_Link;

static int walk_frame_links(int count, int limit, uptr frames[], ucontext_t const *context) {
  uptr const top = (uptr)pthread_get_stackaddr_np(pthread_self());
  uptr const bottom = top - pthread_get_stacksize_np(pthread_self());
  uptr link = arm_thread_state64_get_fp(context->uc_mcontext->__ss);
  if (count < limit) {
    frames[count] = arm_thread_state64_get_lr(context->uc_mcontext->__ss) & ADDRESS_MASK;
    count += 1;
  }
  while (count < limit && link >= bottom && link <= top - sizeof(Frame_Link) &&
         link % alignof(Frame_Link) == 0) {
    Frame_Link const frame = *(Frame_Link const *)link;
    if (frame.caller == 0 || frame.next <= link) {
      break;
    }
    frames[count] = frame.caller & ADDRESS_MASK;
    count += 1;
    link = frame.next;
  }
  return count;
}

static_assert(sizeof(_STRUCT_ARM_THREAD_STATE64) <= sizeof(unw_context_t));

int crash_capture_stack(int limit, uptr frames[], void *fault) {
  unw_context_t registers;
  unw_cursor_t cursor;
  if (unw_getcontext(&registers) != 0) {
    return 0;
  }
  if (fault != nullptr) {
    ucontext_t const *context = fault;
    SDL_memcpy(&registers, &context->uc_mcontext->__ss, sizeof context->uc_mcontext->__ss);
  }
  if (unw_init_local(&cursor, &registers) != 0) {
    return 0;
  }
  int count = 0;
  while (count < limit) {
    unw_word_t address;
    if (unw_get_reg(&cursor, UNW_REG_IP, &address) != 0) {
      break;
    }
    frames[count] = (uptr)address;
    count += 1;
    if (unw_step(&cursor) <= 0) {
      break;
    }
  }
  return fault != nullptr && count == 1 ? walk_frame_links(count, limit, frames, fault) : count;
}

#else

int crash_capture_stack(int limit, uptr frames[], void *fault) {
  (void)fault;
  void *addresses[64];
  int const count = backtrace(addresses, SDL_min(limit, 64));
  for (int index = 0; index < count; index++) {
    frames[index] = (uptr)addresses[index];
  }
  return count;
}

#endif

usize crash_system_stack(usize size, char text[]) {
  (void)size;
  (void)text;
  return 0;
}

void crash_address_owner(uptr address, Address_Owner *owner) {
  Dl_info info;
  *owner = (Address_Owner){.module = "unknown", .procedure = ""};
  if (dladdr((void const *)address, &info) == 0) {
    return;
  }
  SDL_strlcpy(owner->module, info.dli_fname, sizeof owner->module);
  owner->base = (uptr)info.dli_fbase;
  owner->procedure = info.dli_sname != nullptr ? info.dli_sname : "";
}

void crash_write_report(char const *path, usize size, char const text[]) {
  int const file = open(path, O_WRONLY | O_CREAT | O_TRUNC, S_IRUSR | S_IWUSR);
  if (file < 0) {
    return;
  }
  ssize_t const written = write(file, text, size);
  (void)written;
  close(file);
}

void crash_exit(int code) {
  _Exit(code);
}

#endif
