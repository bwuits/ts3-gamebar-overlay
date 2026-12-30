cmake_minimum_required(VERSION 3.16)
project(ts3_gamebar_overlay VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(ts3_gamebar_overlay SHARED
    src/config.h
    src/plugin.h
    src/plugin.cpp
    src/overlay_win.h
    src/overlay_win.cpp
)

target_include_directories(ts3_gamebar_overlay PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

if(WIN32)
    target_compile_definitions(ts3_gamebar_overlay PRIVATE
        UNICODE
        _UNICODE
        WIN32_LEAN_AND_MEAN
        NOMINMAX
    )
    target_link_libraries(ts3_gamebar_overlay PRIVATE
        user32
        gdi32
        dwmapi
    )
    set_target_properties(ts3_gamebar_overlay PROPERTIES
        PREFIX ""
        OUTPUT_NAME "ts3_gamebar_overlay_win64"
    )
else()
    message(STATUS "Configuring non-Windows platform: Win32 overlay rendering is stubbed out.")
endif()

if(MSVC)
    target_compile_options(ts3_gamebar_overlay PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(ts3_gamebar_overlay PRIVATE -Wall -Wextra -Wpedantic)
endif()
