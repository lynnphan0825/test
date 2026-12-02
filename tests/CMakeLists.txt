find_package(Qt6 REQUIRED COMPONENTS Core)

include_directories(${CMAKE_SOURCE_DIR}/app/services)

add_executable(aoi_tests test_filecamera.cpp)
target_link_libraries(aoi_tests PRIVATE aoi_core)

add_test(
  NAME file_camera
  COMMAND aoi_tests "${CMAKE_SOURCE_DIR}/data/samples"
)

# ProductData does not use Q_OBJECT, so the test links cleanly without MOC bindings.
# The other services (AppLogger, InspectionRunner, ModeManager, OeeCounter)
# use Q_OBJECT signals; testing them in isolation requires wiring the MOC-
# generated moc_*.cpp files into each test target. That works inside the
# main aoi_app target (via AUTOMOC in app/CMakeLists.txt) but not yet in
# the tests/ tree. Deferred; runtime behavior is covered by the deployed
# smoke test (AppLogger entries fan into DiagnosticsPage, OeeCounter
# updates InfoPanel, InspectionRunner drives the MainPage banner).
add_executable(test_productdata test_productdata.cpp
               ${CMAKE_SOURCE_DIR}/app/services/ProductData.cpp)
target_link_libraries(test_productdata PRIVATE aoi_core Qt6::Core)
add_test(NAME productdata COMMAND test_productdata)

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

# End-to-end HikCamera flow against the mock MVS SDK. Verifies the actual
# open() -> grab() -> close() sequence calls MVS in the right order and
# that the frame buffer round-trip works.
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
