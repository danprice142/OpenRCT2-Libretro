/*****************************************************************************
 * Copyright (c) 2014-2025 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include <openrct2/audio/AudioSource.h>
#include <openrct2/core/IStream.hpp>
#include <memory>
#include <vector>
#include <cstdint>

namespace OpenRCT2::Libretro
{
    // Audio format for decoded PCM data - target format is 16-bit stereo 44100Hz
    struct AudioFormat
    {
        int32_t freq = 44100;
        int32_t channels = 2;
        int32_t bytesPerSample = 2; // 16-bit

        int32_t GetBytesPerSecond() const
        {
            return freq * channels * bytesPerSample;
        }
    };

    // Simple PCM audio source for libretro - stores decoded audio in memory
    class LibretroAudioSource : public Audio::IAudioSource
    {
    private:
        bool _released = false;
        AudioFormat _format;
        std::vector<uint8_t> _pcmData;

    public:
        LibretroAudioSource() = default;
        LibretroAudioSource(AudioFormat format, std::vector<uint8_t> pcmData);
        virtual ~LibretroAudioSource() = default;

        void Release() override { _released = true; }
        bool IsReleased() const override { return _released; }
        int32_t GetBytesPerSecond() const override { return _format.GetBytesPerSecond(); }
        uint64_t GetLength() const override { return _pcmData.size(); }
        size_t Read(void* dst, uint64_t offset, size_t len) override;

        const AudioFormat& GetFormat() const { return _format; }
        AudioFormat& GetFormat() { return _format; }
        std::vector<uint8_t>& GetPcmData() { return _pcmData; }
    };

    // Create audio source from WAV data (PCM only, no compression)
    std::unique_ptr<LibretroAudioSource> CreateWavAudioSource(IStream* stream);

    // Create audio source from CSS sound bank at given index
    std::unique_ptr<LibretroAudioSource> CreateCssAudioSource(IStream* stream, uint32_t index);

} // namespace OpenRCT2::Libretro
