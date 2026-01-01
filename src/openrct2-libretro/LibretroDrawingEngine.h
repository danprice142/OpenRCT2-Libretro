/*****************************************************************************
 * Copyright (c) 2014-2025 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include <openrct2/drawing/X8DrawingEngine.h>
#include <openrct2/ui/UiContext.h>
#include <memory>
#include <vector>

namespace OpenRCT2::Libretro
{
    class LibretroDrawingEngine final : public Drawing::X8DrawingEngine
    {
    private:
        Ui::IUiContext& _uiContext;
        std::vector<uint32_t> _framebuffer;
        Drawing::GamePalette _palette;
        bool _paletteChanged = true;

    public:
        explicit LibretroDrawingEngine(Ui::IUiContext& uiContext);
        ~LibretroDrawingEngine() override = default;

        void Initialise() override;
        void Resize(uint32_t width, uint32_t height) override;
        void SetPalette(const Drawing::GamePalette& palette) override;
        void EndDraw() override;
        void PaintWeather() override;
        std::string Screenshot() override;

        // Libretro-specific
        const uint32_t* GetFramebuffer() const;
        size_t GetFramebufferPitch() const;
        uint32_t GetFramebufferWidth() const;
        uint32_t GetFramebufferHeight() const;

    private:
        void ConvertPaletteToRGBA();
    };

    std::unique_ptr<Drawing::IDrawingEngine> CreateLibretroDrawingEngine(Ui::IUiContext& uiContext);

} // namespace OpenRCT2::Libretro
