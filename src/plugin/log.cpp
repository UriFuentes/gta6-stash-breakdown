#include "plugin/log.h"

#include <windows.h>

#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>

namespace {

std::filesystem::path logPath() {
  HMODULE self = nullptr;
  GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                         GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                     reinterpret_cast<LPCWSTR>(&logPath), &self);
  wchar_t buf[MAX_PATH * 4]{};
  DWORD n = GetModuleFileNameW(self, buf, static_cast<DWORD>(std::size(buf)));
  std::filesystem::path dir = std::filesystem::path(std::wstring(buf, n)).parent_path();
  return dir / "StashBreakdown" / "StashBreakdown.log";
}

}  // namespace

void logLine(std::string_view line) {
  static std::mutex m;
  try {
    std::lock_guard lock(m);
    static const std::filesystem::path path = logPath();
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream f(path, std::ios::app | std::ios::binary);
    if (!f) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    char stamp[40];
    wsprintfA(stamp, "%04d-%02d-%02d %02d:%02d:%02d.%03d ", t.wYear, t.wMonth, t.wDay,
              t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    f << stamp << line << "\r\n";
  } catch (...) {
  }
}
