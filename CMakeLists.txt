cmake_minimum_required(VERSION 3.10)
project(floorplan C)

set(CMAKE_C_STANDARD 11)

find_package(OpenMP REQUIRED)

add_executable(floorplan floorplan.c floorplan.h)

target_link_libraries(floorplan PRIVATE OpenMP::OpenMP_C)

target_compile_options(floorplan PRIVATE -O3)

option(FLOORPLAN_GRAPHICS "Build optional SDL3 visualization" OFF)
if(FLOORPLAN_GRAPHICS)
  find_package(SDL3 3.2 CONFIG REQUIRED)
  target_sources(floorplan PRIVATE visualization.c visualization.h)
  target_link_libraries(floorplan PRIVATE SDL3::SDL3)
  target_compile_definitions(floorplan PRIVATE FLOORPLAN_GRAPHICS=1)
endif()
