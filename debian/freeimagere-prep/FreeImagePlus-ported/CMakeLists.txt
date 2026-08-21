# DRAFT CMakeLists.txt for the ported FreeImagePlus wrapper.
# NOT wired into anything yet -- see ../NEXT_STEPS.md item 1 and
# ../PORTING_NOTES-FreeImagePlus.md.
#
# FreeImageRe's own CMake build has no equivalent of this at all (the
# Wrapper/ directory doesn't exist upstream any more). This file, and the
# source tree next to it, is this package porting the old FreeImage 3.18
# Wrapper/FreeImagePlus onto FreeImageRe's headers/library -- verified to
# compile, link and run correctly (2026-08-21), see NEXT_STEPS.md item 1.
#
# To wire this in for real: `add_subdirectory` this from the top-level
# CMakeLists.txt (patched in), after `add_subdirectory(Source)`.

project(FreeImagePlus)

file(GLOB freeimageplus_sources src/*.cpp)

add_library(FreeImagePlus SHARED ${freeimageplus_sources})

target_include_directories(FreeImagePlus
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE ${FREEIMAGE_INCLUDE_DIR}
)
target_link_libraries(FreeImagePlus PUBLIC FreeImage)
set_target_properties(FreeImagePlus PROPERTIES PUBLIC_HEADER "FreeImagePlus.h")

# TODO (NEXT_STEPS.md item 2): set OUTPUT_NAME/VERSION/SOVERSION here too,
# same as the FreeImage target -- see Source/CMakeLists.txt's own TODO.

install(TARGETS FreeImagePlus)
