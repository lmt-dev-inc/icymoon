im3e_add_integration_tests_executable(
  TARGET
    integration_im3e_render_vulkan
  SOURCES
    integration_vulkan_frame_pipeline.cpp
    integration_vulkan_plane_renderer.cpp
)

target_include_directories(integration_im3e_render_vulkan
  PRIVATE
    ../../lib/src
)

target_link_libraries(integration_im3e_render_vulkan
  PRIVATE
    im3e_render_vulkan
    im3e_test_utils
)
