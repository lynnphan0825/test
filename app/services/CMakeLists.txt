find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Widgets Concurrent)

set(CMAKE_AUTOMOC ON)

set(AOI_SERVICES_SRC
  AppLogger.cpp
  OeeCounter.cpp
  ModeManager.cpp
  ProductData.cpp
  InspectionRunner.cpp
  Recipe.cpp
  QtInspectionEngine.cpp
  TextRules.cpp
  QtTemplateMatcher.cpp
  InkRules.cpp
  OcrPreprocess.cpp
  OcrParsing.cpp
  TesseractCliEngine.cpp
  MotionService.cpp
  MesClient.h
  MesClient.cpp
  CameraSettingsStore.cpp
  AppSettingsStore.cpp
  InkCalibrationLog.cpp
  ThemeLoader.cpp)

add_library(aoi_services STATIC ${AOI_SERVICES_SRC})

# Tesseract OCR engine uses CLI (tesseract.exe via QProcess), no dev files needed.
# MSVC: inject CRT headers since Ninja generator doesn't propagate vcvars INCLUDE env
if(MSVC)
  target_include_directories(aoi_services PUBLIC
    "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207/include"
    "C:/Program Files (x86)/Windows Kits/10/include/10.0.26100.0/ucrt"
  )
endif()

target_link_libraries(aoi_services PUBLIC aoi_core Qt6::Core Qt6::Gui Qt6::Network Qt6::Widgets Qt6::Concurrent)

# Propagate Qt6 include dirs
get_target_property(_qtc_includes Qt6::Core INTERFACE_INCLUDE_DIRECTORIES)
get_target_property(_qtg_includes Qt6::Gui INTERFACE_INCLUDE_DIRECTORIES)
get_target_property(_qtn_includes Qt6::Network INTERFACE_INCLUDE_DIRECTORIES)
target_include_directories(aoi_services PUBLIC ${_qtc_includes} ${_qtg_includes} ${_qtn_includes})
target_include_directories(aoi_services PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# Recipe.cpp lives in this static lib, so the define has to be set here (a define on
# aoi_app would never reach it). Recipe::recipesWriteDir() writes recipes into the
# source data/recipes directory when it exists.
target_compile_definitions(aoi_services PRIVATE AOI_DATA_SOURCE_DIR="${CMAKE_SOURCE_DIR}/data")

if(AOI_MOCK_MODE)
  message(STATUS "MotionService MOCK MODE")
  target_compile_definitions(aoi_services PUBLIC AOI_MOCK_MODE=1)
endif()

if(AOI_WITH_ADLINK)
  if(NOT DEFINED AOI_ADLINK_ROOT OR AOI_ADLINK_ROOT STREQUAL "")
    set(AOI_ADLINK_ROOT "$ENV{ADLINK_ROOT}")
  endif()
  if(NOT AOI_ADLINK_ROOT)
    message(FATAL_ERROR
      "AOI_WITH_ADLINK=ON requires ADLINK SDK root.")
  endif()
  target_compile_definitions(aoi_services PUBLIC AOI_WITH_ADLINK=1)
  target_include_directories(aoi_services PRIVATE "${AOI_ADLINK_ROOT}/ADLINK/APS Library/Include")
  target_link_directories(aoi_services PUBLIC "${AOI_ADLINK_ROOT}/ADLINK/APS Library_x64")
  target_link_libraries(aoi_services PUBLIC APS168x64)
  message(STATUS "ADLINK SDK at: ${AOI_ADLINK_ROOT}")
endif()
