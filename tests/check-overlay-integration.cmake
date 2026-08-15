function(require_contains value expected description)
  string(FIND "${value}" "${expected}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "Overlay contract violation: ${description}")
  endif()
endfunction()

function(require_absent value unexpected description)
  string(FIND "${value}" "${unexpected}" position)
  if(NOT position EQUAL -1)
    message(FATAL_ERROR "Overlay contract violation: ${description}")
  endif()
endfunction()

file(READ "${PROJECT_SOURCE_DIR}/src/obs-text-slideshow.cpp" slideshow)
file(READ "${PROJECT_SOURCE_DIR}/src/obs-text-freetype2-slideshow.cpp" freetype)
file(READ "${PROJECT_SOURCE_DIR}/src/obs-text-gdiplus-slideshow.cpp" gdiplus)
file(READ "${PROJECT_SOURCE_DIR}/src/overlay-render.cpp" renderer)

require_contains(
  "${slideshow}"
  "overlay_set_default_preset(settings);"
  "new and setting-less sources are not explicitly defaulted to legacy"
)
require_contains(
  "${slideshow}"
  "obs_properties_add_list(props, S_OVERLAY_PRESET"
  "the shared source properties do not expose the preset"
)
require_contains(
  "${slideshow}"
  "modern_canvas_changed(text_ss)"
  "modern sources do not react to base-canvas changes"
)
require_contains(
  "${slideshow}"
  "overlay_render_banner(layout);"
  "the shared slideshow renderer does not draw the modern banner"
)

foreach(platform IN ITEMS freetype gdiplus)
  require_contains(
    "${${platform}}"
    "overlay_create_slide_source(file_path, text, text_ss_settings"
    "${platform} does not use shared modern slide composition"
  )
  require_contains(
    "${${platform}}"
    "overlay_preset_from_settings(text_ss_settings)"
    "${platform} does not preserve a separate legacy creation path"
  )
  require_absent(
    "${${platform}}"
    "overlay_calculate_layout("
    "${platform} duplicates shared layout calculations"
  )
endforeach()

require_contains(
  "${renderer}"
  "obs_source_get_canvas(owner_source)"
  "modern slide composition does not prefer the owning source canvas"
)
require_contains(
  "${renderer}"
  "obs_get_main_canvas()"
  "modern slide composition has no referenced main-canvas fallback"
)
require_contains(
  "${renderer}"
  "obs_canvas_scene_create(canvas, nullptr)"
  "modern slides are not created with the OBS 32 canvas-aware API"
)
require_contains(
  "${renderer}"
  "obs_canvas_scene_remove(scene)"
  "internal modern scenes are not detached from their owning canvas"
)
require_contains(
  "${renderer}"
  "obs_canvas_release(canvas)"
  "modern scene creation does not release its strong canvas reference"
)
require_absent(
  "${renderer}"
  "obs_scene_create_private("
  "modern scenes still use the canvas-less constructor"
)
require_contains(
  "${renderer}"
  "obs_get_base_effect(OBS_EFFECT_SOLID)"
  "banner rendering does not use the cross-platform libobs graphics effect"
)
