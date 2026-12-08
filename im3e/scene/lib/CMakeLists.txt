im3e_add_library(
  TARGET
    im3e_scene
  SOURCES
    include/im3e/scene/camera.h
    src/camera.cpp
)

target_link_libraries(im3e_scene
  PUBLIC
    glm::glm
    im3e_property
    im3e_utils
)
