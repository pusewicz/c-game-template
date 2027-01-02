#include "base/types.h"
#include "engine/diagnostics/crash_internal.h"

#ifdef _WIN32

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <windows.h>

enum {
  RESERVED_STACK_SIZE = 128 * 1024,
  WIDE_PATH_SIZE = 4096
};

static LONG WINAPI handle_exception(EXCEPTION_POINTERS *exception) {
  EXCEPTION_RECORD const *record = exception->ExceptionRecord;
  char message[128];
  SDL_snprintf(message, sizeof message, "Exception 0x%lX at address 0x%" SDL_PRIx64,
               record->ExceptionCode, (u64)(uptr)record->ExceptionAddress);
  crash_write(message, exception);
  return EXCEPTION_CONTINUE_SEARCH;
}

void crash_install_handlers(void) {
  ULONG size = RESERVED_STACK_SIZE;
  SetThreadStackGuarantee(&size);
  SetUnhandledExceptionFilter(handle_exception);
}

int crash_capture_stack(int limit, uptr frames[], void *fault) {
  (void)fault;
  void *addresses[64];
  int const count = CaptureStackBackTrace(0, (DWORD)SDL_min(limit, 64), addresses, nullptr);
  for (int index = 0; index < count; index++) {
    frames[index] = (uptr)addresses[index];
  }
  return count;
}

usize crash_system_stack(usize size, char text[]) {
  (void)size;
  (void)text;
  return 0;
}

void crash_address_owner(uptr address, Address_Owner *owner) {
  *owner = (Address_Owner){.module = "unknown", .procedure = ""};
  MEMORY_BASIC_INFORMATION memory;
  if (VirtualQuery((void const *)address, &memory, sizeof memory) == 0) {
    return;
  }
  WCHAR name[CRASH_MODULE_SIZE / 4];
  DWORD const length =
      GetModuleFileNameW((HMODULE)memory.AllocationBase, name, (DWORD)SDL_arraysize(name));
  int const bytes = WideCharToMultiByte(CP_UTF8, 0, name, (int)length, owner->module,
                                        CRASH_MODULE_SIZE - 1, nullptr, nullptr);
  owner->module[bytes] = '\0';
  owner->base = (uptr)memory.AllocationBase;
}

void crash_write_report(char const *path, usize size, char const text[]) {
  WCHAR wide[WIDE_PATH_SIZE];
  if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wide, WIDE_PATH_SIZE) == 0) {
    return;
  }
  HANDLE file =
      CreateFileW(wide, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) {
    return;
  }
  DWORD written = 0;
  WriteFile(file, text, (DWORD)size, &written, nullptr);
  CloseHandle(file);
}

void crash_exit(int code) {
  TerminateProcess(GetCurrentProcess(), (UINT)code);
  abort();
}

#endif
