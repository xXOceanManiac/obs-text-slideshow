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
file(READ "${PROJECT_SOURCE_DIR}/src/overlay-preset.h" preset_header)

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
  "OBS 32.2 has no public canvas-aware private scene constructor"
  "the startup-safety rationale for private scene creation is missing"
)
require_contains(
  "${renderer}"
  "obs_scene_create_private(nullptr)"
  "modern slides are not composed with the startup-safe private scene API"
)
require_absent(
  "${renderer}"
  "obs_canvas_scene_create(canvas, nullptr)"
  "modern scene creation republishes a scene during source loading"
)
require_absent(
  "${renderer}"
  "obs_canvas_scene_remove(scene)"
  "modern scene creation performs unsafe reentrant canvas removal"
)
require_absent(
  "${renderer}"
  "obs_source_get_canvas(owner_source)"
  "modern scene creation still enters the canvas publication lifecycle"
)
require_contains(
  "${renderer}"
  "obs_sceneitem_set_bounds_type(scene_item, OBS_BOUNDS_NONE);"
  "modern text children do not explicitly disable scene-item scaling"
)
require_absent(
  "${renderer}"
  "OBS_BOUNDS_MAX_ONLY"
  "modern Quote or Speaker text can still be shrunk by a second bounds pass"
)
require_absent(
  "${renderer}"
  "obs_sceneitem_set_bounds(scene_item"
  "modern text children still receive scaling bounds"
)
require_contains(
  "${renderer}"
  "obs_get_base_effect(OBS_EFFECT_SOLID)"
  "banner rendering does not use the cross-platform libobs graphics effect"
)
require_contains(
  "${renderer}"
  "gs_effect_get_technique(solid, \"SolidColored\")"
  "the beveled fade does not use continuous per-vertex alpha"
)
require_absent(
  "${renderer}"
  "LOWER_THIRD_FACETS"
  "the removed lower-third facet renderer returned"
)
require_contains(
  "${freetype}"
  "obs_data_set_bool(settings, S_WORD_WRAP, false);"
  "FreeType modern children are allowed to wrap shared-model lines"
)
require_contains(
  "${freetype}"
  "obs_data_set_int(settings, S_CUSTOM_WIDTH, 0);"
  "FreeType modern children receive a native wrapping extent"
)
require_contains(
  "${gdiplus}"
  "obs_data_set_bool(settings, S_EXTENTS, false);"
  "GDI+ modern children enable native extents"
)
require_contains(
  "${gdiplus}"
  "obs_data_set_bool(settings, S_EXTENTS_WRAP, false);"
  "GDI+ modern children are allowed to wrap shared-model lines"
)
require_contains(
  "${gdiplus}"
  "obs_data_set_int(settings, S_EXTENTS_CX, 0);"
  "GDI+ modern children receive a horizontal native extent"
)
require_contains(
  "${gdiplus}"
  "obs_data_set_int(settings, S_EXTENTS_CY, 0);"
  "GDI+ modern children receive a vertical native extent"
)

foreach(font_contract IN ITEMS
    "Noto Sans"
    "DejaVu Sans"
    "Segoe UI"
    "Arial")
  require_contains(
    "${preset_header}"
    "${font_contract}"
    "the modern native sans-serif system omits ${font_contract}"
  )
endforeach()

require_contains(
  "${freetype}"
  "obs_data_set_string(font, S_FACE, modern_font_face());"
  "FreeType modern children do not request the platform sans-serif face"
)
require_contains(
  "${gdiplus}"
  "obs_data_set_string(font, \"face\", modern_font_face());"
  "GDI+ modern children do not request Segoe UI"
)
foreach(platform IN ITEMS freetype gdiplus)
  require_contains(
    "${${platform}}"
    "QFontDatabase::hasFamily"
    "${platform} does not test native font-family availability"
  )
endforeach()
require_contains(
  "${freetype}"
  "overlay_style::LINUX_FONT_FALLBACK"
  "FreeType does not explicitly select the Linux fallback"
)
require_contains(
  "${gdiplus}"
  "overlay_style::WINDOWS_FONT_FALLBACK"
  "GDI+ does not explicitly select the Windows fallback"
)
foreach(platform IN ITEMS freetype gdiplus)
  require_contains(
    "${${platform}}"
    "return \"Medium\";"
    "${platform} does not request Medium where available"
  )
  require_contains(
    "${${platform}}"
    "return \"Semibold\";"
    "${platform} does not request Semibold where available"
  )
  require_contains(
    "${${platform}}"
    "OBS_FONT_BOLD"
    "${platform} does not provide the documented bold fallback"
  )
  require_contains(
    "${${platform}}"
    "obs_data_set_bool(settings, S_OUTLINE, false);"
    "${platform} modern children do not explicitly disable outline"
  )
  require_contains(
    "${${platform}}"
    "obs_data_set_bool(settings, S_DROP_SHADOW, false);"
    "${platform} modern children do not explicitly disable shadow"
  )
endforeach()
require_contains(
  "${freetype}"
  "obs_data_set_int(settings, S_COLOR_1, 0xFFFFFFFF);"
  "FreeType modern children do not explicitly request white text"
)
require_contains(
  "${freetype}"
  "obs_data_set_int(settings, S_COLOR_2, 0xFFFFFFFF);"
  "FreeType modern gradients can inherit a non-white second color"
)
require_contains(
  "${gdiplus}"
  "obs_data_set_uint32(settings, S_COLOR, 0xFFFFFF);"
  "GDI+ modern children do not explicitly request white text"
)
require_contains(
  "${gdiplus}"
  "obs_data_set_uint32(settings, S_OUTLINE_OPACITY, 0);"
  "GDI+ modern children retain inherited outline opacity"
)
require_contains(
  "${gdiplus}"
  "obs_data_set_uint32(settings, S_OUTLINE_SIZE, 0);"
  "GDI+ modern children retain inherited outline size"
)
require_absent(
  "${freetype}"
  "MODERN_SERIF_FACE"
  "FreeType modern children still use the old serif family"
)
require_absent(
  "${gdiplus}"
  "\"Georgia\""
  "GDI+ modern children still use the old serif family"
)

require_contains(
  "${freetype}"
  "obs_data_set_obj(settings, S_FONT, curr_font);"
  "FreeType legacy children no longer preserve the saved font object"
)
require_contains(
  "${gdiplus}"
  "obs_data_set_obj(settings, S_FONT, curr_font);"
  "GDI+ legacy children no longer preserve the saved font object"
)
