/*****************************************************************************
 * Copyright (c) 2014-2025 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "LibretroDrawingEngine.h"

#include <openrct2/drawing/Drawing.h>
#include <openrct2/config/Config.h>
#include <cstring>

namespace OpenRCT2::Libretro
{
    LibretroDrawingEngine::LibretroDrawingEngine(Ui::IUiContext& uiContext)
        : X8DrawingEngine(uiContext)
        , _uiContext(uiContext)
    {
    }

    void LibretroDrawingEngine::Initialise()
    {
        X8DrawingEngine::Initialise();
    }

    void LibretroDrawingEngine::Resize(uint32_t width, uint32_t height)
    {
        X8DrawingEngine::Resize(width, height);
        _framebuffer.resize(width * height);
        _paletteChanged = true;
    }

    void LibretroDrawingEngine::SetPalette(const Drawing::GamePalette& palette)
    {
        X8DrawingEngine::SetPalette(palette);
        _palette = palette;
        _paletteChanged = true;
    }

    void LibretroDrawingEngine::EndDraw()
    {
        X8DrawingEngine::EndDraw();
        ConvertPaletteToRGBA();
    }

    void LibretroDrawingEngine::PaintWeather()
    {
    }

    std::string LibretroDrawingEngine::Screenshot()
    {
        return {};
    }

    const uint32_t* LibretroDrawingEngine::GetFramebuffer() const
    {
        return _framebuffer.data();
    }

    size_t LibretroDrawingEngine::GetFramebufferPitch() const
    {
        return _width * sizeof(uint32_t);
    }

    uint32_t LibretroDrawingEngine::GetFramebufferWidth() const
    {
        return _width;
    }

    uint32_t LibretroDrawingEngine::GetFramebufferHeight() const
    {
        return _height;
    }

    void LibretroDrawingEngine::ConvertPaletteToRGBA()
    {
        if (_bits == nullptr || _width == 0 || _height == 0)
            return;

        const size_t pixelCount = static_cast<size_t>(_width) * _height;
        if (_framebuffer.size() != pixelCount)
        {
            _framebuffer.resize(pixelCount);
        }

        // Convert 8-bit indexed colour to XRGB8888
        for (size_t i = 0; i < pixelCount; i++)
        {
            uint8_t paletteIndex = _bits[i];
            const auto& colour = _palette[paletteIndex];
            // XRGB8888 format: 0x00RRGGBB
            _framebuffer[i] = (static_cast<uint32_t>(colour.Red) << 16) |
                              (static_cast<uint32_t>(colour.Green) << 8) |
                              (static_cast<uint32_t>(colour.Blue));
        }
    }

    std::unique_ptr<Drawing::IDrawingEngine> CreateLibretroDrawingEngine(Ui::IUiContext& uiContext)
    {
        return std::make_unique<LibretroDrawingEngine>(uiContext);
    }

} // namespace OpenRCT2::Libretro
