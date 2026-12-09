# Hardware abstraction layer.
#
# This is the ONLY place vendor SDKs are allowed to appear. Nothing above this
# directory may include MvCameraControl.h or APS_* headers.

if(AOI_MOCK_MODE)
  find_package(Qt6 REQUIRED COMPONENTS Core)
  message(STATUS "Building aoi_hal in MOCK MODE")
  add_library(aoi_hal STATIC src/HikCamera.cpp)
  target_link_libraries(aoi_hal PUBLIC aoi_core Qt6::Core)
  target_include_directories(aoi_hal PUBLIC include)
  target_compile_definitions(aoi_hal PUBLIC AOI_MOCK_MODE=1)
elseif(AOI_WITH_HIKROBOT)
  if(NOT DEFINED AOI_MVS_ROOT OR AOI_MVS_ROOT STREQUAL "")
    set(AOI_MVS_ROOT "$ENV{MVS_ROOT}")
  endif()

  if(NOT AOI_MVS_ROOT)
    message(FATAL_ERROR
      "AOI_WITH_HIKROBOT=ON requires the MVS SDK root.\n"
      "Configure with: -DAOI_MVS_ROOT=\"C:/Program Files (x86)/MVS\"\n"
      "Verify the Includes and Libraries/win64 paths exist on the AOI PC.")
  endif()

  add_library(aoi_hal STATIC src/HikCamera.cpp)
  target_link_libraries(aoi_hal PUBLIC aoi_core)

  # Headers only - we use them for type definitions and enum values.
  # MvCameraControl.dll is loaded at runtime via LoadLibrary + GetProcAddress
  # in HikCamera.cpp, so the resulting binary has NO hard link-time dependency
  # on the DLL. Same binary runs on a laptop without MVS (open() returns false
  # with a descriptive error) and on the production PC (DLL loaded lazily).
  target_include_directories(aoi_hal PUBLIC include)
  target_include_directories(aoi_hal PRIVATE "${AOI_MVS_ROOT}/Development/Includes")

  target_compile_definitions(aoi_hal PUBLIC AOI_WITH_HIKROBOT=1)
  target_compile_definitions(aoi_hal PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
else()
  message(STATUS "AOI_WITH_HIKROBOT=OFF: HikCamera is not compiled. Enable it on the AOI PC.")
endif()
