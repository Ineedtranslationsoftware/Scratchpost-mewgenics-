cmake_minimum_required(VERSION 3.20)
project(scratchpost LANGUAGES CXX)

set(SCRATCHPOST_TARGET "steam12" CACHE STRING "Target Mewgenics build: game11 or steam12")
set_property(CACHE SCRATCHPOST_TARGET PROPERTY STRINGS game11 steam12)

if(NOT SCRATCHPOST_TARGET STREQUAL "game11" AND NOT SCRATCHPOST_TARGET STREQUAL "steam12")
    message(FATAL_ERROR "SCRATCHPOST_TARGET must be 'game11' or 'steam12' (got '${SCRATCHPOST_TARGET}')")
endif()

add_library(scratchpost SHARED
    "${CMAKE_CURRENT_SOURCE_DIR}/${SCRATCHPOST_TARGET}/class_gimmicks.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui/imgui.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui/imgui_draw.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui/imgui_tables.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui/imgui_widgets.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui/backends/imgui_impl_win32.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui/backends/imgui_impl_opengl3.cpp"
)

target_include_directories(scratchpost PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui"
)

target_compile_features(scratchpost PRIVATE cxx_std_17)

if(MSVC)
    set_property(TARGET scratchpost PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
    target_compile_options(scratchpost PRIVATE /O2 /GS- /GR- /EHs-c- /W3)
    target_link_options(scratchpost PRIVATE /SUBSYSTEM:WINDOWS)
endif()

target_link_libraries(scratchpost PRIVATE
    kernel32 user32 gdi32 ole32 windowscodecs uuid opengl32
)
