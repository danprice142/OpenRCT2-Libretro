/*****************************************************************************
 * Copyright (c) 2014-2025 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

// SDL.h stub for libretro build
// Provides native implementations of SDL functionality used by OpenRCT2

#include "KeyCodes.h"
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

// ============================================================================
// Screen saver stubs (no-op in libretro)
// ============================================================================
inline void SDL_DisableScreenSaver() {}
inline void SDL_EnableScreenSaver() {}

// ============================================================================
// SDL_RWops - Read/Write operations stub
// ============================================================================
struct SDL_RWops
{
    const uint8_t* data;
    int size;
    int pos;
};

inline SDL_RWops* SDL_RWFromConstMem(const void* mem, int size)
{
    auto* rw = new SDL_RWops();
    rw->data = static_cast<const uint8_t*>(mem);
    rw->size = size;
    rw->pos = 0;
    return rw;
}

// ============================================================================
// SDL_PixelFormat and SDL_Surface - BMP loading support
// ============================================================================
struct SDL_PixelFormat
{
    uint8_t BytesPerPixel;
    uint8_t BitsPerPixel;
};

struct SDL_Surface
{
    int w;
    int h;
    int pitch;
    void* pixels;
    SDL_PixelFormat* format;
    std::vector<uint8_t> pixelData;
    SDL_PixelFormat formatData;
};

// Simple BMP header parsing for SDL_LoadBMP_RW stub
inline SDL_Surface* SDL_LoadBMP_RW(SDL_RWops* src, int freesrc)
{
    if (!src || src->size < 54)
    {
        if (freesrc && src) delete src;
        return nullptr;
    }

    const uint8_t* data = src->data;

    // Check BMP signature
    if (data[0] != 'B' || data[1] != 'M')
    {
        if (freesrc) delete src;
        return nullptr;
    }

    // Parse BMP header
    int32_t dataOffset = *reinterpret_cast<const int32_t*>(data + 10);
    int32_t width = *reinterpret_cast<const int32_t*>(data + 18);
    int32_t height = *reinterpret_cast<const int32_t*>(data + 22);
    int16_t bitsPerPixel = *reinterpret_cast<const int16_t*>(data + 28);

    bool bottomUp = height > 0;
    if (height < 0) height = -height;

    int bytesPerPixel = bitsPerPixel / 8;
    int rowSize = ((width * bytesPerPixel + 3) / 4) * 4; // BMP rows are 4-byte aligned

    auto* surface = new SDL_Surface();
    surface->w = width;
    surface->h = height;
    surface->pitch = width * bytesPerPixel;
    surface->formatData.BytesPerPixel = bytesPerPixel;
    surface->formatData.BitsPerPixel = bitsPerPixel;
    surface->format = &surface->formatData;

    // Copy pixel data (handle bottom-up BMPs)
    surface->pixelData.resize(width * height * bytesPerPixel);
    const uint8_t* srcRow = data + dataOffset;

    for (int y = 0; y < height; y++)
    {
        int destY = bottomUp ? (height - 1 - y) : y;
        uint8_t* destRow = surface->pixelData.data() + destY * surface->pitch;
        std::memcpy(destRow, srcRow, width * bytesPerPixel);
        srcRow += rowSize;
    }

    surface->pixels = surface->pixelData.data();

    if (freesrc) delete src;
    return surface;
}

inline int SDL_LockSurface(SDL_Surface*) { return 0; }
inline void SDL_UnlockSurface(SDL_Surface*) {}
inline void SDL_FreeSurface(SDL_Surface* surface) { if (surface) delete surface; }
inline const char* SDL_GetError() { return "SDL stub - no error details available"; }

// ============================================================================
// SDL_Rect - Rectangle structure
// ============================================================================
struct SDL_Rect
{
    int x, y, w, h;
};

// ============================================================================
// Text input stubs (handled by libretro frontend)
// ============================================================================
inline void SDL_SetTextInputRect(SDL_Rect*) {}
inline void SDL_StartTextInput() {}
inline void SDL_StopTextInput() {}
inline int SDL_IsTextInputActive() { return 0; }

// ============================================================================
// Clipboard stubs (not available in libretro)
// ============================================================================
inline char* SDL_GetClipboardText() { return nullptr; }
inline int SDL_SetClipboardText(const char*) { return -1; }
inline int SDL_HasClipboardText() { return 0; }
inline void SDL_free(void* mem) { std::free(mem); }

// ============================================================================
// Ticks / timing (use libretro timing when available)
// ============================================================================
inline uint32_t SDL_GetTicks() { return 0; }

// ============================================================================
// Mouse state (handled by libretro input)
// ============================================================================
inline uint32_t SDL_GetMouseState(int* x, int* y)
{
    if (x) *x = 0;
    if (y) *y = 0;
    return 0;
}

// ============================================================================
// Keyboard state (handled by libretro input)
// ============================================================================
inline const uint8_t* SDL_GetKeyboardState(int* numkeys)
{
    static uint8_t keys[512] = {0};
    if (numkeys) *numkeys = 512;
    return keys;
}

// ============================================================================
// Joystick/Controller stubs (handled by libretro input)
// ============================================================================
inline int SDL_NumJoysticks() { return 0; }
inline int SDL_IsGameController(int) { return 0; }
inline void* SDL_GameControllerOpen(int) { return nullptr; }
inline void SDL_GameControllerClose(void*) {}
inline int32_t SDL_GameControllerGetAxis(void*, int) { return 0; }
inline void* SDL_GameControllerGetJoystick(void*) { return nullptr; }
inline int SDL_JoystickGetButton(void*, int) { return 0; }
inline int SDL_JoystickNumHats(void*) { return 0; }
inline uint8_t SDL_JoystickGetHat(void*, int) { return 0; }

// Controller axis enum
enum SDL_GameControllerAxis
{
    SDL_CONTROLLER_AXIS_LEFTX = 0,
    SDL_CONTROLLER_AXIS_LEFTY = 1,
    SDL_CONTROLLER_AXIS_RIGHTX = 2,
    SDL_CONTROLLER_AXIS_RIGHTY = 3,
};

// ============================================================================
// Event types (not used in libretro - we process input differently)
// ============================================================================
enum SDL_EventType
{
    SDL_CONTROLLERAXISMOTION = 0x650,
    SDL_JOYHATMOTION = 0x602,
    SDL_CONTROLLERBUTTONDOWN = 0x651,
    SDL_JOYBUTTONDOWN = 0x603,
    SDL_CONTROLLERBUTTONUP = 0x652,
    SDL_JOYBUTTONUP = 0x604,
    SDL_CONTROLLERDEVICEADDED = 0x653,
    SDL_CONTROLLERDEVICEREMOVED = 0x654,
    SDL_JOYDEVICEADDED = 0x605,
    SDL_JOYDEVICEREMOVED = 0x606,
};

// Minimal SDL_Event structure
struct SDL_Event
{
    uint32_t type;
    // We don't need the full union since we handle input via libretro
};

