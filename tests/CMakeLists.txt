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

if(WIN32)
  # Imported OBS targets model obs.dll and w32-pthreads.dll, but libobs's
  # private FFmpeg DLLs are intentionally absent from its exported link
  # interface. Copy the modeled DLLs first, then discover the exact private
  # runtime closure from the dependency prefixes used by this configuration.
  add_custom_command(
    TARGET obs-text-slideshow-tests
    POST_BUILD
    COMMAND
      "${CMAKE_COMMAND}" -E copy_if_different $<TARGET_RUNTIME_DLLS:obs-text-slideshow-tests>
      $<TARGET_FILE_DIR:obs-text-slideshow-tests>
    COMMAND_EXPAND_LISTS
    COMMENT "Copy modeled runtime DLLs for obs-text-slideshow-tests"
    VERBATIM
  )

  set(test_runtime_search_directories "$<TARGET_FILE_DIR:OBS::libobs>")
  foreach(prefix IN LISTS CMAKE_PREFIX_PATH)
    list(APPEND test_runtime_search_directories "${prefix}/bin" "${prefix}/bin/64bit")
  endforeach()
  list(REMOVE_DUPLICATES test_runtime_search_directories)
  list(JOIN test_runtime_search_directories "|" test_runtime_search_directories_joined)

  add_custom_command(
    TARGET obs-text-slideshow-tests
    POST_BUILD
    COMMAND
      "${CMAKE_COMMAND}" "-DEXECUTABLE=$<TARGET_FILE:obs-text-slideshow-tests>"
      "-DDESTINATION=$<TARGET_FILE_DIR:obs-text-slideshow-tests>"
      "-DSEARCH_DIRECTORIES_JOINED=${test_runtime_search_directories_joined}" -P
      "${CMAKE_CURRENT_SOURCE_DIR}/copy-windows-runtime-dependencies.cmake"
    COMMENT "Resolve private runtime DLLs for obs-text-slideshow-tests"
    VERBATIM
  )
endif()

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
