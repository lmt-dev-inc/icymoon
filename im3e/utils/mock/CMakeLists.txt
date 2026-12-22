im3e_add_mock_library(
  TARGET mock_im3e_utils
  MOCKED im3e_utils
  SOURCES
    include/im3e/utils/mock_logger.h
    include/im3e/utils/mock_stats.h
    src/mock_logger.cpp
    src/mock_stats.cpp
)

target_link_libraries(mock_im3e_utils
  PUBLIC
    im3e_test_utils
)
