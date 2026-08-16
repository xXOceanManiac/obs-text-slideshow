function(require_contains value expected description)
  string(FIND "${value}" "${expected}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "README contract violation: ${description}")
  endif()
endfunction()

function(require_absent value unexpected description)
  string(FIND "${value}" "${unexpected}" position)
  if(NOT position EQUAL -1)
    message(FATAL_ERROR "README contract violation: ${description}")
  endif()
endfunction()

file(READ "${PROJECT_SOURCE_DIR}/README.md" readme)

foreach(
  heading
  IN ITEMS
    "## Installation"
    "## Add the source in OBS"
    "## How the text-file workflow works"
    "## Directive reference"
    "## Content formatting"
    "## Complete mixed example"
    "## Legacy background"
    "## Troubleshooting"
    "## Build and compatibility status"
)
  require_contains("${readme}" "${heading}" "missing required section ${heading}")
endforeach()

foreach(directive IN ITEMS speaker quote hymn clear)
  require_contains(
    "${readme}"
    "@preset ${directive}"
    "missing directive documentation for ${directive}"
  )
endforeach()

foreach(
  contract
  IN ITEMS
    "OBS Studio 32.2.1 or later"
    "Text Slide Show (Free Type 2)"
    "Text Slide Show (GDI+)"
    "DistroAV"
    "line break"
    "completely blank line"
    "stays active until another valid directive"
    "Braces are not part of these commands"
    "Enable background"
    "Background color"
    "Background opacity"
    "Windows x64 package and runtime verification are still pending"
    "Attempted to add Scene without specifying a canvas! Using default canvas instead."
)
  require_contains("${readme}" "${contract}" "missing usage contract: ${contract}")
endforeach()

file(READ "${PROJECT_SOURCE_DIR}/tests/fixtures/readme-mixed-example.txt" fixture)
string(STRIP "${fixture}" fixture)
require_contains(
  "${readme}"
  "${fixture}"
  "the copyable mixed example differs from the resolver-tested fixture"
)

foreach(
  forbidden
  IN ITEMS
    "/home/tatel"
    "build-audit"
    "bedroom"
    ".github/scripts/build-linux.sh"
    "sudo ./"
)
  require_absent("${readme}" "${forbidden}" "contains private or obsolete text: ${forbidden}")
endforeach()
