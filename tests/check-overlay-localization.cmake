file(GLOB locale_files "${PROJECT_SOURCE_DIR}/data/locale/*.ini")
list(LENGTH locale_files locale_count)
if(locale_count LESS 5)
  message(FATAL_ERROR "Expected at least five plugin locale files")
endif()

set(
  overlay_locale_keys
  "SlideShow.OverlayPreset="
  "SlideShow.OverlayPreset.Legacy="
  "SlideShow.OverlayPreset.HymnLyrics="
  "SlideShow.OverlayPreset.Speaker="
  "SlideShow.OverlayPreset.Quote="
  "SlideShow.HymnHelp="
)

foreach(locale_file IN LISTS locale_files)
  file(READ "${locale_file}" locale)
  foreach(key IN LISTS overlay_locale_keys)
    string(FIND "${locale}" "${key}" position)
    if(position EQUAL -1)
      message(FATAL_ERROR "${locale_file} is missing localized key ${key}")
    endif()
  endforeach()
endforeach()
