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
  "SlideShow.LegacyBackground.Enable="
  "SlideShow.LegacyBackground.Color="
  "SlideShow.LegacyBackground.Opacity="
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

file(READ "${PROJECT_SOURCE_DIR}/data/locale/en-US.ini" english_locale)
string(
  FIND
  "${english_locale}"
  "SlideShow.HymnHelp=\"Hymn slides are designed for one or two visible lyric lines. Put additional lyrics in the next slide.\""
  hymn_help_position
)
if(hymn_help_position EQUAL -1)
  message(FATAL_ERROR "English Hymn help text does not match the operator contract")
endif()
