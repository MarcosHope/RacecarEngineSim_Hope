cmake_minimum_required(VERSION 3.16)
project(engine_sim CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# ---- Dependencies: fetched as source archives (no git required) ----
include(FetchContent)
if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()

set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)

FetchContent_Declare(glfw
  URL https://github.com/glfw/glfw/archive/refs/tags/3.4.zip
)
FetchContent_Declare(imgui
  URL https://github.com/ocornut/imgui/archive/refs/tags/v1.91.8.zip
)
FetchContent_MakeAvailable(glfw imgui)

# Dear ImGui ships no CMakeLists; build it as a small static library.
add_library(imgui_lib STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
)
target_include_directories(imgui_lib PUBLIC
  ${imgui_SOURCE_DIR}
  ${imgui_SOURCE_DIR}/backends
)
target_link_libraries(imgui_lib PUBLIC glfw)

# ---- The app ----
add_executable(engine_sim
  src/main.cpp
  src/engine_sim.cpp
  src/engine_visual.cpp
  src/car_sim.cpp
  src/car_visual.cpp
  src/renderer.cpp
  src/gl_core.cpp
  src/ui.cpp
  src/audio.cpp
  src/selftest.cpp
)
target_link_libraries(engine_sim PRIVATE imgui_lib glfw)

# Windows: waveOut audio lives in winmm.
if(WIN32)
  target_link_libraries(engine_sim PRIVATE winmm)
endif()

# MinGW: statically link the runtime so the exe runs without compiler DLLs on PATH.
if(MINGW)
  target_link_options(engine_sim PRIVATE -static)
endif()
