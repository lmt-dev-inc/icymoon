im3e_add_unit_tests_executable(
  TARGET
    test_im3e_guis
  SOURCES
    test_imgui_theme.cpp
    test_map_camera_controls.cpp
)

target_include_directories(test_im3e_guis
  PRIVATE
    ../../src
)

target_link_libraries(test_im3e_guis
  PRIVATE
    imgui
    im3e_guis
    im3e_scene
    im3e_test_utils
    mock_im3e_scene
)
