if(NOT WIN32)
  message(FATAL_ERROR "Windows runtime dependency deployment was invoked on a non-Windows host")
endif()

foreach(required_variable IN ITEMS EXECUTABLE DESTINATION SEARCH_DIRECTORIES_JOINED)
  if(NOT DEFINED ${required_variable} OR "${${required_variable}}" STREQUAL "")
    message(FATAL_ERROR "Missing required variable: ${required_variable}")
  endif()
endforeach()

string(REPLACE "|" ";" search_directories "${SEARCH_DIRECTORIES_JOINED}")
list(FILTER search_directories EXCLUDE REGEX "^$")

file(
  GET_RUNTIME_DEPENDENCIES
  EXECUTABLES "${EXECUTABLE}"
  DIRECTORIES ${search_directories}
  RESOLVED_DEPENDENCIES_VAR resolved_dependencies
  UNRESOLVED_DEPENDENCIES_VAR unresolved_dependencies
  CONFLICTING_DEPENDENCIES_PREFIX conflicting_dependencies
  PRE_EXCLUDE_REGEXES "^[Aa][Pp][Ii]-[Mm][Ss]-[Ww][Ii][Nn]-.*\\.dll$"
                        "^[Ee][Xx][Tt]-[Mm][Ss]-.*\\.dll$"
                        "^[Hh][Vv][Ss][Ii][Ff][Ii][Ll][Ee][Tt][Rr][Uu][Ss][Tt]\\.dll$"
                        "^[Ww][Pp][Aa][Xx][Hh][Oo][Ll][Dd][Ee][Rr]\\.dll$"
  POST_EXCLUDE_REGEXES
    ".*[\\\\/][Ww][Ii][Nn][Dd][Oo][Ww][Ss][\\\\/][Ss][Yy][Ss][Tt][Ee][Mm]32[\\\\/].*"
    ".*[\\\\/][Ww][Ii][Nn][Dd][Oo][Ww][Ss][\\\\/][Ss][Yy][Ss][Ww][Oo][Ww]64[\\\\/].*"
)

message(STATUS "Resolved application runtime DLLs: ${resolved_dependencies}")

if(conflicting_dependencies_FILENAMES)
  message(
    FATAL_ERROR
    "Conflicting runtime DLLs for ${EXECUTABLE}: ${conflicting_dependencies_FILENAMES}"
  )
endif()

if(unresolved_dependencies)
  message(FATAL_ERROR "Unresolved runtime DLLs for ${EXECUTABLE}: ${unresolved_dependencies}")
endif()

foreach(runtime_dependency IN LISTS resolved_dependencies)
  execute_process(
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${runtime_dependency}" "${DESTINATION}"
    COMMAND_ERROR_IS_FATAL ANY
  )
endforeach()

list(LENGTH resolved_dependencies runtime_dependency_count)
message(STATUS "Deployed ${runtime_dependency_count} runtime DLLs beside ${EXECUTABLE}")
