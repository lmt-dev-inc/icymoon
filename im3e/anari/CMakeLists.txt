add_library(im3e_anari STATIC
    anari.h
    src/anari_device.cpp
    src/anari_device.h
    src/anari_engine.cpp
    src/anari_extension_utility.cpp
    src/anari_frame_pipeline.cpp
    src/anari_frame_pipeline.h
    src/anari_height_field_tile.cpp
    src/anari_height_field_tile.h
    src/anari_height_field.cpp
    src/anari_height_field.h
    src/anari_instance_set.cpp
    src/anari_instance_set.h
    src/anari_map_camera.cpp
    src/anari_map_camera.h
    src/anari_plane.cpp
    src/anari_plane.h
    src/anari_renderer.cpp
    src/anari_renderer.h
    src/anari_utils.h
    src/anari_world.cpp
    src/anari_world.h
    src/camera.cpp
    src/camera.h
    src/map_camera_controller.cpp
    src/map_camera_controller.h
    src/perspective_projection.cpp
    src/perspective_projection.h
    src/view_transform.cpp
    src/view_transform.h
)

target_include_directories(im3e_anari
  PUBLIC
    ${IM3E_INCLUDE_DIR}
  PRIVATE
    .
    src
)

target_link_libraries(im3e_anari
  PUBLIC
    anari::anari_static
    im3e_api
    im3e_geo
    im3e_property
    im3e_utils
    im3e_vulkan
  PRIVATE
    fmt::fmt
)

im3e_copy_anari_devices(im3e_anari)

# Exception to the library folder rules (docs/development/code_standards.md): im3e/anari/ is a target folder in the
# previous layout, and also holds the tests of the camera classes moved here from im3e_scene. ANARI is frozen and will
# be deleted (docs/work_in_progress/vulkan_renderer_plan.md), so it isn't restructured.
add_subdirectory(test)