#pragma once

#include <stddef.h>
#include <stdint.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

typedef int8_t i8;
typedef int16_t i16;
typedef int32_t i32;
typedef int64_t i64;

typedef size_t usize;
typedef ptrdiff_t isize;
typedef uintptr_t uptr;

typedef float f32;
typedef double f64;

#ifndef unreachable
#define unreachable() __builtin_unreachable()
#endif

static_assert(sizeof(int) == sizeof(i32));
#ifdef __wasm32__
static_assert(sizeof(usize) == sizeof(u32));
#else
static_assert(sizeof(usize) == sizeof(u64));
#endif
static_assert(sizeof(uptr) == sizeof(void *));
static_assert(sizeof(f32) == 4 && sizeof(f64) == 8);
