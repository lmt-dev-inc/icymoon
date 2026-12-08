im3e_add_unit_tests_executable(
  TARGET
    test_im3e_anari
  SOURCES
    mock_camera.cpp
    mock_camera.h
    test_camera.cpp
    test_map_camera_controller.cpp
    test_perspective_projection.cpp
    test_view_transform.cpp
)

# The tests use the private classes of im3e_anari
target_include_directories(test_im3e_anari
  PRIVATE
    ../../src
)

target_link_libraries(test_im3e_anari
  PRIVATE
    im3e_anari
    im3e_test_utils
)
