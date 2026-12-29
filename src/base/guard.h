#pragma once

// Guards for debug and release builds. Everything here compiles away or
// degrades safely on compilers without the feature.

#ifndef __has_attribute
#define __has_attribute(x) 0
#endif
#ifndef __has_feature
#define __has_feature(x) 0
#endif

// Always on, release included. Crashes at the bug, with the location.
#define GUARD(cond)                                                                                \
  do {                                                                                             \
    if (!(cond)) {                                                                                 \
      guard_failed(__FILE__, __LINE__, #cond);                                                     \
    }                                                                                              \
  } while (0)

typedef void (*Guard_Handler)(char const *file, int line, char const *message);

void guard_set_handler(Guard_Handler handler);
[[noreturn]] void guard_failed(char const *file, int line, char const *message);

// Ties a pointer member to its length: int *items COUNTED_BY(count);
// Older Clangs reject this on pointers; verified on 23.
#if defined(__clang__) && !defined(__apple_build_version__) && __clang_major__ >= 23
#define COUNTED_BY(n) __attribute__((counted_by(n)))
#else
#define COUNTED_BY(n)
#endif

// For functions where unsigned wraparound is intended: hashes, RNGs.
#if defined(__clang__)
#define WRAPS                                                                                      \
  __attribute__((                                                                                  \
      no_sanitize("unsigned-integer-overflow", "unsigned-shift-base", "implicit-conversion")))
#else
#define WRAPS
#endif

// Checked at compile time by -Wthread-safety.
#if defined(__clang__)
#define CAPABILITY(name) __attribute__((capability(name)))
#define GUARDED_BY(lock) __attribute__((guarded_by(lock)))
#define ACQUIRES(lock) __attribute__((acquire_capability(lock), no_thread_safety_analysis))
#define RELEASES(lock) __attribute__((release_capability(lock), no_thread_safety_analysis))
#define REQUIRES(lock) __attribute__((requires_capability(lock)))
#else
#define CAPABILITY(name)
#define GUARDED_BY(lock)
#define ACQUIRES(lock)
#define RELEASES(lock)
#define REQUIRES(lock)
#endif

// Lets ASan see inside custom allocators.
#if __has_feature(address_sanitizer) || defined(__SANITIZE_ADDRESS__)
#include <sanitizer/asan_interface.h>
#define POISON(ptr, size) ASAN_POISON_MEMORY_REGION((ptr), (size))
#define UNPOISON(ptr, size) ASAN_UNPOISON_MEMORY_REGION((ptr), (size))
#define REDZONE 16u
#else
#define POISON(ptr, size) ((void)(ptr), (void)(size))
#define UNPOISON(ptr, size) ((void)(ptr), (void)(size))
#define REDZONE 0u
#endif
