/*****************************************************************************
 * Copyright (c) 2014-2025 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "LibretroAudioSource.h"

#include <cstring>
#include <algorithm>
#include <cmath>

namespace OpenRCT2::Libretro
{

    static int16_t ReadPcmSample(const uint8_t* data, size_t sampleIndex, int32_t bytesPerSample)
    {
        if (bytesPerSample == 1)
        {
            int32_t v = static_cast<int32_t>(data[sampleIndex]) - 128;
            return static_cast<int16_t>(v << 8);
        }
        if (bytesPerSample == 2)
        {
            const int16_t* s = reinterpret_cast<const int16_t*>(data);
            return s[sampleIndex];
        }
        return 0;
    }

    static std::vector<uint8_t> ConvertToStereo44100(
        const std::vector<uint8_t>& inPcm, int32_t inRate, int32_t inChannels, int32_t inBytesPerSample)
    {
        if (inRate <= 0 || (inChannels != 1 && inChannels != 2))
            return {};
        if (inBytesPerSample != 1 && inBytesPerSample != 2)
            return {};

        const size_t inFrames = inPcm.size() / static_cast<size_t>(inChannels * inBytesPerSample);
        if (inFrames == 0)
            return {};

        constexpr int32_t outRate = 44100;
        const size_t outFrames = static_cast<size_t>(std::llround(static_cast<double>(inFrames) * outRate / inRate));
        if (outFrames == 0)
            return {};

        std::vector<int16_t> out;
        out.resize(outFrames * 2);

        const double step = static_cast<double>(inRate) / outRate;
        for (size_t of = 0; of < outFrames; of++)
        {
            const double inPos = static_cast<double>(of) * step;
            size_t i0 = static_cast<size_t>(std::floor(inPos));
            if (i0 >= inFrames)
                i0 = inFrames - 1;
            size_t i1 = i0 + 1;
            if (i1 >= inFrames)
                i1 = inFrames - 1;

            const double frac = inPos - static_cast<double>(i0);

            const auto* inBytes = inPcm.data();
            const size_t base0 = i0 * static_cast<size_t>(inChannels);
            const size_t base1 = i1 * static_cast<size_t>(inChannels);

            int16_t l0 = ReadPcmSample(inBytes, base0 + 0, inBytesPerSample);
            int16_t l1 = ReadPcmSample(inBytes, base1 + 0, inBytesPerSample);
            int16_t r0 = (inChannels == 2) ? ReadPcmSample(inBytes, base0 + 1, inBytesPerSample) : l0;
            int16_t r1 = (inChannels == 2) ? ReadPcmSample(inBytes, base1 + 1, inBytesPerSample) : l1;

            const int32_t lf = static_cast<int32_t>(std::llround(static_cast<double>(l0) * (1.0 - frac) + static_cast<double>(l1) * frac));
            const int32_t rf = static_cast<int32_t>(std::llround(static_cast<double>(r0) * (1.0 - frac) + static_cast<double>(r1) * frac));

            out[of * 2 + 0] = static_cast<int16_t>(std::clamp(lf, -32768, 32767));
            out[of * 2 + 1] = static_cast<int16_t>(std::clamp(rf, -32768, 32767));
        }

        std::vector<uint8_t> outBytes;
        outBytes.resize(out.size() * sizeof(int16_t));
        std::memcpy(outBytes.data(), out.data(), outBytes.size());
        return outBytes;
    }
    LibretroAudioSource::LibretroAudioSource(AudioFormat format, std::vector<uint8_t> pcmData)
        : _format(format), _pcmData(std::move(pcmData))
    {
    }

    size_t LibretroAudioSource::Read(void* dst, uint64_t offset, size_t len)
    {
        if (_released || offset >= _pcmData.size())
            return 0;

        size_t available = _pcmData.size() - static_cast<size_t>(offset);
        size_t toRead = std::min(len, available);
        std::memcpy(dst, _pcmData.data() + offset, toRead);
        return toRead;
    }

    // WAV file structures
    #pragma pack(push, 1)
    struct WavHeader
    {
        char riff[4];           // "RIFF"
        uint32_t fileSize;
        char wave[4];           // "WAVE"
    };

    struct WavChunkHeader
    {
        char id[4];
        uint32_t size;
    };

    struct WavFmtChunk
    {
        uint16_t audioFormat;
        uint16_t numChannels;
        uint32_t sampleRate;
        uint32_t byteRate;
        uint16_t blockAlign;
        uint16_t bitsPerSample;
    };
    #pragma pack(pop)

    std::unique_ptr<LibretroAudioSource> CreateWavAudioSource(IStream* stream)
    {
        try
        {
            auto source = std::make_unique<LibretroAudioSource>();

            // Read WAV header
            WavHeader header;
            if (stream->TryRead(&header, sizeof(header)) != sizeof(header))
            {
                return nullptr;
            }

            if (std::memcmp(header.riff, "RIFF", 4) != 0 || std::memcmp(header.wave, "WAVE", 4) != 0)
            {
                return nullptr;
            }

            WavFmtChunk fmt{};
            bool foundFmt = false;
            bool foundData = false;

            // Parse chunks
            while (!foundData)
            {
                WavChunkHeader chunk;
                if (stream->TryRead(&chunk, sizeof(chunk)) != sizeof(chunk))
                    break;

                if (std::memcmp(chunk.id, "fmt ", 4) == 0)
                {
                    if (stream->TryRead(&fmt, std::min<uint32_t>(chunk.size, sizeof(fmt))) < sizeof(WavFmtChunk))
                    {
                        return nullptr;
                    }

                    // Skip any extra format bytes
                    if (chunk.size > sizeof(WavFmtChunk))
                        stream->Seek(chunk.size - sizeof(WavFmtChunk), SEEK_CUR);

                    foundFmt = true;
                }
                else if (std::memcmp(chunk.id, "data", 4) == 0)
                {
                    if (!foundFmt)
                    {
                        return nullptr;
                    }

                    if (chunk.size > 500 * 1024)
                    {
                        return nullptr;
                    }

                    // Read PCM data
                    source->GetPcmData().resize(chunk.size);
                    if (stream->TryRead(source->GetPcmData().data(), chunk.size) != chunk.size)
                    {
                        return nullptr;
                    }

                    foundData = true;
                }
                else
                {
                    // Skip unknown chunk
                    stream->Seek(chunk.size, SEEK_CUR);
                }
            }

            if (!foundFmt || !foundData)
            {
                return nullptr;
            }

            if (fmt.audioFormat != 1)
            {
                return nullptr;
            }

            source->GetFormat().freq = fmt.sampleRate;
            source->GetFormat().channels = fmt.numChannels;
            source->GetFormat().bytesPerSample = fmt.bitsPerSample / 8;

            const auto converted = ConvertToStereo44100(
                source->GetPcmData(),
                source->GetFormat().freq,
                source->GetFormat().channels,
                source->GetFormat().bytesPerSample);
            if (converted.empty())
            {
                return nullptr;
            }

            source->GetPcmData() = converted;
            source->GetFormat().freq = 44100;
            source->GetFormat().channels = 2;
            source->GetFormat().bytesPerSample = 2;

            return source;
        }
        catch (...)
        {
            return nullptr;
        }
    }

    // CSS sound bank format (RCT1/RCT2 sound effects)
    std::unique_ptr<LibretroAudioSource> CreateCssAudioSource(IStream* stream, uint32_t index)
    {
        try
        {
            uint32_t numSounds = stream->ReadValue<uint32_t>();

            if (index >= numSounds)
            {
                return nullptr;
            }

            stream->Seek(index * 4, SEEK_CUR);
            uint32_t pcmOffset = stream->ReadValue<uint32_t>();

            if (pcmOffset > stream->GetLength())
            {
                return nullptr;
            }

            // Seek to the PCM data
            stream->SetPosition(pcmOffset);

            uint32_t pcmLength = stream->ReadValue<uint32_t>();

            if (pcmLength > 50 * 1024 * 1024)
            {
                return nullptr;
            }

            // Skip encoding field (2 bytes)
            stream->Seek(2, SEEK_CUR);

            uint16_t channels = stream->ReadValue<uint16_t>();
            uint32_t sampleRate = stream->ReadValue<uint32_t>();

            // Skip byterate (4 bytes) and blockalign (2 bytes)
            stream->Seek(6, SEEK_CUR);

            uint16_t bitsPerSample = stream->ReadValue<uint16_t>();

            stream->Seek(2, SEEK_CUR);

            // Read PCM data
            std::vector<uint8_t> pcmData(pcmLength);
            if (stream->TryRead(pcmData.data(), pcmLength) != pcmLength)
            {
                return nullptr;
            }

            AudioFormat format;
            format.freq = sampleRate;
            format.channels = channels;
            format.bytesPerSample = bitsPerSample / 8;

            auto converted = ConvertToStereo44100(pcmData, format.freq, format.channels, format.bytesPerSample);
            if (converted.empty())
            {
                return nullptr;
            }

            format.freq = 44100;
            format.channels = 2;
            format.bytesPerSample = 2;

            return std::make_unique<LibretroAudioSource>(format, std::move(converted));
        }
        catch (...)
        {
            return nullptr;
        }
    }

} // namespace OpenRCT2::Libretro
