#!/bin/sh
# Build nitro_nav.dll on Linux with the 32-bit MinGW cross compiler (Debian/Ubuntu: apt install g++-mingw-w64-i686)
cd "$(dirname "$0")"
cat > /tmp/nitro_nav_mingw32.cmake <<T
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_CXX_COMPILER i686-w64-mingw32-g++)
T
cmake -B build-mingw -DCMAKE_TOOLCHAIN_FILE=/tmp/nitro_nav_mingw32.cmake -DCMAKE_BUILD_TYPE=Release && cmake --build build-mingw -j
