add_executable(obs-text-slideshow-tests)

target_sources(
  obs-text-slideshow-tests
  PRIVATE
    test-main.cpp
    "${CMAKE_CURRENT_SOURCE_DIR}/../src/files.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../src/files.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/../src/overlay-cue.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../src/overlay-cue.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/../src/overlay-preset.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../src/overlay-preset.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/../src/slideshow-state.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../src/slideshow-state.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/../src/utils.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../src/utils.h"
)

target_include_directories(
  obs-text-slideshow-tests
  PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../src" "${CMAKE_BINARY_DIR}"
)
target_link_libraries(obs-text-slideshow-tests PRIVATE OBS::libobs)
target_compile_definitions(
  obs-text-slideshow-tests
  PRIVATE
    TEST_PROJECT_DIR="${CMAKE_SOURCE_DIR}"
    TEST_SCRATCH_DIR="${CMAKE_CURRENT_BINARY_DIR}/test-scratch"
)

add_test(NAME obs-text-slideshow-logic COMMAND obs-text-slideshow-tests)

add_test(
  NAME obs-text-slideshow-dock-contract
  COMMAND
    "${CMAKE_COMMAND}"
    -DPROJECT_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/..
    -P "${CMAKE_CURRENT_SOURCE_DIR}/check-dock-registration.cmake"
)

add_test(
  NAME obs-text-slideshow-overlay-localization
  COMMAND
    "${CMAKE_COMMAND}"
    -DPROJECT_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/..
    -P "${CMAKE_CURRENT_SOURCE_DIR}/check-overlay-localization.cmake"
)

add_test(
  NAME obs-text-slideshow-overlay-contract
  COMMAND
    "${CMAKE_COMMAND}"
    -DPROJECT_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/..
    -P "${CMAKE_CURRENT_SOURCE_DIR}/check-overlay-integration.cmake"
)

add_test(
  NAME obs-text-slideshow-readme-contract
  COMMAND
    "${CMAKE_COMMAND}"
    -DPROJECT_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/..
    -P "${CMAKE_CURRENT_SOURCE_DIR}/check-readme.cmake"
)
