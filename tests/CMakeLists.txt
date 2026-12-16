find_package(Qt6 REQUIRED COMPONENTS Core Widgets)

include_directories(${CMAKE_SOURCE_DIR}/app/services)

add_executable(aoi_tests test_filecamera.cpp)
target_link_libraries(aoi_tests PRIVATE aoi_core)

add_test(
  NAME file_camera
  COMMAND aoi_tests "${CMAKE_SOURCE_DIR}/data/samples"
)

add_executable(test_productdata test_productdata.cpp)
target_link_libraries(test_productdata PRIVATE aoi_services)
add_test(NAME productdata COMMAND test_productdata)

add_executable(test_oeecounter test_oeecounter.cpp)
target_link_libraries(test_oeecounter PRIVATE aoi_services)
add_test(NAME oeecounter COMMAND test_oeecounter)

add_executable(test_applogger test_applogger.cpp)
target_link_libraries(test_applogger PRIVATE aoi_services)
add_test(NAME applogger COMMAND test_applogger)

add_executable(test_recipe test_recipe.cpp)
target_link_libraries(test_recipe PRIVATE aoi_services)
add_test(
  NAME test_recipe
  COMMAND test_recipe "${CMAKE_SOURCE_DIR}/data/recipes"
  # Keep the working dir inside the build tree so Recipe::recipesDir() cannot find a
  # stray data/recipes and mirror the test recipes into the source tree.
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

add_executable(test_inspectionrunner test_inspectionrunner.cpp)
target_link_libraries(test_inspectionrunner PRIVATE aoi_services)
add_test(NAME inspectionrunner COMMAND test_inspectionrunner)

# Toast lives in the UI layer and needs a QApplication + a widget host, so this
# test runs on the offscreen platform.
add_executable(test_toast
    test_toast.cpp
    ${CMAKE_SOURCE_DIR}/app/ui/widgets/Toast.cpp)
set_target_properties(test_toast PROPERTIES AUTOMOC ON)
target_include_directories(test_toast PRIVATE ${CMAKE_SOURCE_DIR}/app/ui/widgets)
target_link_libraries(test_toast PRIVATE Qt6::Widgets)
add_test(NAME test_toast COMMAND test_toast)
set_tests_properties(test_toast PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(verify_hikcamera
    verify_hikcamera_compiles.cpp
    ${CMAKE_SOURCE_DIR}/hal/src/HikCamera.cpp
    mock/MockMvCamera.cpp)
target_include_directories(verify_hikcamera PRIVATE
    ${CMAKE_SOURCE_DIR}/hal/include
    ${CMAKE_SOURCE_DIR}/core/include
    ${CMAKE_SOURCE_DIR}/tests/mock)
target_compile_definitions(verify_hikcamera PRIVATE AOI_WITH_HIKROBOT=1)
target_link_libraries(verify_hikcamera PRIVATE aoi_core)
add_test(NAME hikcamera_compiles COMMAND verify_hikcamera)

add_executable(verify_hikcamera_integration
    verify_hikcamera_integration.cpp
    ${CMAKE_SOURCE_DIR}/hal/src/HikCamera.cpp
    mock/MockMvCamera.cpp)
target_include_directories(verify_hikcamera_integration PRIVATE
    ${CMAKE_SOURCE_DIR}/hal/include
    ${CMAKE_SOURCE_DIR}/core/include
    ${CMAKE_SOURCE_DIR}/tests/mock)
target_compile_definitions(verify_hikcamera_integration PRIVATE AOI_WITH_HIKROBOT=1)
target_link_libraries(verify_hikcamera_integration PRIVATE aoi_core)
add_test(NAME hikcamera_integration COMMAND verify_hikcamera_integration)
