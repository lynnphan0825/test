find_package(Qt6 REQUIRED COMPONENTS Core)

set(CMAKE_AUTOMOC ON)

set(AOI_SERVICES_SRC
  AppLogger.cpp
  OeeCounter.cpp
  ModeManager.cpp
  ProductData.cpp
  InspectionRunner.cpp
  MotionService.cpp
)

if(AOI_MOCK_MODE)
    message(STATUS "MotionService MOCK MODE")
endif()
add_library(aoi_services STATIC ${AOI_SERVICES_SRC})
target_link_libraries(aoi_services PUBLIC aoi_core Qt6::Core)
target_include_directories(aoi_services PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

if(AOI_MOCK_MODE)
  target_compile_definitions(aoi_services PUBLIC AOI_MOCK_MODE=1)
endif()

if(AOI_MOCK_MODE)
    message(STATUS "MotionService MOCK MODE")
endif()
if(AOI_WITH_ADLINK)
  if(NOT DEFINED AOI_ADLINK_ROOT OR AOI_ADLINK_ROOT STREQUAL "")
    set(AOI_ADLINK_ROOT "$ENV{ADLINK_ROOT}")
  endif()
  if(NOT AOI_ADLINK_ROOT)
    message(FATAL_ERROR
      "AOI_WITH_ADLINK=ON requires ADLINK SDK root.\n"
      "Configure with: -DAOI_ADLINK_ROOT=\"D:/Users/LYNN_PHAN/Desktop/AOI/ADLINK_sdk\"\n"
      "Verify APS168.h, APS168x64.lib, APS168x64.dll exist.")
  endif()
  target_compile_definitions(aoi_services PUBLIC AOI_WITH_ADLINK=1)
  target_include_directories(aoi_services PRIVATE "${AOI_ADLINK_ROOT}/ADLINK/APS Library/Include")
  target_link_directories(aoi_services PUBLIC "${AOI_ADLINK_ROOT}/ADLINK/APS Library_x64")
  target_link_libraries(aoi_services PUBLIC APS168x64)
  message(STATUS "ADLINK SDK at: ${AOI_ADLINK_ROOT}")
endif()
