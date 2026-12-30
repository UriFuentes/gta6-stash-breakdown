#include "game/safe_mem.h"

#include <windows.h>

#include <cstring>

bool safeCopy(void* dst, const void* src, std::size_t n) {
  __try {
    std::memcpy(dst, src, n);
    return true;
  } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ||
                      GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR ||
                      GetExceptionCode() == EXCEPTION_GUARD_PAGE
                  ? EXCEPTION_EXECUTE_HANDLER
                  : EXCEPTION_CONTINUE_SEARCH) {
    return false;
  }
}
