#pragma once

#include "base/bytes.h"
#include "base/types.h"

typedef struct {
  usize size;
  void (*upgrade)(void *data);
} SaveStep;

DEFINE_SLICE(SaveSteps, SaveStep const);

typedef struct {
  usize size;
  void *data;
} SaveBuffer;

[[nodiscard]] bool save_upgrade(SaveSteps steps, u32 version, Bytes data, SaveBuffer buffer);
