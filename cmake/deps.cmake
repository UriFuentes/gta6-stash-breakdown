include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

FetchContent_Declare(minhook
  GIT_REPOSITORY https://github.com/TsudaKageyu/minhook.git
  GIT_TAG v1.3.4
  GIT_SHALLOW TRUE)
FetchContent_Declare(googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG v1.15.2
  GIT_SHALLOW TRUE)

set(INSTALL_GTEST OFF CACHE INTERNAL "")
FetchContent_MakeAvailable(minhook googletest)
