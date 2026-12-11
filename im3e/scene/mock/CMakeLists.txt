im3e_add_mock_library(
  TARGET mock_im3e_scene
  MOCKED im3e_scene
  SOURCES
    include/im3e/scene/mock_camera.h
    include/im3e/scene/mock_plane.h
    include/im3e/scene/mock_scene.h
    src/mock_camera.cpp
    src/mock_plane.cpp
    src/mock_scene.cpp
)
