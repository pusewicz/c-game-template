#include "engine/platform/platform_internal.h"

#ifdef _WIN32

#include <windows.h>

typedef DPI_AWARENESS_CONTEXT(WINAPI *GetContext)(void);
typedef BOOL(WINAPI *ContextsEqual)(DPI_AWARENESS_CONTEXT a, DPI_AWARENESS_CONTEXT b);

char const *dpi_awareness(void) {
  HMODULE const library = GetModuleHandleW(L"user32.dll");
  GetContext const get =
      (GetContext)(void (*)(void))GetProcAddress(library, "GetThreadDpiAwarenessContext");
  ContextsEqual const equal =
      (ContextsEqual)(void (*)(void))GetProcAddress(library, "AreDpiAwarenessContextsEqual");
  if (get == nullptr || equal == nullptr) {
    return "not known, the system is too old";
  }
  DPI_AWARENESS_CONTEXT const current = get();
  if (equal(current, DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) {
    return "per monitor, version 2";
  }
  if (equal(current, DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE)) {
    return "per monitor";
  }
  return equal(current, DPI_AWARENESS_CONTEXT_SYSTEM_AWARE) ? "system" : "none";
}

#else

char const *dpi_awareness(void) {
  return "";
}

#endif
