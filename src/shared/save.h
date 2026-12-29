#pragma once

#include "base/bytes.h"
#include "base/types.h"

typedef struct {
  usize size;
  void (*upgrade)(void *data);
} Save_Step;

DEFINE_SLICE(Save_Steps, Save_Step const);

typedef struct {
  usize size;
  void *data;
} Save_Buffer;

[[nodiscard]] bool save_upgrade(Save_Steps steps, u32 version, Bytes data, Save_Buffer buffer);
