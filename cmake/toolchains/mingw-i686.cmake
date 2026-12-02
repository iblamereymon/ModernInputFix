set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR i686)
# Optional user-local Debian extraction prefix; omit for a system MinGW-w64 installation.
set(MINGW_ROOT "$ENV{MINGW_ROOT}" CACHE PATH "MinGW-w64 installation prefix containing bin/")
find_program(CMAKE_C_COMPILER NAMES i686-w64-mingw32-gcc-posix i686-w64-mingw32-gcc HINTS "${MINGW_ROOT}/bin" REQUIRED)
find_program(CMAKE_CXX_COMPILER NAMES i686-w64-mingw32-g++-posix i686-w64-mingw32-g++ HINTS "${MINGW_ROOT}/bin" REQUIRED)
find_program(CMAKE_RC_COMPILER NAMES i686-w64-mingw32-windres HINTS "${MINGW_ROOT}/bin" REQUIRED)
if(MINGW_ROOT)
    list(APPEND CMAKE_FIND_ROOT_PATH "${MINGW_ROOT}/i686-w64-mingw32")
endif()
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# windres otherwise searches for an unversioned GCC and can pick host gcc
# in user-local installations without Debian update-alternatives links.
set(CMAKE_RC_FLAGS_INIT "--preprocessor=\"${CMAKE_C_COMPILER}\" --preprocessor-arg=-E --preprocessor-arg=-xc --preprocessor-arg=-DRC_INVOKED")
