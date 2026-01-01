/*****************************************************************************
 * Copyright (c) 2014-2025 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include <openrct2/Context.h>
#include <openrct2/config/ConfigTypes.h>
#include <openrct2/Input.h>
#include <openrct2/interface/Cursors.h>
#include <openrct2/ui/UiContext.h>
#include <openrct2/ui/WindowManager.h>
#include <openrct2/drawing/IDrawingEngine.h>
#include <openrct2/world/Location.hpp>
#include <openrct2/scenes/title/TitleSequencePlayer.h>

#include <memory>
#include <vector>
#include <string>
#include <cstdint>

namespace OpenRCT2::Libretro
{
    class LibretroDrawingEngineFactory final : public Drawing::IDrawingEngineFactory
    {
    public:
        std::unique_ptr<Drawing::IDrawingEngine> Create(DrawingEngine type, Ui::IUiContext& uiContext) override;
    };

    class LibretroUiContext final : public Ui::IUiContext
    {
    private:
        std::unique_ptr<Ui::IWindowManager> _windowManager;
        std::shared_ptr<Drawing::IDrawingEngineFactory> _drawingEngineFactory;
        std::unique_ptr<ITitleSequencePlayer> _titleSequencePlayer;
        std::vector<Ui::Resolution> _resolutions;
        CursorState _cursorState{};
        std::vector<uint8_t> _keysState;
        std::vector<uint8_t> _keysPressed;
        TextInputSession _textInputSession{};
        bool _textInputActive = false;
        int32_t _width = 1920;
        int32_t _height = 1080;

    public:
        LibretroUiContext();
        ~LibretroUiContext() override = default;

        // Libretro-specific
        void BeginInputFrame();
        void SetScreenSize(int32_t width, int32_t height);
        void SetMousePosition(int32_t x, int32_t y);
        void SetMouseButton(int button, bool pressed);
        void AddMouseWheel(int32_t delta);
        void SetKeyState(uint16_t keycode, bool pressed);
        void SubmitTextChar(char c);
        void SubmitBackspace();

        // IUiContext
        void InitialiseScriptExtensions() override;
        void Tick() override;
        void Draw(RenderTarget& rt) override;

        void CreateWindow() override;
        void CloseWindow() override;
        void RecreateWindow() override;
        void* GetWindow() override;
        int32_t GetWidth() override;
        int32_t GetHeight() override;
        ScaleQuality GetScaleQuality() override;
        void SetFullscreenMode(Ui::FullscreenMode mode) override;
        const std::vector<Ui::Resolution>& GetFullscreenResolutions() override;
        bool HasFocus() override;
        bool IsMinimised() override;
        bool IsSteamOverlayActive() override;
        void ProcessMessages() override;
        void TriggerResize() override;

        void ShowMessageBox(const std::string& message) override;
        int32_t ShowMessageBox(const std::string& title, const std::string& message, const std::vector<std::string>& buttons) override;
        bool HasMenuSupport() override;
        int32_t ShowMenuDialog(const std::vector<std::string>& options, const std::string& title, const std::string& text) override;
        void OpenFolder(const std::string& path) override;
        void OpenURL(const std::string& url) override;
        std::string ShowFileDialog(const Ui::FileDialogDesc& desc) override;
        std::string ShowDirectoryDialog(const std::string& title) override;
        bool HasFilePicker() const override;

        const CursorState* GetCursorState() override;
        CursorID GetCursor() override;
        void SetCursor(CursorID cursor) override;
        void SetCursorScale(uint8_t scale) override;
        void SetCursorVisible(bool value) override;
        ScreenCoordsXY GetCursorPosition() override;
        void SetCursorPosition(const ScreenCoordsXY& pos) override;
        void SetCursorTrap(bool value) override;
        const uint8_t* GetKeysState() override;
        const uint8_t* GetKeysPressed() override;
        void SetKeysPressed(uint32_t keysym, uint8_t scancode) override;

        std::shared_ptr<Drawing::IDrawingEngineFactory> GetDrawingEngineFactory() override;
        void DrawWeatherAnimation(Drawing::IWeatherDrawer* weatherDrawer, RenderTarget& rt, Drawing::DrawWeatherFunc drawFunc) override;

        bool IsTextInputActive() override;
        TextInputSession* StartTextInput(u8string& buffer, size_t maxLength) override;
        void StopTextInput() override;

        Ui::IWindowManager* GetWindowManager() override;
        bool SetClipboardText(const utf8* target) override;
        ITitleSequencePlayer* GetTitleSequencePlayer() override;
    };

    LibretroUiContext* GetLibretroUiContext();
    std::unique_ptr<Ui::IUiContext> CreateLibretroUiContext();

} // namespace OpenRCT2::Libretro
