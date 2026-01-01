/*****************************************************************************
 * Copyright (c) 2014-2025 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

// SDL_clipboard.h stub for libretro build
// Clipboard is not available in libretro - stubs return failure

#include <cstdlib>

// These are defined in SDL.h but redeclared here for files that include this directly
#ifndef SDL_CLIPBOARD_STUBS_DEFINED
#define SDL_CLIPBOARD_STUBS_DEFINED
inline char* SDL_GetClipboardText() { return nullptr; }
inline int SDL_SetClipboardText(const char*) { return -1; }
inline int SDL_HasClipboardText() { return 0; }
inline void SDL_free(void* mem) { std::free(mem); }
#endif
