/*****************************************************************************
 * Copyright (c) 2014-2025 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "InputManager.h"

#include <openrct2/Context.h>
#include <openrct2/Input.h>
#include <openrct2/interface/Chat.h>
#include <openrct2/interface/Viewport.h>
#include <cmath>

#include <openrct2-libretro/KeyCodes.h>

#include <openrct2-ui/input/MouseInput.h>

#include <openrct2-ui/input/ShortcutIds.h>
#include <openrct2-ui/input/ShortcutManager.h>
#include <openrct2-ui/interface/InGameConsole.h>
#include <openrct2-ui/UiContext.h>
#include <openrct2/ui/WindowManager.h>

using namespace OpenRCT2::Ui;

static InputManager gInputManager;

InputManager& OpenRCT2::Ui::GetInputManager()
{
    return gInputManager;
}

InputManager::InputManager()
{
    _modifierKeyState = static_cast<uint8_t>(ModifierKey::none);
    _keyboardState.resize(256, 0);
}

bool InputManager::isModifierKeyPressed(ModifierKey modifier) const
{
    return (_modifierKeyState & static_cast<uint8_t>(modifier)) != 0;
}

void InputManager::queueInputEvent(InputEvent&& e)
{
    _events.push(std::move(e));
}

void InputManager::setKeyboardState(const std::vector<uint8_t>& state)
{
    _keyboardState = state;
}

void InputManager::setModifierState(uint8_t modifiers)
{
    _modifierKeyState = modifiers;
}

void InputManager::setMouseState(uint32_t mouseState)
{
    _mouseState = mouseState;
}

void InputManager::setAnalogueScroll(const ScreenCoordsXY& scroll)
{
    _analogueScroll = scroll;
}

void InputManager::process()
{
    handleModifiers();
    processEvents();
    processHoldEvents();
    handleViewScrolling();
}

void InputManager::handleViewScrolling()
{
    auto mainWindow = WindowGetMain();

    if (_analogueScroll.x != 0 || _analogueScroll.y != 0)
    {
        const CursorState* cursorState = OpenRCT2::ContextGetCursorState();
        Viewport* targetViewport = ViewportFindFromPoint(cursorState->position);

        WindowBase* targetWindow = nullptr;
        if (targetViewport != nullptr)
        {
            auto* windowMgr = GetWindowManager();
            targetWindow = windowMgr->GetOwner(targetViewport);
        }

        if (targetWindow == nullptr)
        {
            targetWindow = mainWindow;
        }

        if (targetWindow != nullptr)
        {
            InputScrollViewportSmooth(_analogueScroll, targetWindow);
        }

        _analogueScroll = { 0, 0 };
    }

    if (_viewScroll.x != 0 || _viewScroll.y != 0)
    {
        InputScrollViewport(_viewScroll);
        _viewScroll = { 0, 0 };
    }
}

void InputManager::processEvents()
{
    while (!_events.empty())
    {
        const auto e = _events.front();
        _events.pop();
        process(e);
    }
}

void InputManager::process(const InputEvent& e)
{
    auto& shortcutManager = GetShortcutManager();
    if (e.deviceKind == InputDeviceKind::keyboard)
    {
        auto& console = GetInGameConsole();
        if (console.IsOpen())
        {
            if (!shortcutManager.processEventForSpecificShortcut(e, OpenRCT2::Ui::ShortcutId::kDebugToggleConsole))
            {
                processInGameConsole(e);
            }
            return;
        }

        if (gChatOpen)
        {
            processChat(e);
            return;
        }
    }

    shortcutManager.processEvent(e);
}

void InputManager::processInGameConsole(const InputEvent& e)
{
    if (e.deviceKind == InputDeviceKind::keyboard && e.state == InputEventState::release)
    {
        ::ConsoleInput input = ::ConsoleInput::None;
        switch (e.button)
        {
            case SDLK_ESCAPE:
                input = ::ConsoleInput::LineClear;
                break;
            case SDLK_RETURN:
            case SDLK_KP_ENTER:
                input = ::ConsoleInput::LineExecute;
                break;
            case SDLK_UP:
                input = ::ConsoleInput::HistoryPrevious;
                break;
            case SDLK_DOWN:
                input = ::ConsoleInput::HistoryNext;
                break;
            case SDLK_PAGEUP:
                input = ::ConsoleInput::ScrollPrevious;
                break;
            case SDLK_PAGEDOWN:
                input = ::ConsoleInput::ScrollNext;
                break;
        }
        if (input != ::ConsoleInput::None)
        {
            auto& console = GetInGameConsole();
            console.Input(input);
        }
    }
}

void InputManager::processChat(const InputEvent& e)
{
    if (e.deviceKind == InputDeviceKind::keyboard && e.state == InputEventState::down)
    {
        auto chatInputAction = ::ChatInput::None;
        switch (e.button)
        {
            case SDLK_ESCAPE:
                chatInputAction = ::ChatInput::Close;
                break;
            case SDLK_RETURN:
            case SDLK_KP_ENTER:
                chatInputAction = ::ChatInput::Send;
                break;
        }
        if (chatInputAction != ::ChatInput::None)
        {
            ChatInput(chatInputAction);
        }
    }
}

void InputManager::handleModifiers()
{
    // In libretro we have no global mod-state call; `_modifierKeyState` is injected by the core.
    // This function is kept for parity with desktop and for any future modifier-driven side-effects.
}

void InputManager::processHoldEvents()
{
    // `_mouseState` and `_keyboardState` are injected each frame by the core.
    _viewScroll = { 0, 0 };

    if (!hasTextInputFocus())
    {
        auto& shortcutManager = GetShortcutManager();
        if (!shortcutManager.isPendingShortcutChange())
        {
            processViewScrollEvent(OpenRCT2::Ui::ShortcutId::kViewScrollUp, { 0, -1 });
            processViewScrollEvent(OpenRCT2::Ui::ShortcutId::kViewScrollDown, { 0, 1 });
            processViewScrollEvent(OpenRCT2::Ui::ShortcutId::kViewScrollLeft, { -1, 0 });
            processViewScrollEvent(OpenRCT2::Ui::ShortcutId::kViewScrollRight, { 1, 0 });
        }
    }
}

void InputManager::processViewScrollEvent(std::string_view shortcutId, const ScreenCoordsXY& delta)
{
    auto& shortcutManager = GetShortcutManager();
    auto shortcut = shortcutManager.getShortcut(shortcutId);
    if (shortcut != nullptr && getState(*shortcut))
    {
        _viewScroll.x += delta.x;
        _viewScroll.y += delta.y;
    }
}

bool InputManager::getState(const RegisteredShortcut& shortcut) const
{
    for (const auto& i : shortcut.current)
    {
        if (getState(i))
        {
            return true;
        }
    }
    return false;
}

bool InputManager::getState(const ShortcutInput& shortcut) const
{
    constexpr uint32_t kUsefulModifiers = KMOD_SHIFT | KMOD_CTRL | KMOD_ALT | KMOD_GUI;
    auto modifiers = static_cast<uint32_t>(_modifierKeyState) & kUsefulModifiers;
    if ((shortcut.modifiers & kUsefulModifiers) == modifiers)
    {
        switch (shortcut.kind)
        {
            case InputDeviceKind::mouse:
            {
                if (_mouseState & (1u << shortcut.button))
                {
                    return true;
                }
                break;
            }
            case InputDeviceKind::keyboard:
            {
                auto scanCode = static_cast<size_t>(shortcut.button);
                if (scanCode < _keyboardState.size() && _keyboardState[scanCode])
                {
                    return true;
                }
                break;
            }
            default:
                break;
        }
    }
    return false;
}

bool InputManager::hasTextInputFocus() const
{
    return ChatAvailable() && gChatOpen;
}
