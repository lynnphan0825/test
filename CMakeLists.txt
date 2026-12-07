cmake_minimum_required(VERSION 3.20)
project(AoiSystem LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Vendor SDK backends are opt-in so the project builds on a PC without hardware.
option(AOI_WITH_HIKROBOT "Build the Hikrobot MVS camera backend (requires MVS SDK)" OFF)
option(AOI_WITH_ADLINK   "Build the ADLINK APS motion backend (requires APS SDK)" OFF)
option(AOI_BUILD_TESTS   "Build the test executables" ON)
option(AOI_BUILD_APP     "Build the Qt frontend" ON)
option(AOI_MOCK_MODE     "Use mock backends (laptop-safe build, no SDK)" OFF)

add_subdirectory(core)
add_subdirectory(hal)

if(AOI_BUILD_APP)
  add_subdirectory(app)
endif()

if(AOI_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
