// pacificrim - bring-up diagnostics: on a host crash (illegal instruction from
// a recompiler trap, or an access violation outside the guest memory window),
// write the host call stack as module+offset to crash_stack.txt next to the
// executable. Resolve with: python tools/pac/mapsym.py "<line>" pacificrim.map
// (from the Real Steel project; recompiled functions are named sub_XXXXXXXX).
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

LONG CALLBACK CrashLogger(EXCEPTION_POINTERS* info) {
  const DWORD code = info->ExceptionRecord->ExceptionCode;
  if (code != EXCEPTION_ILLEGAL_INSTRUCTION && code != EXCEPTION_ACCESS_VIOLATION &&
      code != EXCEPTION_INT_DIVIDE_BY_ZERO && code != EXCEPTION_STACK_OVERFLOW) {
    return EXCEPTION_CONTINUE_SEARCH;
  }
  if (code == EXCEPTION_ACCESS_VIOLATION) {
    // the runtime handles faults in guest memory (and the GPU register
    // window) itself: only note faults elsewhere
    const uint64_t address = info->ExceptionRecord->ExceptionInformation[1];
    if ((address >> 32) == 1) return EXCEPTION_CONTINUE_SEARCH;
  }
  static std::atomic<int> count{0};
  if (count.fetch_add(1) >= 4) return EXCEPTION_CONTINUE_SEARCH;
  CONTEXT c = *info->ContextRecord;
  std::string line;
  char head[96];
  std::snprintf(head, sizeof(head), "exception %08lX:", static_cast<unsigned long>(code));
  line += head;
  for (int n = 0; n < 32 && c.Rip != 0; ++n) {
    HMODULE mod = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(c.Rip), &mod);
    char name[MAX_PATH] = "?";
    if (mod != nullptr) GetModuleFileNameA(mod, name, sizeof(name));
    const char* file = std::strrchr(name, '\\');
    char b[160];
    std::snprintf(b, sizeof(b), " %s+%llX", file ? file + 1 : name,
                  static_cast<unsigned long long>(c.Rip - reinterpret_cast<uint64_t>(mod)));
    line += b;
    DWORD64 image_base = 0;
    PRUNTIME_FUNCTION fn = RtlLookupFunctionEntry(c.Rip, &image_base, nullptr);
    if (fn == nullptr) {
      if (IsBadReadPtr(reinterpret_cast<void*>(c.Rsp), 8)) break;
      c.Rip = *reinterpret_cast<DWORD64*>(c.Rsp);
      c.Rsp += 8;
      continue;
    }
    void* handler_data = nullptr;
    DWORD64 establisher = 0;
    RtlVirtualUnwind(UNW_FLAG_NHANDLER, image_base, c.Rip, fn, &c, &handler_data, &establisher, nullptr);
  }
  if (FILE* f = std::fopen("crash_stack.txt", "a")) {
    std::fprintf(f, "%s\n", line.c_str());
    std::fclose(f);
  }
  return EXCEPTION_CONTINUE_SEARCH;
}

const void* const g_crash_logger = AddVectoredExceptionHandler(1, CrashLogger);

}  // namespace
#endif
