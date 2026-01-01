/*****************************************************************************
 * Copyright (c) 2014-2025 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include <openrct2/world/Location.hpp>
#include <queue>
#include <string_view>
#include <cstdint>
#include <vector>

namespace OpenRCT2::Ui
{
    class RegisteredShortcut;
    struct ShortcutInput;

    enum class InputDeviceKind
    {
        mouse,
        keyboard,
        joyButton,
        joyHat,
        joyAxis,
    };

    enum class InputEventState
    {
        down,
        release,
    };

    struct InputEvent
    {
        InputDeviceKind deviceKind;
        uint32_t modifiers;
        uint32_t button;
        InputEventState state;
        int16_t axisValue{};
    };

    enum class ModifierKey : uint8_t
    {
        none = 0,
        shift = 1 << 0,
        ctrl = 1 << 1,
        alt = 1 << 2,
        cmd = 1 << 3,
    };

    // Libretro-specific InputManager that doesn't depend on SDL
    class InputManager
    {
    private:
        std::queue<InputEvent> _events;
        ScreenCoordsXY _viewScroll;
        ScreenCoordsXY _analogueScroll;
        float _analogueScrollAccumX = 0.0f;
        float _analogueScrollAccumY = 0.0f;
        uint32_t _mouseState{};
        std::vector<uint8_t> _keyboardState;
        uint8_t _modifierKeyState;

        void handleViewScrolling();
        void handleModifiers();
        void processEvents();
        void process(const InputEvent& e);
        void processInGameConsole(const InputEvent& e);
        void processChat(const InputEvent& e);
        void processHoldEvents();
        void processViewScrollEvent(std::string_view shortcutId, const ScreenCoordsXY& delta);

        bool getState(const RegisteredShortcut& shortcut) const;
        bool getState(const ShortcutInput& shortcut) const;

        bool hasTextInputFocus() const;

    public:
        InputManager();

        bool isModifierKeyPressed(ModifierKey modifier) const;
        void queueInputEvent(InputEvent&& e);
        void process();

        // Libretro-specific methods
        void setKeyboardState(const std::vector<uint8_t>& state);
        void setModifierState(uint8_t modifiers);
        void setAnalogueScroll(const ScreenCoordsXY& scroll);
        void setMouseState(uint32_t mouseState);
    };

    InputManager& GetInputManager();
} // namespace OpenRCT2::Ui
