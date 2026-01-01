#*****************************************************************************
# Copyright (c) 2014-2025 OpenRCT2 developers
#
# For a complete list of all authors, please refer to contributors.md
# Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
#
# OpenRCT2 is licensed under the GNU General Public License version 3.
#*****************************************************************************

cmake_minimum_required(VERSION 3.9)

project(openrct2-libretro)

# OpenRCT2-UI source directory
set(OPENRCT2_UI_DIR ${CMAKE_SOURCE_DIR}/src/openrct2-ui)

# Libretro-specific sources
set(OPENRCT2_LIBRETRO_SOURCES
    LibretroCore.cpp
    LibretroUiContext.cpp
    LibretroUiContext.h
    LibretroDrawingEngine.cpp
    LibretroDrawingEngine.h
    LibretroAudioContext.cpp
    LibretroAudioContext.h
    LibretroAudioSource.cpp
    LibretroAudioSource.h
    LibretroVFS.cpp
    LibretroVFS.h
    input/InputManager.cpp
    input/InputManager.h
    UiStubs.cpp
    libretro.h
    KeyCodes.h
    SDL.h
    SDL_keycode.h
    SDL_clipboard.h
)

# OpenRCT2-UI sources needed for window management (exclude platform-specific and audio)
set(OPENRCT2_UI_SOURCES
    # Core UI
    ${OPENRCT2_UI_DIR}/WindowManager.cpp
    ${OPENRCT2_UI_DIR}/ProvisionalElements.cpp
    ${OPENRCT2_UI_DIR}/CursorData.cpp
    
    # Interface
    ${OPENRCT2_UI_DIR}/interface/Theme.cpp
    ${OPENRCT2_UI_DIR}/interface/Widget.cpp
    ${OPENRCT2_UI_DIR}/interface/Window.cpp
    ${OPENRCT2_UI_DIR}/interface/Graph.cpp
    ${OPENRCT2_UI_DIR}/interface/LandTool.cpp
    ${OPENRCT2_UI_DIR}/interface/Objective.cpp
    ${OPENRCT2_UI_DIR}/interface/ViewportInteraction.cpp
    ${OPENRCT2_UI_DIR}/interface/ViewportQuery.cpp
    ${OPENRCT2_UI_DIR}/interface/InGameConsole.cpp
    ${OPENRCT2_UI_DIR}/interface/FileBrowser.cpp
    
    # Input (we'll stub SDL calls)
    ${OPENRCT2_UI_DIR}/input/InputManager.cpp
    ${OPENRCT2_UI_DIR}/input/MouseInput.cpp
    ${OPENRCT2_UI_DIR}/input/ShortcutInput.cpp
    ${OPENRCT2_UI_DIR}/input/ShortcutManager.cpp
    ${OPENRCT2_UI_DIR}/input/Shortcuts.cpp
    
    # Title sequence
    ${OPENRCT2_UI_DIR}/title/TitleSequencePlayer.cpp
    
    # Drawing (software rendering)
    ${OPENRCT2_UI_DIR}/drawing/BitmapReader.cpp
    
    # Ride
    ${OPENRCT2_UI_DIR}/ride/Construction.cpp
    ${OPENRCT2_UI_DIR}/ride/VehicleSounds.cpp
)

# Get all window sources
file(GLOB OPENRCT2_UI_WINDOW_SOURCES "${OPENRCT2_UI_DIR}/windows/*.cpp")

# Combine all sources
set(ALL_SOURCES
    ${OPENRCT2_LIBRETRO_SOURCES}
    ${OPENRCT2_UI_SOURCES}
    ${OPENRCT2_UI_WINDOW_SOURCES}
)

# Create shared library for libretro core
add_library(openrct2_libretro SHARED ${ALL_SOURCES})

# Disable auto-export to use explicit __declspec(dllexport)
set_target_properties(openrct2_libretro PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS OFF)

# Set output name
set_target_properties(openrct2_libretro PROPERTIES
    OUTPUT_NAME "openrct2_libretro"
    PREFIX ""
)

# Platform-specific suffix
if(WIN32)
    set_target_properties(openrct2_libretro PROPERTIES SUFFIX ".dll")
elseif(APPLE)
    set_target_properties(openrct2_libretro PROPERTIES SUFFIX ".dylib")
else()
    set_target_properties(openrct2_libretro PROPERTIES SUFFIX ".so")
endif()

# Include directories - libretro directory FIRST to use stub SDL headers
target_include_directories(openrct2_libretro PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src
    ${OPENRCT2_UI_DIR}
    ${CMAKE_SOURCE_DIR}/lib/x64/include
)

# Link against libopenrct2
target_link_libraries(openrct2_libretro PRIVATE
    libopenrct2
)

if(WIN32)
    target_link_libraries(openrct2_libretro PRIVATE
        "${CMAKE_SOURCE_DIR}/lib/x64/lib/zstd.lib"
        "${CMAKE_SOURCE_DIR}/lib/x64/lib/brotlicommon.lib"
        "${CMAKE_SOURCE_DIR}/lib/x64/lib/brotlidec.lib"
        "${CMAKE_SOURCE_DIR}/lib/x64/lib/brotlienc.lib"
        "${CMAKE_SOURCE_DIR}/lib/x64/lib/bz2.lib"
        dbghelp
    )
endif()

# Compiler definitions
target_compile_definitions(openrct2_libretro PRIVATE
    DISABLE_DISCORD_RPC
    DISABLE_OPENGL
    OPENRCT2_LIBRETRO
)

# C++ standard
target_compile_features(openrct2_libretro PRIVATE cxx_std_20)

# Export symbols on Windows
if(WIN32)
    target_compile_definitions(openrct2_libretro PRIVATE
        _CRT_SECURE_NO_WARNINGS
    )
endif()

# Installation
install(TARGETS openrct2_libretro
    LIBRARY DESTINATION lib/libretro
    RUNTIME DESTINATION lib/libretro
)
