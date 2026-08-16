cmake_minimum_required(VERSION 3.28...3.30)

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/common/bootstrap.cmake" NO_POLICY_SCOPE)

project(${_name} VERSION ${_version} LANGUAGES C CXX)

include(CTest)

option(ENABLE_FRONTEND_API "Use obs-frontend-api for UI functionality" ON)
option(ENABLE_QT "Use Qt functionality" ON)

include(compilerconfig)
include(defaults)
include(helpers)

add_library(${CMAKE_PROJECT_NAME} MODULE)

find_package(libobs REQUIRED)
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE OBS::libobs)

if(ENABLE_FRONTEND_API)
  find_package(obs-frontend-api REQUIRED)
  target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE OBS::obs-frontend-api)
endif()

if(ENABLE_QT)
  find_package(Qt6 REQUIRED COMPONENTS Core Widgets)
  target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE Qt6::Core Qt6::Widgets)
  set_target_properties(${CMAKE_PROJECT_NAME} PROPERTIES AUTOMOC ON AUTOUIC ON AUTORCC ON)
endif()

configure_file(src/plugin-macros.h.in plugin-macros.generated.h @ONLY)

target_sources(
  ${CMAKE_PROJECT_NAME}
  PRIVATE
    src/files.cpp
    src/files.h
    src/obs-text-freetype2-slideshow.cpp
    src/obs-text-slideshow.cpp
    src/obs-text-slideshow.h
    src/obs-text-slideshow-dock.cpp
    src/obs-text-slideshow-dock.h
    src/obs-text-slideshow-dock.ui
    src/overlay-cue.cpp
    src/overlay-cue.h
    src/overlay-preset.cpp
    src/overlay-preset.h
    src/overlay-render.cpp
    src/overlay-render.h
    src/plugin-main.cpp
    src/slideshow-state.cpp
    src/slideshow-state.h
    src/utils.cpp
    src/utils.h
    "${CMAKE_CURRENT_BINARY_DIR}/plugin-macros.generated.h"
)

if(OS_WINDOWS)
  target_sources(${CMAKE_PROJECT_NAME} PRIVATE src/obs-text-gdiplus-slideshow.cpp)
endif()

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

set_target_properties_plugin(${CMAKE_PROJECT_NAME} PROPERTIES OUTPUT_NAME ${_name})

if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
