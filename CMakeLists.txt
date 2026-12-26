cmake_minimum_required(VERSION 4.3)
project(snag VERSION 0.1.0 LANGUAGES CXX RC)

if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "snag builds with Clang; found ${CMAKE_CXX_COMPILER_ID}.")
endif()
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# One self-contained executable, and no runtime libraries to load at start.
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Wno-c23-extensions;-fno-exceptions;-fno-rtti>")
add_compile_definitions(UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _HAS_EXCEPTIONS=0)

add_library(snag-draw STATIC src/draw/Color.cpp src/draw/Painter.cpp src/draw/Sketch.cpp src/draw/View.cpp)
target_include_directories(snag-draw PUBLIC src)

# Every library here is loaded at each press of the key: measure with `dev.ps1 -Task startup` before adding one.
# ole32 and the Windows Runtime are only needed for a result, and the last two for `snag listen`, so they load then.
add_library(snag-platform STATIC src/platform/Output.cpp src/platform/Screen.cpp src/platform/Settings.cpp
    src/platform/TextLines.cpp src/platform/TextReader.cpp)
target_link_libraries(snag-platform PUBLIC snag-draw user32 gdi32 dwmapi ole32 windowscodecs runtimeobject shell32 advapi32
    delayimp)
target_link_options(snag-platform PUBLIC LINKER:/delayload:ole32.dll LINKER:/delayload:shell32.dll
    LINKER:/delayload:advapi32.dll LINKER:/delayload:api-ms-win-core-winrt-l1-1-0.dll
    LINKER:/delayload:api-ms-win-core-winrt-string-l1-1-0.dll)

add_library(snag-ui STATIC src/ui/ColorPicker.cpp src/ui/Drawing.cpp src/ui/Glass.cpp src/ui/Magnifier.cpp
    src/ui/Overlay.cpp src/ui/RegionInfo.cpp src/ui/Selection.cpp src/ui/Symbols.cpp src/ui/Text.cpp src/ui/Toolbar.cpp)
target_link_libraries(snag-ui PUBLIC snag-platform)

add_executable(snag WIN32 src/main.cpp src/modes/Color.cpp src/modes/Listen.cpp src/modes/Read.cpp src/modes/Shot.cpp src/modes/Zoom.cpp assets/snag.rc)
set_property(SOURCE assets/snag.rc PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/snag.ico")
target_link_libraries(snag PRIVATE snag-ui)
target_link_options(snag PRIVATE -municode)

add_executable(snag-tests EXCLUDE_FROM_ALL tests/DrawTest.cpp tests/OutputTest.cpp tests/ReadTest.cpp tests/SettingsTest.cpp
    tests/Test.cpp tests/UiTest.cpp)
target_link_libraries(snag-tests PRIVATE snag-ui)

add_executable(snag-picture EXCLUDE_FROM_ALL tools/readme/Toolbar.cpp)
target_link_libraries(snag-picture PRIVATE snag-ui)
target_link_options(snag-picture PRIVATE -municode)
