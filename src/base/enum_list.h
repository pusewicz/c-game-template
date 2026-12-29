#pragma once

#define ENUM_LIST_ROW(...) 0,

#define ENUM_LIST_IS_COMPLETE(LIST, COUNT)                                                         \
  static_assert(sizeof((char const[]){LIST(ENUM_LIST_ROW)}) == (COUNT))
