/*****************************************************************************
 * Copyright (c) 2014-2025 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "LibretroAudioContext.h"
#include "LibretroAudioSource.h"

#include <openrct2/audio/AudioSource.h>
#include <openrct2/config/Config.h>
#include <cstring>
#include <algorithm>
#include <cmath>

namespace OpenRCT2::Libretro
{
    // LibretroAudioChannel implementation
    void LibretroAudioChannel::Play(Audio::IAudioSource* source, int32_t loop)
    {
        _source = source;
        _loop = loop;
        _done = false;
        _stopping = false;
        _offset = 0;
    }

    void LibretroAudioChannel::Stop()
    {
        _stopping = true;
    }

    void LibretroAudioChannel::SetVolume(int32_t volume)
    {
        _volume = volume;
        float vol = static_cast<float>(volume) / Audio::kMixerVolumeMax;
        _volumeL = vol * (1.0f - std::max(0.0f, _pan));
        _volumeR = vol * (1.0f + std::min(0.0f, _pan));
    }

    void LibretroAudioChannel::SetPan(float pan)
    {
        _pan = std::clamp(pan, -1.0f, 1.0f);
        float vol = static_cast<float>(_volume) / Audio::kMixerVolumeMax;
        _volumeL = vol * (1.0f - std::max(0.0f, _pan));
        _volumeR = vol * (1.0f + std::min(0.0f, _pan));
    }

    void LibretroAudioChannel::UpdateOldVolume()
    {
        _oldVolume = _volume;
        _oldVolumeL = _volumeL;
        _oldVolumeR = _volumeR;
    }

    size_t LibretroAudioChannel::Read(void* buffer, size_t len)
    {
        if (_source == nullptr || _done)
            return 0;

        size_t bytesRead = 0;
        auto* dst = static_cast<uint8_t*>(buffer);

        while (bytesRead < len && !_done)
        {
            size_t toRead = len - bytesRead;
            size_t read = _source->Read(dst + bytesRead, _offset, toRead);

            if (read == 0)
            {
                // End of source
                if (_loop == 0)
                {
                    _done = true;
                }
                else
                {
                    if (_loop > 0)
                        _loop--;
                    _offset = 0;
                }
            }
            else
            {
                _offset += read;
                bytesRead += read;
            }
        }

        return bytesRead;
    }

    // LibretroAudioMixer implementation
    LibretroAudioMixer::LibretroAudioMixer()
    {
        _mixBuffer.resize(4096 * 2); // Stereo buffer
    }

    void LibretroAudioMixer::Init(const char* device)
    {
        // No device initialization needed for libretro
    }

    void LibretroAudioMixer::Close()
    {
        std::lock_guard<std::recursive_mutex> lock(_mutex);
        _channels.clear();
    }

    void LibretroAudioMixer::Lock()
    {
        _mutex.lock();
    }

    void LibretroAudioMixer::Unlock()
    {
        _mutex.unlock();
    }

    // Track sound play count for diagnostics
    static int g_soundPlayCount = 0;

    std::shared_ptr<Audio::IAudioChannel> LibretroAudioMixer::Play(Audio::IAudioSource* source, int32_t loop, bool deleteondone)
    {
        std::lock_guard<std::recursive_mutex> lock(_mutex);

        auto channel = std::make_shared<LibretroAudioChannel>();
        channel->Play(source, loop);
        channel->SetDeleteOnDone(deleteondone);
        _channels.push_back(channel);

        g_soundPlayCount++;

        return channel;
    }

    int GetSoundPlayCount() { return g_soundPlayCount; }

    void LibretroAudioMixer::SetVolume(float volume)
    {
        _volume = std::clamp(volume, 0.0f, 1.0f);
    }

    void LibretroAudioMixer::SetSampleRate(uint32_t sampleRate)
    {
        _sampleRate = sampleRate;
    }

    size_t LibretroAudioMixer::GetMixedAudio(int16_t* buffer, size_t frames)
    {
        if (_paused || !Config::Get().sound.masterSoundEnabled)
        {
            std::memset(buffer, 0, frames * 2 * sizeof(int16_t));
            return frames;
        }

        std::lock_guard<std::recursive_mutex> lock(_mutex);

        // Clear output buffer
        std::memset(buffer, 0, frames * 2 * sizeof(int16_t));

        // Ensure mix buffer is large enough
        size_t bytesNeeded = frames * 2 * sizeof(int16_t);
        if (_mixBuffer.size() < frames * 2)
        {
            _mixBuffer.resize(frames * 2);
        }

        // Mix all active channels
        auto it = _channels.begin();
        while (it != _channels.end())
        {
            auto& channel = *it;

            if (channel->IsDone() || channel->IsStopping())
            {
                channel->SetDone(true);
                if (channel->DeleteOnDone())
                {
                    it = _channels.erase(it);
                    continue;
                }
            }

            if (!channel->IsDone())
            {
                // Read audio from channel
                size_t bytesRead = channel->Read(_mixBuffer.data(), bytesNeeded);

                if (bytesRead > 0)
                {
                    // Mix into output buffer with volume.
                    // Note: channel->GetVolume() is 0..kMixerVolumeMax; using it directly would massively amplify and clip.
                    // Use the already-normalized pan-aware per-channel gains instead.
                    const float master = (Config::Get().sound.masterVolume / 100.0f);
                    const float baseGain = _volume * master;
                    const float gainL = channel->GetVolumeL() * baseGain;
                    const float gainR = channel->GetVolumeR() * baseGain;

                    const size_t framesRead = bytesRead / (2 * sizeof(int16_t));
                    const size_t mixFrames = std::min(framesRead, frames);
                    for (size_t f = 0; f < mixFrames; f++)
                    {
                        const size_t li = f * 2 + 0;
                        const size_t ri = f * 2 + 1;

                        const int32_t mixedL = buffer[li] + static_cast<int32_t>(static_cast<float>(_mixBuffer[li]) * gainL);
                        const int32_t mixedR = buffer[ri] + static_cast<int32_t>(static_cast<float>(_mixBuffer[ri]) * gainR);

                        buffer[li] = static_cast<int16_t>(std::clamp(mixedL, -32768, 32767));
                        buffer[ri] = static_cast<int16_t>(std::clamp(mixedR, -32768, 32767));
                    }
                }
            }

            ++it;
        }

        return frames;
    }

    // LibretroAudioContext implementation
    LibretroAudioContext::LibretroAudioContext()
        : _mixer(new LibretroAudioMixer())
    {
        _devices.push_back("Libretro Audio");
    }

    LibretroAudioContext::~LibretroAudioContext()
    {
        delete _mixer;
    }

    Audio::IAudioMixer* LibretroAudioContext::GetMixer()
    {
        return _mixer;
    }

    std::vector<std::string> LibretroAudioContext::GetOutputDevices()
    {
        return _devices;
    }

    void LibretroAudioContext::SetOutputDevice(const std::string& deviceName)
    {
    }

    Audio::IAudioSource* LibretroAudioContext::CreateStreamFromCSS(std::unique_ptr<IStream> stream, uint32_t index)
    {
        if (!stream)
            return nullptr;

        try
        {
            auto source = CreateCssAudioSource(stream.get(), index);
            if (!source)
                return nullptr;

            return AddSource(std::move(source));
        }
        catch (...)
        {
            return nullptr;
        }
    }

    Audio::IAudioSource* LibretroAudioContext::CreateStreamFromWAV(std::unique_ptr<IStream> stream)
    {
        if (!stream)
            return nullptr;

        try
        {
            auto source = CreateWavAudioSource(stream.get());
            if (!source)
                return nullptr;

            return AddSource(std::move(source));
        }
        catch (...)
        {
            return nullptr;
        }
    }

    Audio::IAudioSource* LibretroAudioContext::AddSource(std::unique_ptr<Audio::IAudioSource> source)
    {
        auto* ptr = source.get();
        _sources.push_back(std::move(source));
        return ptr;
    }

    void LibretroAudioContext::StartTitleMusic()
    {
    }

    void LibretroAudioContext::ToggleAllSounds()
    {
    }

    void LibretroAudioContext::PauseSounds()
    {
    }

    void LibretroAudioContext::UnpauseSounds()
    {
    }

    void LibretroAudioContext::StopAll()
    {
    }

    void LibretroAudioContext::StopCrowdSound()
    {
    }

    void LibretroAudioContext::StopRideMusic()
    {
    }

    void LibretroAudioContext::StopTitleMusic()
    {
    }

    void LibretroAudioContext::StopVehicleSounds()
    {
    }

    LibretroAudioMixer* LibretroAudioContext::GetLibretroMixer()
    {
        return _mixer;
    }

    std::unique_ptr<Audio::IAudioContext> CreateLibretroAudioContext()
    {
        return std::make_unique<LibretroAudioContext>();
    }

} // namespace OpenRCT2::Libretro
