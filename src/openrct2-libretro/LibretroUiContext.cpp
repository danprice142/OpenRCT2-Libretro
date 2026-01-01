/*****************************************************************************
 * Copyright (c) 2014-2025 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "LibretroUiContext.h"
#include "LibretroDrawingEngine.h"

#include <openrct2/ui/WindowManager.h>
#include <openrct2-ui/WindowManager.h>
#include <openrct2-ui/title/TitleSequencePlayer.h>

namespace OpenRCT2::Libretro
{
    static LibretroUiContext* g_libretroUiContext = nullptr;

    // LibretroDrawingEngineFactory implementation
    std::unique_ptr<Drawing::IDrawingEngine> LibretroDrawingEngineFactory::Create(
        DrawingEngine type, Ui::IUiContext& uiContext)
    {
        (void)type;
        return CreateLibretroDrawingEngine(uiContext);
    }

    LibretroUiContext* GetLibretroUiContext()
    {
        return g_libretroUiContext;
    }

    LibretroUiContext::LibretroUiContext()
    {
        g_libretroUiContext = this;
        _windowManager = OpenRCT2::Ui::CreateWindowManager();
        _drawingEngineFactory = std::make_shared<LibretroDrawingEngineFactory>();
        _keysState.resize(512, 0);
        _keysPressed.resize(256, 0);
        _resolutions.push_back({ 1920, 1080 });
        _resolutions.push_back({ 1280, 720 });
        _resolutions.push_back({ 1024, 768 });
        _resolutions.push_back({ 800, 600 });
        _resolutions.push_back({ 2560, 1440 });
        _resolutions.push_back({ 3840, 2160 });
    }

    void LibretroUiContext::BeginInputFrame()
    {
        _cursorState.left &= ~CURSOR_CHANGED;
        _cursorState.middle &= ~CURSOR_CHANGED;
        _cursorState.right &= ~CURSOR_CHANGED;
        _cursorState.any = _cursorState.left | _cursorState.middle | _cursorState.right;
        _cursorState.old = 0;
        _cursorState.wheel = 0;

        std::fill(_keysPressed.begin(), _keysPressed.end(), 0);
    }

    void LibretroUiContext::SetScreenSize(int32_t width, int32_t height)
    {
        _width = width;
        _height = height;
    }

    void LibretroUiContext::SetMousePosition(int32_t x, int32_t y)
    {
        _cursorState.position.x = x;
        _cursorState.position.y = y;
    }

    void LibretroUiContext::SetMouseButton(int button, bool pressed)
    {
        if (button == 0)
        {
            _cursorState.left = pressed ? CURSOR_PRESSED : CURSOR_RELEASED;
            _cursorState.old = pressed ? 1 : 3;
        }
        else if (button == 1)
        {
            _cursorState.right = pressed ? CURSOR_PRESSED : CURSOR_RELEASED;
            _cursorState.old = pressed ? 2 : 4;
        }
        else if (button == 2)
        {
            _cursorState.middle = pressed ? CURSOR_PRESSED : CURSOR_RELEASED;
        }

        _cursorState.any = _cursorState.left | _cursorState.middle | _cursorState.right;
    }

    void LibretroUiContext::AddMouseWheel(int32_t delta)
    {
        // Match desktop behavior: wheel decreases when scrolling up (SDL subtracts e.wheel.y)
        _cursorState.wheel -= delta;
    }

    void LibretroUiContext::SetKeyState(uint16_t keycode, bool pressed)
    {
        if (keycode >= _keysState.size())
            return;

        uint8_t newState = pressed ? 1 : 0;
        if (_keysState[keycode] != newState)
        {
            // Rising edge (pressed this frame)
            if (pressed)
            {
                if (keycode < _keysPressed.size())
                {
                    _keysPressed[keycode] = 1;
                }
            }
            _keysState[keycode] = newState;
        }
    }

    void LibretroUiContext::SubmitTextChar(char c)
    {
        if (!_textInputActive || _textInputSession.Buffer == nullptr)
            return;

        if (c == '\0')
            return;

        auto& buf = *_textInputSession.Buffer;
        if (_textInputSession.Length >= _textInputSession.MaxLength)
            return;

        // Simple ASCII insertion at caret.
        auto insertPos = std::min(_textInputSession.SelectionStart, buf.size());
        buf.insert(insertPos, 1, static_cast<unsigned char>(c));
        _textInputSession.SelectionStart = insertPos + 1;
        _textInputSession.SelectionSize = 0;
        _textInputSession.Length++;
    }

    void LibretroUiContext::SubmitBackspace()
    {
        if (!_textInputActive || _textInputSession.Buffer == nullptr)
            return;

        auto& buf = *_textInputSession.Buffer;
        if (_textInputSession.SelectionStart == 0 || buf.empty())
            return;

        auto erasePos = std::min(_textInputSession.SelectionStart, buf.size());
        buf.erase(erasePos - 1, 1);
        _textInputSession.SelectionStart = erasePos - 1;
        _textInputSession.SelectionSize = 0;
        if (_textInputSession.Length > 0)
            _textInputSession.Length--;
    }

    void LibretroUiContext::InitialiseScriptExtensions() {}
    void LibretroUiContext::Tick() {}
    void LibretroUiContext::Draw(RenderTarget&) {}

    void LibretroUiContext::CreateWindow() {}
    void LibretroUiContext::CloseWindow() {}
    void LibretroUiContext::RecreateWindow() {}
    void* LibretroUiContext::GetWindow() { return nullptr; }
    int32_t LibretroUiContext::GetWidth() { return _width; }
    int32_t LibretroUiContext::GetHeight() { return _height; }
    ScaleQuality LibretroUiContext::GetScaleQuality() { return ScaleQuality::NearestNeighbour; }
    void LibretroUiContext::SetFullscreenMode(Ui::FullscreenMode) {}
    const std::vector<Ui::Resolution>& LibretroUiContext::GetFullscreenResolutions() { return _resolutions; }
    bool LibretroUiContext::HasFocus() { return true; }
    bool LibretroUiContext::IsMinimised() { return false; }
    bool LibretroUiContext::IsSteamOverlayActive() { return false; }
    void LibretroUiContext::ProcessMessages() {}
    void LibretroUiContext::TriggerResize() {}

    void LibretroUiContext::ShowMessageBox(const std::string&) {}
    int32_t LibretroUiContext::ShowMessageBox(const std::string&, const std::string&, const std::vector<std::string>&) { return -1; }
    bool LibretroUiContext::HasMenuSupport() { return false; }
    int32_t LibretroUiContext::ShowMenuDialog(const std::vector<std::string>& options, const std::string&, const std::string&)
    {
        return static_cast<int32_t>(options.size());
    }
    void LibretroUiContext::OpenFolder(const std::string&) {}
    void LibretroUiContext::OpenURL(const std::string&) {}
    std::string LibretroUiContext::ShowFileDialog(const Ui::FileDialogDesc&) { return {}; }
    std::string LibretroUiContext::ShowDirectoryDialog(const std::string&) { return {}; }
    bool LibretroUiContext::HasFilePicker() const { return false; }

    const CursorState* LibretroUiContext::GetCursorState() { return &_cursorState; }
    CursorID LibretroUiContext::GetCursor() { return CursorID::Arrow; }
    void LibretroUiContext::SetCursor(CursorID) {}
    void LibretroUiContext::SetCursorScale(uint8_t) {}
    void LibretroUiContext::SetCursorVisible(bool) {}
    ScreenCoordsXY LibretroUiContext::GetCursorPosition() { return _cursorState.position; }
    void LibretroUiContext::SetCursorPosition(const ScreenCoordsXY& pos) { _cursorState.position = pos; }
    void LibretroUiContext::SetCursorTrap(bool) {}
    const uint8_t* LibretroUiContext::GetKeysState() { return _keysState.data(); }
    const uint8_t* LibretroUiContext::GetKeysPressed() { return _keysPressed.data(); }
    void LibretroUiContext::SetKeysPressed(uint32_t, uint8_t scancode)
    {
        if (scancode < _keysPressed.size())
        {
            _keysPressed[scancode] = 1;
        }
    }

    std::shared_ptr<Drawing::IDrawingEngineFactory> LibretroUiContext::GetDrawingEngineFactory()
    {
        return _drawingEngineFactory;
    }

    void LibretroUiContext::DrawWeatherAnimation(Drawing::IWeatherDrawer*, RenderTarget&, Drawing::DrawWeatherFunc) {}

    bool LibretroUiContext::IsTextInputActive() { return _textInputActive; }
    TextInputSession* LibretroUiContext::StartTextInput(u8string& buffer, size_t maxLength)
    {
        _textInputActive = true;
        _textInputSession.Buffer = &buffer;
        _textInputSession.MaxLength = maxLength;
        _textInputSession.SelectionStart = buffer.size();
        _textInputSession.SelectionSize = 0;
        _textInputSession.ImeBuffer = nullptr;

        // Approximate codepoint length as bytes for now (ASCII input path).
        _textInputSession.Length = buffer.size();
        return &_textInputSession;
    }
    void LibretroUiContext::StopTextInput()
    {
        _textInputActive = false;
        _textInputSession = {};
    }

    Ui::IWindowManager* LibretroUiContext::GetWindowManager() { return _windowManager.get(); }
    bool LibretroUiContext::SetClipboardText(const utf8*) { return false; }

    ITitleSequencePlayer* LibretroUiContext::GetTitleSequencePlayer()
    {
        if (_titleSequencePlayer == nullptr)
        {
            _titleSequencePlayer = OpenRCT2::Title::CreateTitleSequencePlayer();
        }
        return _titleSequencePlayer.get();
    }

    std::unique_ptr<Ui::IUiContext> CreateLibretroUiContext()
    {
        return std::make_unique<LibretroUiContext>();
    }

} // namespace OpenRCT2::Libretro
