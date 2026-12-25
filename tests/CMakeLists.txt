find_package(Qt6 REQUIRED COMPONENTS Core Widgets Network Concurrent)

include_directories(${CMAKE_SOURCE_DIR}/app/services)

add_executable(aoi_tests test_filecamera.cpp)
target_link_libraries(aoi_tests PRIVATE aoi_core Qt6::Core Qt6::Network)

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

# Camera settings persisted from Settings -> Apply (JSON next to the exe).
add_executable(test_camera_settings test_camera_settings.cpp)
target_link_libraries(test_camera_settings PRIVATE aoi_services)
add_test(NAME camera_settings COMMAND test_camera_settings)

add_executable(test_applogger test_applogger.cpp)
target_link_libraries(test_applogger PRIVATE aoi_services)
add_test(NAME applogger COMMAND test_applogger)

# Recipe ROI coordinates follow the live frame size (centred crop translation).
add_executable(test_roiframe test_roiframe.cpp)
target_link_libraries(test_roiframe PRIVATE aoi_services)
add_test(NAME roiframe COMMAND test_roiframe)

add_executable(test_recipe test_recipe.cpp)
target_link_libraries(test_recipe PRIVATE aoi_services)
add_test(
  NAME test_recipe
  COMMAND test_recipe "${CMAKE_SOURCE_DIR}/data/recipes"
  # Keep the working dir inside the build tree so Recipe::recipesDir() cannot find a
  # stray data/recipes and mirror the test recipes into the source tree.
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

# Text rules are pure Qt Core logic, so this test needs no camera and no OCR.
add_executable(test_textrules
    test_textrules.cpp
    ${CMAKE_SOURCE_DIR}/app/services/TextRules.cpp)
target_link_libraries(test_textrules PRIVATE Qt6::Core)
add_test(NAME test_textrules COMMAND test_textrules)

# Rolling cycle-time window: header-only arithmetic, no Qt needed.
add_executable(test_cyclestats test_cyclestats.cpp)
target_include_directories(test_cyclestats PRIVATE ${CMAKE_SOURCE_DIR}/app/services)
add_test(NAME test_cyclestats COMMAND test_cyclestats)

add_executable(test_inspectionrunner test_inspectionrunner.cpp)
target_link_libraries(test_inspectionrunner PRIVATE aoi_services)
add_test(NAME inspectionrunner COMMAND test_inspectionrunner)

# Ink geometry rules are pure Qt Gui (QImage only): no camera, no OCR, no file IO.
add_executable(test_inkrules test_inkrules.cpp)
target_link_libraries(test_inkrules PRIVATE aoi_services)
add_test(NAME test_inkrules COMMAND test_inkrules)

# The template matcher loads its template from a file, so this one needs the Qt GUI
# platform plugin and runs on the offscreen platform like the toast test.
add_executable(test_templatematcher test_templatematcher.cpp)
target_link_libraries(test_templatematcher PRIVATE aoi_services)
add_test(NAME test_templatematcher COMMAND test_templatematcher)
set_tests_properties(test_templatematcher PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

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

# MES client test - standalone executable (test_mesclient.cpp has its own main()).
# Uses QTcpServer/QTcpSocket so it needs Qt6::Network; MesClient lives in
# aoi_services so link that, not just aoi_core.
add_executable(test_mesclient test_mesclient.cpp)
target_link_libraries(test_mesclient PRIVATE aoi_services Qt6::Core Qt6::Network)
add_test(NAME test_mesclient COMMAND test_mesclient)
set_tests_properties(test_mesclient PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# OCR preprocessing (gray -> polarity -> median -> line bands -> fit/pad) and
# the whitelist rules: pure QImage logic, no OCR engine needed.
add_executable(test_ocrpreprocess test_ocrpreprocess.cpp)
target_link_libraries(test_ocrpreprocess PRIVATE aoi_services)
add_test(NAME ocrpreprocess COMMAND test_ocrpreprocess)

# Tesseract TSV + hOCR parsing and token filtering: pure string logic.
add_executable(test_ocrparsing test_ocrparsing.cpp)
target_link_libraries(test_ocrparsing PRIVATE aoi_services)
add_test(NAME ocrparsing COMMAND test_ocrparsing)

# End-to-end OCR pipeline on the 4 bundled sample frames (ok + 3 NG). Needs
# tesseract.exe; when none is found the test prints SKIP and exits 0.
add_executable(test_ocrsamples test_ocrsamples.cpp)
target_link_libraries(test_ocrsamples PRIVATE aoi_services)
add_test(NAME ocrsamples COMMAND test_ocrsamples "${CMAKE_SOURCE_DIR}/data")
set_tests_properties(ocrsamples PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# Ink calibration CSV: header once, quoting/escaping, blank cells for unmeasured values.
add_executable(test_inkcalibration test_inkcalibration.cpp)
target_link_libraries(test_inkcalibration PRIVATE aoi_services)
add_test(NAME inkcalibration COMMAND test_inkcalibration)

# app_settings.json: capturingDelayMs default 400, clamp 0..5000, corrupt file ignored.
add_executable(test_appsettings test_appsettings.cpp)
target_link_libraries(test_appsettings PRIVATE aoi_services)
add_test(NAME appsettings COMMAND test_appsettings)
