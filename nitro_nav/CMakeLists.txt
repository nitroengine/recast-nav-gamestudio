# nitro_nav.dll - Recast/Detour/DetourCrowd for GameStudio lite-C.
# GameStudio (acknex.exe) is 32-bit, so the DLL must be 32-bit too.
#   Visual Studio:  cmake -B build -A Win32  &&  cmake --build build --config Release
#   MinGW (32-bit): cmake -B build -G "MinGW Makefiles"  &&  cmake --build build
# The finished nitro_nav.dll is copied next to this file and into ../fps_template.
cmake_minimum_required(VERSION 3.16)
project(nitro_nav CXX)
set(CMAKE_CXX_STANDARD 17)
set(RC ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/recastnavigation)
file(GLOB RC_SOURCES ${RC}/Recast/Source/*.cpp ${RC}/Detour/Source/*.cpp ${RC}/DetourCrowd/Source/*.cpp)
add_library(nitro_nav SHARED nitro_nav.cpp ${RC_SOURCES})
target_include_directories(nitro_nav PRIVATE ${RC}/Recast/Include ${RC}/Detour/Include ${RC}/DetourCrowd/Include)
target_compile_definitions(nitro_nav PRIVATE DT_VIRTUAL_QUERYFILTER)   # lets routes keep away from a spot (nav_avoid)
set_target_properties(nitro_nav PROPERTIES PREFIX "")                  # nitro_nav.dll, not libnitro_nav.dll
if (MINGW)
  target_link_options(nitro_nav PRIVATE -static -static-libgcc -static-libstdc++)   # no extra MinGW DLLs to ship
endif()
if (MSVC)
  set_property(TARGET nitro_nav PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")      # no VC++ redistributable needed
endif()
if (CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(WARNING "This is a 64-bit build - GameStudio is 32-bit and will not load it. Use -A Win32 (Visual Studio) or a 32-bit MinGW.")
endif()
add_custom_command(TARGET nitro_nav POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:nitro_nav> ${CMAKE_CURRENT_SOURCE_DIR}/nitro_nav.dll
  COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:nitro_nav> ${CMAKE_CURRENT_SOURCE_DIR}/../fps_template/nitro_nav.dll
  COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/nitro_nav.h ${CMAKE_CURRENT_SOURCE_DIR}/../fps_template/nitro_nav.h)
