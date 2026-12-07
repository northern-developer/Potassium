# CITATION.cff names the version being built (cmake -P), so a release can't
# ship with the previous release's citation. Expects FILE and VERSION.

cmake_minimum_required(VERSION 3.24)  # a -P script sets its own policies

if(NOT EXISTS "${FILE}")
    message(FATAL_ERROR "${FILE} is missing")
endif()
file(STRINGS "${FILE}" version_line REGEX "^version: ")
if(NOT version_line STREQUAL "version: \"${VERSION}\"")
    message(FATAL_ERROR "${FILE} has '${version_line}', not 'version: \"${VERSION}\"'")
endif()
