/*****************************************************************************
 * Copyright (c) 2014-2025 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

// Libretro-native key codes for OpenRCT2
// These replace SDL keycodes for the libretro build

#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_map>

namespace OpenRCT2::Libretro
{
    // Key codes - these match common ASCII values where applicable
    // and use unique values for special keys
    enum KeyCode : uint32_t
    {
        KEY_UNKNOWN = 0,

        // ASCII printable characters (32-126)
        KEY_SPACE = 32,
        KEY_EXCLAIM = 33,
        KEY_QUOTEDBL = 34,
        KEY_HASH = 35,
        KEY_DOLLAR = 36,
        KEY_PERCENT = 37,
        KEY_AMPERSAND = 38,
        KEY_QUOTE = 39,
        KEY_LEFTPAREN = 40,
        KEY_RIGHTPAREN = 41,
        KEY_ASTERISK = 42,
        KEY_PLUS = 43,
        KEY_COMMA = 44,
        KEY_MINUS = 45,
        KEY_PERIOD = 46,
        KEY_SLASH = 47,

        // Numbers
        KEY_0 = 48,
        KEY_1 = 49,
        KEY_2 = 50,
        KEY_3 = 51,
        KEY_4 = 52,
        KEY_5 = 53,
        KEY_6 = 54,
        KEY_7 = 55,
        KEY_8 = 56,
        KEY_9 = 57,

        KEY_COLON = 58,
        KEY_SEMICOLON = 59,
        KEY_LESS = 60,
        KEY_EQUALS = 61,
        KEY_GREATER = 62,
        KEY_QUESTION = 63,
        KEY_AT = 64,

        // Uppercase letters (we use lowercase internally)
        // Letters a-z (97-122)
        KEY_a = 97,
        KEY_b = 98,
        KEY_c = 99,
        KEY_d = 100,
        KEY_e = 101,
        KEY_f = 102,
        KEY_g = 103,
        KEY_h = 104,
        KEY_i = 105,
        KEY_j = 106,
        KEY_k = 107,
        KEY_l = 108,
        KEY_m = 109,
        KEY_n = 110,
        KEY_o = 111,
        KEY_p = 112,
        KEY_q = 113,
        KEY_r = 114,
        KEY_s = 115,
        KEY_t = 116,
        KEY_u = 117,
        KEY_v = 118,
        KEY_w = 119,
        KEY_x = 120,
        KEY_y = 121,
        KEY_z = 122,

        KEY_LEFTBRACKET = 91,
        KEY_BACKSLASH = 92,
        KEY_RIGHTBRACKET = 93,
        KEY_CARET = 94,
        KEY_UNDERSCORE = 95,
        KEY_BACKQUOTE = 96,

        // Control keys (using values above ASCII range)
        KEY_BACKSPACE = 8,
        KEY_TAB = 9,
        KEY_RETURN = 13,
        KEY_ESCAPE = 27,
        KEY_DELETE = 127,

        // Special keys (256+)
        KEY_INSERT = 277,
        KEY_HOME = 278,
        KEY_END = 279,
        KEY_PAGEUP = 280,
        KEY_PAGEDOWN = 281,

        // Arrow keys
        KEY_UP = 273,
        KEY_DOWN = 274,
        KEY_RIGHT = 275,
        KEY_LEFT = 276,

        // Function keys
        KEY_F1 = 282,
        KEY_F2 = 283,
        KEY_F3 = 284,
        KEY_F4 = 285,
        KEY_F5 = 286,
        KEY_F6 = 287,
        KEY_F7 = 288,
        KEY_F8 = 289,
        KEY_F9 = 290,
        KEY_F10 = 291,
        KEY_F11 = 292,
        KEY_F12 = 293,

        // Lock keys
        KEY_NUMLOCKCLEAR = 300,
        KEY_CAPSLOCK = 301,
        KEY_SCROLLLOCK = 302,

        // Modifier keys
        KEY_LCTRL = 224,
        KEY_LSHIFT = 225,
        KEY_LALT = 226,
        KEY_LGUI = 227,
        KEY_RCTRL = 228,
        KEY_RSHIFT = 229,
        KEY_RALT = 230,
        KEY_RGUI = 231,

        // Keypad
        KEY_KP_0 = 256,
        KEY_KP_1 = 257,
        KEY_KP_2 = 258,
        KEY_KP_3 = 259,
        KEY_KP_4 = 260,
        KEY_KP_5 = 261,
        KEY_KP_6 = 262,
        KEY_KP_7 = 263,
        KEY_KP_8 = 264,
        KEY_KP_9 = 265,
        KEY_KP_PERIOD = 266,
        KEY_KP_DIVIDE = 267,
        KEY_KP_MULTIPLY = 268,
        KEY_KP_MINUS = 269,
        KEY_KP_PLUS = 270,
        KEY_KP_ENTER = 271,
        KEY_KP_EQUALS = 272,

        // Misc
        KEY_PAUSE = 19,
        KEY_PRINTSCREEN = 316,
        KEY_CLEAR = 1000,
        KEY_SELECT = 1001,
        KEY_EXECUTE = 1002,
        KEY_HELP = 1003,
        KEY_MENU = 1004,
        KEY_SYSREQ = 1005,
        KEY_POWER = 1006,
        KEY_OPER = 1007,
        KEY_CLEARAGAIN = 1008,
        KEY_MODE = 1009,
        KEY_APPLICATION = 1010,
        KEY_AUDIOMUTE = 1011,
        KEY_AUDIOPLAY = 1012,
        KEY_AUDIOSTOP = 1013,
        KEY_AUDIOPREV = 1014,
        KEY_AUDIONEXT = 1015,
    };

    // Modifier key flags
    enum ModifierFlag : uint16_t
    {
        MOD_NONE = 0x0000,
        MOD_LSHIFT = 0x0001,
        MOD_RSHIFT = 0x0002,
        MOD_LCTRL = 0x0040,
        MOD_RCTRL = 0x0080,
        MOD_LALT = 0x0100,
        MOD_RALT = 0x0200,
        MOD_LGUI = 0x0400,
        MOD_RGUI = 0x0800,
        MOD_SHIFT = 0x0003,
        MOD_CTRL = 0x00C0,
        MOD_ALT = 0x0300,
        MOD_GUI = 0x0C00,
    };

    // Mouse buttons
    enum MouseButton : uint8_t
    {
        MOUSE_BUTTON_LEFT = 1,
        MOUSE_BUTTON_MIDDLE = 2,
        MOUSE_BUTTON_RIGHT = 3,
        MOUSE_BUTTON_X1 = 4,
        MOUSE_BUTTON_X2 = 5,
    };

    // Mouse button masks
    constexpr uint32_t MOUSE_LMASK = (1 << (MOUSE_BUTTON_LEFT - 1));
    constexpr uint32_t MOUSE_MMASK = (1 << (MOUSE_BUTTON_MIDDLE - 1));
    constexpr uint32_t MOUSE_RMASK = (1 << (MOUSE_BUTTON_RIGHT - 1));

    // Hat values (for joystick hats)
    enum HatValue : uint8_t
    {
        HAT_CENTERED = 0x00,
        HAT_UP = 0x01,
        HAT_RIGHT = 0x02,
        HAT_DOWN = 0x04,
        HAT_LEFT = 0x08,
    };

    // Convert key code to name
    inline const char* GetKeyName(uint32_t key)
    {
        static std::string result;

        switch (key)
        {
            case KEY_RETURN: return "Return";
            case KEY_ESCAPE: return "Escape";
            case KEY_BACKSPACE: return "Backspace";
            case KEY_TAB: return "Tab";
            case KEY_SPACE: return "Space";
            case KEY_DELETE: return "Delete";
            case KEY_UP: return "Up";
            case KEY_DOWN: return "Down";
            case KEY_RIGHT: return "Right";
            case KEY_LEFT: return "Left";
            case KEY_INSERT: return "Insert";
            case KEY_HOME: return "Home";
            case KEY_END: return "End";
            case KEY_PAGEUP: return "Page Up";
            case KEY_PAGEDOWN: return "Page Down";
            case KEY_F1: return "F1";
            case KEY_F2: return "F2";
            case KEY_F3: return "F3";
            case KEY_F4: return "F4";
            case KEY_F5: return "F5";
            case KEY_F6: return "F6";
            case KEY_F7: return "F7";
            case KEY_F8: return "F8";
            case KEY_F9: return "F9";
            case KEY_F10: return "F10";
            case KEY_F11: return "F11";
            case KEY_F12: return "F12";
            case KEY_KP_PLUS: return "Keypad +";
            case KEY_KP_MINUS: return "Keypad -";
            case KEY_KP_ENTER: return "Keypad Enter";
            case KEY_PLUS: return "+";
            case KEY_MINUS: return "-";
            case KEY_EQUALS: return "=";
            default:
                // Single character keys
                if (key >= 32 && key <= 126)
                {
                    result = static_cast<char>(key);
                    return result.c_str();
                }
                return "Unknown";
        }
    }

    // Get key code from name
    inline uint32_t GetKeyFromName(const char* name)
    {
        static const std::unordered_map<std::string, uint32_t> keyMap = {
            {"Return", KEY_RETURN},
            {"Escape", KEY_ESCAPE},
            {"Backspace", KEY_BACKSPACE},
            {"Tab", KEY_TAB},
            {"Space", KEY_SPACE},
            {"Delete", KEY_DELETE},
            {"Up", KEY_UP},
            {"Down", KEY_DOWN},
            {"Right", KEY_RIGHT},
            {"Left", KEY_LEFT},
            {"Insert", KEY_INSERT},
            {"Home", KEY_HOME},
            {"End", KEY_END},
            {"Page Up", KEY_PAGEUP},
            {"PageUp", KEY_PAGEUP},
            {"Page Down", KEY_PAGEDOWN},
            {"PageDown", KEY_PAGEDOWN},
            {"F1", KEY_F1},
            {"F2", KEY_F2},
            {"F3", KEY_F3},
            {"F4", KEY_F4},
            {"F5", KEY_F5},
            {"F6", KEY_F6},
            {"F7", KEY_F7},
            {"F8", KEY_F8},
            {"F9", KEY_F9},
            {"F10", KEY_F10},
            {"F11", KEY_F11},
            {"F12", KEY_F12},
            {"+", KEY_PLUS},
            {"-", KEY_MINUS},
            {"=", KEY_EQUALS},
            {"Keypad +", KEY_KP_PLUS},
            {"Keypad -", KEY_KP_MINUS},
            {"Keypad Enter", KEY_KP_ENTER},
        };

        auto it = keyMap.find(name);
        if (it != keyMap.end())
        {
            return it->second;
        }

        // Single character keys
        if (std::strlen(name) == 1)
        {
            char c = name[0];
            if (c >= 'A' && c <= 'Z')
                return static_cast<uint32_t>(c + 32); // lowercase
            if (c >= 'a' && c <= 'z')
                return static_cast<uint32_t>(c);
            if (c >= '0' && c <= '9')
                return static_cast<uint32_t>(c);
            if (c >= 32 && c <= 126)
                return static_cast<uint32_t>(c);
        }

        return KEY_UNKNOWN;
    }

    // Translate libretro keycode to our key code
    inline uint32_t TranslateRetroKey(unsigned retroKey)
    {
        // Retro keycodes largely mirror ASCII for the basic set
        switch (retroKey)
        {
            case 8: return KEY_BACKSPACE;
            case 9: return KEY_TAB;
            case 13: return KEY_RETURN;
            case 27: return KEY_ESCAPE;
            case 32: return KEY_SPACE;
            case 127: return KEY_DELETE;
            default:
                break;
        }

        // Letters and numbers are direct ASCII mappings
        if (retroKey >= 'a' && retroKey <= 'z')
            return retroKey;
        if (retroKey >= 'A' && retroKey <= 'Z')
            return retroKey + 32; // Convert to lowercase
        if (retroKey >= '0' && retroKey <= '9')
            return retroKey;

        return retroKey;
    }

    // Translate libretro modifier flags to our modifier flags
    inline uint16_t TranslateRetroModifiers(uint16_t retroMods)
    {
        uint16_t out = MOD_NONE;
        // RETROKMOD values: SHIFT=0x01, CTRL=0x02, ALT=0x04, META=0x08
        if (retroMods & 0x01) out |= MOD_SHIFT;
        if (retroMods & 0x02) out |= MOD_CTRL;
        if (retroMods & 0x04) out |= MOD_ALT;
        if (retroMods & 0x08) out |= MOD_GUI;
        return out;
    }

} // namespace OpenRCT2::Libretro

// Compatibility macros for code that uses SDL-style names
// These allow gradual migration from SDL to native key codes
#define SDLK_UNKNOWN OpenRCT2::Libretro::KEY_UNKNOWN
#define SDLK_RETURN OpenRCT2::Libretro::KEY_RETURN
#define SDLK_ESCAPE OpenRCT2::Libretro::KEY_ESCAPE
#define SDLK_BACKSPACE OpenRCT2::Libretro::KEY_BACKSPACE
#define SDLK_TAB OpenRCT2::Libretro::KEY_TAB
#define SDLK_SPACE OpenRCT2::Libretro::KEY_SPACE
#define SDLK_DELETE OpenRCT2::Libretro::KEY_DELETE
#define SDLK_UP OpenRCT2::Libretro::KEY_UP
#define SDLK_DOWN OpenRCT2::Libretro::KEY_DOWN
#define SDLK_RIGHT OpenRCT2::Libretro::KEY_RIGHT
#define SDLK_LEFT OpenRCT2::Libretro::KEY_LEFT
#define SDLK_INSERT OpenRCT2::Libretro::KEY_INSERT
#define SDLK_HOME OpenRCT2::Libretro::KEY_HOME
#define SDLK_END OpenRCT2::Libretro::KEY_END
#define SDLK_PAGEUP OpenRCT2::Libretro::KEY_PAGEUP
#define SDLK_PAGEDOWN OpenRCT2::Libretro::KEY_PAGEDOWN
#define SDLK_F1 OpenRCT2::Libretro::KEY_F1
#define SDLK_F2 OpenRCT2::Libretro::KEY_F2
#define SDLK_F3 OpenRCT2::Libretro::KEY_F3
#define SDLK_F4 OpenRCT2::Libretro::KEY_F4
#define SDLK_F5 OpenRCT2::Libretro::KEY_F5
#define SDLK_F6 OpenRCT2::Libretro::KEY_F6
#define SDLK_F7 OpenRCT2::Libretro::KEY_F7
#define SDLK_F8 OpenRCT2::Libretro::KEY_F8
#define SDLK_F9 OpenRCT2::Libretro::KEY_F9
#define SDLK_F10 OpenRCT2::Libretro::KEY_F10
#define SDLK_F11 OpenRCT2::Libretro::KEY_F11
#define SDLK_F12 OpenRCT2::Libretro::KEY_F12
#define SDLK_KP_PLUS OpenRCT2::Libretro::KEY_KP_PLUS
#define SDLK_KP_MINUS OpenRCT2::Libretro::KEY_KP_MINUS
#define SDLK_KP_ENTER OpenRCT2::Libretro::KEY_KP_ENTER
#define SDLK_PLUS OpenRCT2::Libretro::KEY_PLUS
#define SDLK_MINUS OpenRCT2::Libretro::KEY_MINUS
#define SDLK_EQUALS OpenRCT2::Libretro::KEY_EQUALS
#define SDLK_SCROLLLOCK OpenRCT2::Libretro::KEY_SCROLLLOCK
#define SDLK_NUMLOCKCLEAR OpenRCT2::Libretro::KEY_NUMLOCKCLEAR
#define SDLK_CAPSLOCK OpenRCT2::Libretro::KEY_CAPSLOCK
#define SDLK_PAUSE OpenRCT2::Libretro::KEY_PAUSE
#define SDLK_PRINTSCREEN OpenRCT2::Libretro::KEY_PRINTSCREEN
#define SDLK_KP_0 OpenRCT2::Libretro::KEY_KP_0
#define SDLK_KP_1 OpenRCT2::Libretro::KEY_KP_1
#define SDLK_KP_2 OpenRCT2::Libretro::KEY_KP_2
#define SDLK_KP_3 OpenRCT2::Libretro::KEY_KP_3
#define SDLK_KP_4 OpenRCT2::Libretro::KEY_KP_4
#define SDLK_KP_5 OpenRCT2::Libretro::KEY_KP_5
#define SDLK_KP_6 OpenRCT2::Libretro::KEY_KP_6
#define SDLK_KP_7 OpenRCT2::Libretro::KEY_KP_7
#define SDLK_KP_8 OpenRCT2::Libretro::KEY_KP_8
#define SDLK_KP_9 OpenRCT2::Libretro::KEY_KP_9
#define SDLK_KP_PERIOD OpenRCT2::Libretro::KEY_KP_PERIOD
#define SDLK_KP_DIVIDE OpenRCT2::Libretro::KEY_KP_DIVIDE
#define SDLK_KP_MULTIPLY OpenRCT2::Libretro::KEY_KP_MULTIPLY
#define SDLK_KP_EQUALS OpenRCT2::Libretro::KEY_KP_EQUALS
#define SDLK_CLEAR OpenRCT2::Libretro::KEY_CLEAR
#define SDLK_SELECT OpenRCT2::Libretro::KEY_SELECT
#define SDLK_EXECUTE OpenRCT2::Libretro::KEY_EXECUTE
#define SDLK_HELP OpenRCT2::Libretro::KEY_HELP
#define SDLK_MENU OpenRCT2::Libretro::KEY_MENU
#define SDLK_SYSREQ OpenRCT2::Libretro::KEY_SYSREQ
#define SDLK_POWER OpenRCT2::Libretro::KEY_POWER
#define SDLK_OPER OpenRCT2::Libretro::KEY_OPER
#define SDLK_CLEARAGAIN OpenRCT2::Libretro::KEY_CLEARAGAIN
#define SDLK_MODE OpenRCT2::Libretro::KEY_MODE
#define SDLK_APPLICATION OpenRCT2::Libretro::KEY_APPLICATION
#define SDLK_AUDIOMUTE OpenRCT2::Libretro::KEY_AUDIOMUTE
#define SDLK_AUDIOPLAY OpenRCT2::Libretro::KEY_AUDIOPLAY
#define SDLK_AUDIOSTOP OpenRCT2::Libretro::KEY_AUDIOSTOP
#define SDLK_AUDIOPREV OpenRCT2::Libretro::KEY_AUDIOPREV
#define SDLK_AUDIONEXT OpenRCT2::Libretro::KEY_AUDIONEXT
#define SDLK_LCTRL OpenRCT2::Libretro::KEY_LCTRL
#define SDLK_LSHIFT OpenRCT2::Libretro::KEY_LSHIFT
#define SDLK_LALT OpenRCT2::Libretro::KEY_LALT
#define SDLK_LGUI OpenRCT2::Libretro::KEY_LGUI
#define SDLK_RCTRL OpenRCT2::Libretro::KEY_RCTRL
#define SDLK_RSHIFT OpenRCT2::Libretro::KEY_RSHIFT
#define SDLK_RALT OpenRCT2::Libretro::KEY_RALT
#define SDLK_RGUI OpenRCT2::Libretro::KEY_RGUI

// Modifier compatibility macros
#define KMOD_NONE OpenRCT2::Libretro::MOD_NONE
#define KMOD_LSHIFT OpenRCT2::Libretro::MOD_LSHIFT
#define KMOD_RSHIFT OpenRCT2::Libretro::MOD_RSHIFT
#define KMOD_LCTRL OpenRCT2::Libretro::MOD_LCTRL
#define KMOD_RCTRL OpenRCT2::Libretro::MOD_RCTRL
#define KMOD_LALT OpenRCT2::Libretro::MOD_LALT
#define KMOD_RALT OpenRCT2::Libretro::MOD_RALT
#define KMOD_LGUI OpenRCT2::Libretro::MOD_LGUI
#define KMOD_RGUI OpenRCT2::Libretro::MOD_RGUI
#define KMOD_SHIFT OpenRCT2::Libretro::MOD_SHIFT
#define KMOD_CTRL OpenRCT2::Libretro::MOD_CTRL
#define KMOD_ALT OpenRCT2::Libretro::MOD_ALT
#define KMOD_GUI OpenRCT2::Libretro::MOD_GUI

// Mouse button compatibility
#define SDL_BUTTON_LEFT OpenRCT2::Libretro::MOUSE_BUTTON_LEFT
#define SDL_BUTTON_MIDDLE OpenRCT2::Libretro::MOUSE_BUTTON_MIDDLE
#define SDL_BUTTON_RIGHT OpenRCT2::Libretro::MOUSE_BUTTON_RIGHT
#define SDL_BUTTON_X1 OpenRCT2::Libretro::MOUSE_BUTTON_X1
#define SDL_BUTTON_X2 OpenRCT2::Libretro::MOUSE_BUTTON_X2
#define SDL_BUTTON_LMASK OpenRCT2::Libretro::MOUSE_LMASK
#define SDL_BUTTON_MMASK OpenRCT2::Libretro::MOUSE_MMASK
#define SDL_BUTTON_RMASK OpenRCT2::Libretro::MOUSE_RMASK

// Hat compatibility
#define SDL_HAT_CENTERED OpenRCT2::Libretro::HAT_CENTERED
#define SDL_HAT_UP OpenRCT2::Libretro::HAT_UP
#define SDL_HAT_RIGHT OpenRCT2::Libretro::HAT_RIGHT
#define SDL_HAT_DOWN OpenRCT2::Libretro::HAT_DOWN
#define SDL_HAT_LEFT OpenRCT2::Libretro::HAT_LEFT

// Stub SDL functions that return reasonable defaults
inline const char* SDL_GetKeyName(uint32_t key) { return OpenRCT2::Libretro::GetKeyName(key); }
inline uint32_t SDL_GetKeyFromName(const char* name) { return OpenRCT2::Libretro::GetKeyFromName(name); }
inline uint32_t SDL_GetKeyFromScancode(int32_t scancode) { return static_cast<uint32_t>(scancode); }
inline uint16_t SDL_GetModState() { return KMOD_NONE; }
inline void SDL_SetModState(uint16_t modstate) {}

// Type aliases for compatibility
typedef int32_t SDL_Scancode;
typedef int32_t SDL_Keycode;
typedef uint16_t SDL_Keymod;
