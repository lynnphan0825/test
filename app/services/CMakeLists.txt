find_package(Qt6 REQUIRED COMPONENTS Core)

set(CMAKE_AUTOMOC ON)

set(AOI_SERVICES_SRC
  AppLogger.cpp
  OeeCounter.cpp
  ModeManager.cpp
  ProductData.cpp
  InspectionRunner.cpp
)

add_library(aoi_services STATIC ${AOI_SERVICES_SRC})
target_link_libraries(aoi_services PUBLIC aoi_core Qt6::Core)
target_include_directories(aoi_services PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
