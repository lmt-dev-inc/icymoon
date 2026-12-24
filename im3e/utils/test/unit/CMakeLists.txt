im3e_add_unit_tests_executable(
  TARGET
    test_im3e_utils
  SOURCES
    test_callback_registry.cpp
    test_color.cpp
    test_color_utils.cpp
    test_flags.cpp
    test_imgui_utils.cpp
    test_logger_tracker.cpp
    test_loggers.cpp
    test_math_utils.cpp
    test_path.cpp
    test_path_utils.cpp
    test_platform_utils.cpp
    test_ray.cpp
    test_stream_logger.cpp
    test_stream_logger_global_tracker.cpp
    test_throw_utils.cpp
    test_transform.cpp
    test_view_frustum.cpp
)

# The tests use the private StreamLogger.
target_include_directories(test_im3e_utils
  PRIVATE
    ../../lib/src
)

target_link_libraries(test_im3e_utils
  PRIVATE
    im3e_test_utils
    im3e_utils
)
