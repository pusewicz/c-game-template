#pragma once

#include "engine/storage/storage.h"

void diagnostics_path(char path[PATH_SIZE], char const *directory, char const *name, int number);
void diagnostics_rotate(char const *directory, char const *name);
