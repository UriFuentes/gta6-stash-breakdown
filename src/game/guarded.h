#pragma once
#include <windows.h>

// Calls a game function that only reads. False instead of a crash if it runs into memory that
// another thread has just changed.
template <class R, class... P, class... A>
bool guardedCall(R& out, R (*fn)(P...), A... args) {
  __try {
    out = fn(args...);
    return true;
  } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ||
                      GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR
                  ? EXCEPTION_EXECUTE_HANDLER
                  : EXCEPTION_CONTINUE_SEARCH) {
    return false;
  }
}

template <class... P, class... A>
bool guardedRun(void (*fn)(P...), A... args) {
  __try {
    fn(args...);
    return true;
  } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ||
                      GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR
                  ? EXCEPTION_EXECUTE_HANDLER
                  : EXCEPTION_CONTINUE_SEARCH) {
    return false;
  }
}
