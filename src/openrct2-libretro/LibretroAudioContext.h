/*****************************************************************************
 * Copyright (c) 2014-2025 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include <openrct2/audio/AudioContext.h>
#include <openrct2/audio/AudioMixer.h>
#include <openrct2/audio/AudioChannel.h>
#include <openrct2/audio/AudioSource.h>
#include <memory>
#include <vector>
#include <string>
#include <mutex>
#include <list>

namespace OpenRCT2::Libretro
{
    // Simple audio channel for libretro
    class LibretroAudioChannel final : public Audio::IAudioChannel
    {
    private:
        Audio::IAudioSource* _source = nullptr;
        Audio::MixerGroup _group = Audio::MixerGroup::Sound;
        int32_t _loop = 0;
        int32_t _volume = Audio::kMixerVolumeMax;
        int32_t _oldVolume = 0;
        float _volumeL = 1.0f;
        float _volumeR = 1.0f;
        float _oldVolumeL = 0.0f;
        float _oldVolumeR = 0.0f;
        float _pan = 0.0f;
        double _rate = 1.0;
        uint64_t _offset = 0;
        bool _done = false;
        bool _stopping = false;
        bool _deleteOnDone = false;

    public:
        Audio::IAudioSource* GetSource() const override { return _source; }

        Audio::MixerGroup GetGroup() const override { return _group; }
        void SetGroup(Audio::MixerGroup group) override { _group = group; }

        double GetRate() const override { return _rate; }
        void SetRate(double rate) override { _rate = rate; }

        uint64_t GetOffset() const override { return _offset; }
        bool SetOffset(uint64_t offset) override { _offset = offset; return true; }

        int32_t GetLoop() const override { return _loop; }
        void SetLoop(int32_t value) override { _loop = value; }

        int32_t GetVolume() const override { return _volume; }
        float GetVolumeL() const override { return _volumeL; }
        float GetVolumeR() const override { return _volumeR; }
        float GetOldVolumeL() const override { return _oldVolumeL; }
        float GetOldVolumeR() const override { return _oldVolumeR; }
        int32_t GetOldVolume() const override { return _oldVolume; }
        void SetVolume(int32_t volume) override;

        float GetPan() const override { return _pan; }
        void SetPan(float pan) override;

        bool IsStopping() const override { return _stopping; }
        void SetStopping(bool value) override { _stopping = value; }

        bool IsDone() const override { return _done; }
        void SetDone(bool value) override { _done = value; }

        bool DeleteOnDone() const override { return _deleteOnDone; }
        void SetDeleteOnDone(bool value) override { _deleteOnDone = value; }

        bool IsPlaying() const override { return _source != nullptr && !_done && !_stopping; }

        void Play(Audio::IAudioSource* source, int32_t loop) override;
        void Stop() override;
        void UpdateOldVolume() override;

        size_t Read(void* dst, size_t len) override;
    };

    class LibretroAudioMixer final : public Audio::IAudioMixer
    {
    private:
        std::vector<int16_t> _mixBuffer;
        std::list<std::shared_ptr<LibretroAudioChannel>> _channels;
        std::recursive_mutex _mutex;
        uint32_t _sampleRate = 44100;
        float _volume = 1.0f;
        bool _paused = false;

    public:
        LibretroAudioMixer();
        ~LibretroAudioMixer() override = default;

        void Init(const char* device) override;
        void Close() override;
        void Lock() override;
        void Unlock() override;
        std::shared_ptr<Audio::IAudioChannel> Play(Audio::IAudioSource* source, int32_t loop, bool deleteondone) override;
        void SetVolume(float volume) override;

        // Libretro-specific
        void SetSampleRate(uint32_t sampleRate);
        size_t GetMixedAudio(int16_t* buffer, size_t frames);
        void SetPaused(bool paused) { _paused = paused; }
        uint32_t GetSampleRate() const { return _sampleRate; }
    };

    class LibretroAudioContext final : public Audio::IAudioContext
    {
    private:
        LibretroAudioMixer* _mixer;
        std::vector<std::string> _devices;
        std::vector<std::unique_ptr<Audio::IAudioSource>> _sources;

    public:
        LibretroAudioContext();
        ~LibretroAudioContext() override;

        Audio::IAudioMixer* GetMixer() override;

        std::vector<std::string> GetOutputDevices() override;
        void SetOutputDevice(const std::string& deviceName) override;

        Audio::IAudioSource* CreateStreamFromCSS(std::unique_ptr<IStream> stream, uint32_t index) override;
        Audio::IAudioSource* CreateStreamFromWAV(std::unique_ptr<IStream> stream) override;

        void StartTitleMusic() override;

        void ToggleAllSounds() override;
        void PauseSounds() override;
        void UnpauseSounds() override;

        void StopAll() override;
        void StopCrowdSound() override;
        void StopRideMusic() override;
        void StopTitleMusic() override;
        void StopVehicleSounds() override;

        // Libretro-specific
        LibretroAudioMixer* GetLibretroMixer();
        Audio::IAudioSource* AddSource(std::unique_ptr<Audio::IAudioSource> source);
    };

    std::unique_ptr<Audio::IAudioContext> CreateLibretroAudioContext();

    // Diagnostic function
    int GetSoundPlayCount();

} // namespace OpenRCT2::Libretro
