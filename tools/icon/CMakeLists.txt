# Draws the icon with AppleUIKit, for export.ps1. Not a part of snag, which uses no library.
cmake_minimum_required(VERSION 4.3)
project(snag-icon LANGUAGES C CXX)

set(APPLEUIKIT "C:/custom/code/AppleUIKit" CACHE PATH "AppleUIKit's checkout")
add_subdirectory("${APPLEUIKIT}" AppleUIKit EXCLUDE_FROM_ALL)

add_executable(composer IconComposer.cpp)
set_target_properties(composer PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(composer PRIVATE AppleUIKit::AppleUIKit)
target_link_options(composer PRIVATE LINKER:/SUBSYSTEM:WINDOWS LINKER:/ENTRY:mainCRTStartup)
