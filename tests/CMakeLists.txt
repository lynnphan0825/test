add_executable(aoi_tests test_filecamera.cpp)
target_link_libraries(aoi_tests PRIVATE aoi_core)

add_test(
  NAME file_camera
  COMMAND aoi_tests "${CMAKE_SOURCE_DIR}/data/samples"
)
