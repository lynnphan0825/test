option(AOI_BUILD_APP "Build the Qt frontend" ON)

set(CMAKE_AUTOMOC ON)

if(NOT CMAKE_PREFIX_PATH)
  file(GLOB _qt_versions "C:/Qt/6.*")
  list(SORT _qt_versions)
  list(REVERSE _qt_versions)
  foreach(_v IN LISTS _qt_versions)
    if(EXISTS "${_v}/msvc2022_64/lib/cmake/Qt6/Qt6Config.cmake")
      set(CMAKE_PREFIX_PATH "${_v}/msvc2022_64")
      break()
    endif()
  endforeach()
endif()

find_package(Qt6 REQUIRED COMPONENTS Widgets Concurrent Network)
message(STATUS "Qt6 found at: ${Qt6_DIR}")

add_subdirectory(services)

qt_add_executable(aoi_app
  main.cpp
  ui/MainWindow.cpp
  ui/FrameView.cpp
  ui/InfoPanel.cpp
  ui/MainPage.cpp
  ui/DiagnosticsPage.cpp
  ui/SettingsPage.cpp
  ui/BoundedPage.cpp
  services/FrameThread.cpp
  services/LanguageManager.cpp
  ui/MotionPage.cpp
  ui/LoginDialog.cpp
  ui/LoginImagePanel.cpp
  ui/FloatingLabelLineEdit.cpp
  ui/widgets/Toast.cpp
  auth/SessionManager.cpp
  auth/AuthService.cpp
)

target_include_directories(aoi_app PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/ui
  ${CMAKE_CURRENT_SOURCE_DIR}/services
  ${CMAKE_CURRENT_SOURCE_DIR}/auth
)

target_link_libraries(aoi_app PRIVATE aoi_core aoi_services Qt6::Widgets Qt6::Concurrent Qt6::Network d3d11 dxgi dxguid d3d12)


if(MSVC)
  target_link_directories(aoi_app PUBLIC
    C:/Program Files (x86)/Windows Kits/10/lib/10.0.26100.0/um/x64
    C:/Program Files (x86)/Windows Kits/10/lib/10.0.26100.0/ucrt/x64
    C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207/lib/x64
  )
endif()

if(TARGET aoi_hal)
  target_link_libraries(aoi_app PRIVATE aoi_hal)
endif()

target_compile_definitions(aoi_app PRIVATE
  AOI_I18N_DIR="${CMAKE_CURRENT_SOURCE_DIR}/i18n"
  AOI_DATA_SOURCE_DIR="${CMAKE_SOURCE_DIR}/data"
)

if(WIN32)
  get_target_property(_qmake_location Qt6::qmake IMPORTED_LOCATION)
  get_filename_component(_qt_bin_dir "${_qmake_location}" DIRECTORY)

  add_custom_command(TARGET aoi_app POST_BUILD
    COMMAND "${_qt_bin_dir}/windeployqt.exe"
    ARGS --no-translations "$<TARGET_FILE:aoi_app>"
    COMMENT "Deploying Qt runtime beside aoi_app.exe"
    VERBATIM)
endif()

add_custom_target(aoi_assets
  # Copies are done with copy_if_different / copy_directory_if_different and never
  # with `cmake -E rm -rf` first: the app may be running from this output directory
  # and hold theme.qss or a sample image open, so deleting the folder would fail
  # halfway and leave data/samples or data/recipes emptied. Never deleting also
  # means unchanged files are not rewritten at all.
  COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:aoi_app>/i18n"
  COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:aoi_app>/theme"
  COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/theme"
          "$<TARGET_FILE_DIR:aoi_app>/theme"
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          "${CMAKE_CURRENT_SOURCE_DIR}/i18n"
          "$<TARGET_FILE_DIR:aoi_app>/i18n"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/auth/users.json"
          "$<TARGET_FILE_DIR:aoi_app>/users.json"
  COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
          "${CMAKE_SOURCE_DIR}/images"
          "$<TARGET_FILE_DIR:aoi_app>/images"
  COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:aoi_app>/fonts"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/../assets/fonts/RobotoSlab-VariableFont_wght.ttf"
          "$<TARGET_FILE_DIR:aoi_app>/fonts/RobotoSlab-VariableFont_wght.ttf"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/../assets/fonts/Tektur-VariableFont_wdth,wght.ttf"
          "$<TARGET_FILE_DIR:aoi_app>/fonts/Tektur-VariableFont_wdth,wght.ttf"
  COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:aoi_app>/icons"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/../assets/icons/parrot_aoi.ico"
          "$<TARGET_FILE_DIR:aoi_app>/icons/parrot_aoi.ico"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/../assets/icons/parrot_aoi.png"
          "$<TARGET_FILE_DIR:aoi_app>/icons/parrot_aoi.png"
  COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
          "${CMAKE_SOURCE_DIR}/data/samples"
          "$<TARGET_FILE_DIR:aoi_app>/data/samples"
  COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
          "${CMAKE_SOURCE_DIR}/data/recipes"
          "$<TARGET_FILE_DIR:aoi_app>/data/recipes"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_SOURCE_DIR}/data/app_settings.json"
          "$<TARGET_FILE_DIR:aoi_app>/data/app_settings.json"
  COMMENT "Syncing theme/, i18n, users.json, images, fonts, icons, data/samples, data/recipes and data/app_settings.json to the output directory"
  VERBATIM)
add_dependencies(aoi_app aoi_assets)
