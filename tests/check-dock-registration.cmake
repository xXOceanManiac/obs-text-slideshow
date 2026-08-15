function(require_contains value expected description)
  string(FIND "${value}" "${expected}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "Dock contract violation: ${description}")
  endif()
endfunction()

function(require_absent value unexpected description)
  string(FIND "${value}" "${unexpected}" position)
  if(NOT position EQUAL -1)
    message(FATAL_ERROR "Dock contract violation: ${description}")
  endif()
endfunction()

file(READ "${PROJECT_SOURCE_DIR}/src/plugin-main.cpp" plugin_main)
file(READ "${PROJECT_SOURCE_DIR}/src/obs-text-slideshow-dock.h" dock_header)
file(READ "${PROJECT_SOURCE_DIR}/src/obs-text-slideshow-dock.cpp" dock_source)
file(READ "${PROJECT_SOURCE_DIR}/src/obs-text-slideshow-dock.ui" dock_ui)

require_contains(
  "${plugin_main}"
  "static constexpr char TEXT_SLIDESHOW_DOCK_ID[] = \"obs-text-slideshow\";"
  "the stable dock ID changed"
)
require_contains(
  "${plugin_main}"
  "static constexpr char TEXT_SLIDESHOW_DOCK_TITLE[] = \"OBS Text Slide Show\";"
  "the user-facing dock title changed"
)
require_contains(
  "${plugin_main}"
  "obs_frontend_add_dock_by_id("
  "the standard OBS dock API is not used"
)
require_contains(
  "${plugin_main}"
  "obs_frontend_remove_dock(TEXT_SLIDESHOW_DOCK_ID);"
  "unload does not remove the stable dock ID"
)
require_contains(
  "${plugin_main}"
  "if (!dock_added) {\n\t\tdelete dock;"
  "registration failure does not reclaim the unowned widget"
)
require_absent(
  "${plugin_main}"
  "obs_frontend_add_custom_qdock"
  "the no-toggle custom dock API is still used"
)
require_absent(
  "${plugin_main}"
  "delete text_slideshow_dock"
  "plugin unload can double-delete OBS-owned dock content"
)

require_contains(
  "${dock_header}"
  "class TextSlideshowDock : public QWidget"
  "dock content is not a QWidget"
)
require_absent(
  "${dock_header}"
  "QDockWidget"
  "dock content still subclasses QDockWidget"
)
require_contains(
  "${dock_source}"
  ": QWidget(parent), ui(new Ui::TextSlideshowDock)"
  "dock content does not initialize QWidget"
)
require_absent(
  "${dock_source}"
  "\thide();"
  "content is explicitly hidden independently of its OBS wrapper"
)
require_contains(
  "${dock_source}"
  "QPointer<TextSlideshowDock> guarded_dock(dock);"
  "queued source callbacks do not guard dock lifetime"
)
require_contains(
  "${dock_source}"
  "Qt::QueuedConnection"
  "source callbacks are not marshalled to the dock's Qt thread"
)
require_contains(
  "${dock_source}"
  "obs_frontend_remove_event_callback(OBSFrontendEventWrapper, this);"
  "dock destruction does not remove the frontend callback"
)
require_contains(
  "${dock_source}"
  "signal_handler_disconnect(obs_handler, signal, callback, this);"
  "dock destruction does not remove global source callbacks"
)
require_contains(
  "${dock_ui}"
  "<widget class=\"QWidget\" name=\"OBS Text Slide Show Dock\">"
  "the UI root is not QWidget content"
)
require_absent(
  "${dock_ui}"
  "QDockWidget"
  "the UI still defines a nested QDockWidget"
)
foreach(control IN ITEMS previewSourceBox previewTextList programSourceBox programTextList)
  require_contains("${dock_ui}" "name=\"${control}\"" "the ${control} slideshow control is missing")
endforeach()

string(FIND "${plugin_main}" "obs_frontend_add_dock_by_id(" registration_position)
string(FIND "${plugin_main}" "\tload_text_freetype2_slideshow();" source_registration_position)
if(registration_position GREATER source_registration_position)
  message(FATAL_ERROR "Dock contract violation: source registration precedes fallible dock registration")
endif()
