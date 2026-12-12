cmake_minimum_required(VERSION 3.21)
project(VinzTrajectory VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "GEODE_SDK belum diset. Arahkan ke folder Geode SDK 6.1.0.")
endif()
add_subdirectory($ENV{GEODE_SDK} $ENV{GEODE_SDK}/build)

add_library(${PROJECT_NAME} SHARED
    src/mod/main.cpp
    src/mod/panel.cpp
    src/mod/state.cpp
    src/core/physics.cpp
    src/core/pathfinder.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE src)
# GDR is vendored (no CPM, no GitHub fetch at build time). SYSTEM keeps its warnings quiet.
target_include_directories(${PROJECT_NAME} SYSTEM PRIVATE third_party/gdr/include)

setup_geode_mod(${PROJECT_NAME})
