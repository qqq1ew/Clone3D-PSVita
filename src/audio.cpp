// audio.cpp - Port of Net Lizard class `x` (AudioPlayer) and WAV resampler.
#include "audio.h"
#include "midi_synth.h"
#include "platform_vita.h"
#include "resource_manager.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace c3d {

namespace {

constexpr uint32_t kTargetRate = 48000;

uint16_t readU16LE(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

uint32_t readU32LE(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

}  // namespace

AudioPlayer& AudioPlayer::instance() {
    static AudioPlayer inst;
    return inst;
}

bool AudioPlayer::decodeWav48kStereo(const std::vector<uint8_t>& raw, AudioClip& out) {
    out.pcm48kStereo.clear();
    out.loaded = false;
    if (raw.size() < 44) return false;

    const uint8_t* p = raw.data();
    if (std::memcmp(p, "RIFF", 4) != 0 || std::memcmp(p + 8, "WAVE", 4) != 0) {
        return false;
    }

    uint16_t audioFormat = 0;
    uint16_t channels = 0;
    uint32_t sampleRate = 0;
    uint16_t bitsPerSample = 0;
    const uint8_t* pcmData = nullptr;
    uint32_t pcmBytes = 0;

    size_t off = 12;
    while (off + 8 <= raw.size()) {
        uint32_t chunkId = readU32LE(p + off);
        uint32_t chunkSize = readU32LE(p + off + 4);
        size_t payload = off + 8;
        if (payload + chunkSize > raw.size()) {
            chunkSize = static_cast<uint32_t>(raw.size() - payload);
        }
        if (chunkId == 0x20746D66u && chunkSize >= 16) {  // "fmt "
            audioFormat = readU16LE(p + payload + 0);
            channels = readU16LE(p + payload + 2);
            sampleRate = readU32LE(p + payload + 4);
            bitsPerSample = readU16LE(p + payload + 14);
        } else if (chunkId == 0x61746164u) {  // "data"
            pcmData = p + payload;
            pcmBytes = chunkSize;
            break;
        }
        off = payload + chunkSize + (chunkSize & 1u);
    }

    if (audioFormat != 1 || (channels != 1 && channels != 2) ||
        (bitsPerSample != 8 && bitsPerSample != 16) || sampleRate == 0 || !pcmData || pcmBytes == 0) {
        return false;
    }

    const size_t bytesPerFrame = static_cast<size_t>(channels) * (bitsPerSample / 8);
    const size_t srcFrames = pcmBytes / bytesPerFrame;
    if (srcFrames == 0) return false;

    auto sampleAt = [&](size_t frame, uint16_t ch) -> int32_t {
        if (frame >= srcFrames) frame = srcFrames - 1;
        uint16_t c = (ch < channels) ? ch : 0;
        size_t idx = frame * bytesPerFrame + static_cast<size_t>(c) * (bitsPerSample / 8);
        if (bitsPerSample == 8) {
            return (static_cast<int32_t>(pcmData[idx]) - 128) << 8;
        }
        uint16_t u = readU16LE(pcmData + idx);
        return static_cast<int16_t>(u);
    };

    const size_t dstFrames = static_cast<size_t>((static_cast<uint64_t>(srcFrames) * kTargetRate) / sampleRate);
    if (dstFrames == 0) return false;

    out.pcm48kStereo.resize(dstFrames * 2);
    for (size_t i = 0; i < dstFrames; ++i) {
        uint64_t posFixed = (static_cast<uint64_t>(i) * sampleRate << 16) / kTargetRate;
        size_t f0 = static_cast<size_t>(posFixed >> 16);
        size_t f1 = (f0 + 1 < srcFrames) ? (f0 + 1) : f0;
        int32_t frac = static_cast<int32_t>(posFixed & 0xFFFFu);

        int32_t l0 = sampleAt(f0, 0);
        int32_t l1 = sampleAt(f1, 0);
        int32_t l = l0 + (((l1 - l0) * frac) >> 16);

        int32_t r = l;
        if (channels == 2) {
            int32_t r0 = sampleAt(f0, 1);
            int32_t r1 = sampleAt(f1, 1);
            r = r0 + (((r1 - r0) * frac) >> 16);
        }

        out.pcm48kStereo[i * 2 + 0] = static_cast<int16_t>(std::clamp<int32_t>(l, -32768, 32767));
        out.pcm48kStereo[i * 2 + 1] = static_cast<int16_t>(std::clamp<int32_t>(r, -32768, 32767));
    }

    out.loaded = true;
    return true;
}

void AudioPlayer::init(int maxSlots) {
    slots_.assign(static_cast<size_t>(std::max(1, maxSlots)), AudioClip{});
    for (int i = 0; i < static_cast<int>(slots_.size()); ++i) {
        char nameBuf[32];
        std::snprintf(nameBuf, sizeof(nameBuf), "%d.wav", i);
        loadSlot(i, nameBuf);
    }
}

void AudioPlayer::shutdown() {
    stopMusic();
    stopAll();
    slots_.clear();
}

bool AudioPlayer::loadSlot(int slot, const std::string& resourceName) {
    if (slot < 0 || slot >= static_cast<int>(slots_.size())) return false;
    std::vector<uint8_t> raw;
    if (!ResourceManager::instance().loadRawBytes(resourceName, raw)) {
        return false;
    }
    AudioClip clip;
    if (!decodeWav48kStereo(raw, clip)) {
        return false;
    }
    slots_[static_cast<size_t>(slot)] = std::move(clip);
    return true;
}

void AudioPlayer::play(int slot, int loopCount) {
    if (slot < 0 || slot >= static_cast<int>(slots_.size())) return;
    const AudioClip& clip = slots_[static_cast<size_t>(slot)];
    if (!clip.loaded || clip.pcm48kStereo.empty()) return;
    currentSlot_ = slot;
    platform::audioPlay(slot, clip.pcm48kStereo.data(), clip.pcm48kStereo.size(), loopCount);
}

void AudioPlayer::stop(int slot) {
    platform::audioStop(slot);
}

void AudioPlayer::stopAll() {
    platform::audioStopAll();
    currentSlot_ = -1;
}

void AudioPlayer::setVolume(int level) {
    volume_ = std::clamp(level, 0, 100);
    platform::audioSetVolume(volume_);
}

bool AudioPlayer::isSlotLoaded(int slot) const {
    if (slot < 0 || slot >= static_cast<int>(slots_.size())) return false;
    return slots_[static_cast<size_t>(slot)].loaded;
}

bool AudioPlayer::playMusic(const std::string& resourceName, bool loop) {
    if (resourceName.empty()) return false;
    if (currentMusic_ == resourceName && MidiSynth::instance().hasTrack()) {
        platform::audioLock();
        MidiSynth::instance().setPaused(!musicEnabled_);
        platform::audioUnlock();
        return true;
    }

    std::vector<uint8_t> raw;
    if (!ResourceManager::instance().loadRawBytes(resourceName, raw)) {
        platform::audioLog("audio: music not found: %s", resourceName.c_str());
        return false;
    }

    MidiSequence seq;
    if (!parseSmfMidi(raw, seq)) {
        platform::audioLog("audio: invalid MIDI: %s (%u bytes)",
                           resourceName.c_str(), static_cast<unsigned>(raw.size()));
        return false;
    }

    const unsigned evCount = static_cast<unsigned>(seq.events.size());
    const double lenMs = seq.lengthMs;
    platform::audioLock();
    MidiSynth::instance().setTrack(std::move(seq), loop);
    MidiSynth::instance().setPaused(!musicEnabled_);
    platform::audioUnlock();

    currentMusic_ = resourceName;
    platform::audioLog("audio: playing MIDI %s (events=%u, len=%.0fms, enabled=%d)",
                       resourceName.c_str(), evCount, lenMs, musicEnabled_ ? 1 : 0);
    return true;
}

void AudioPlayer::stopMusic() {
    platform::audioLock();
    MidiSynth::instance().stop();
    platform::audioUnlock();
    currentMusic_.clear();
}

void AudioPlayer::setMusicEnabled(bool enabled) {
    musicEnabled_ = enabled;
    platform::audioLock();
    MidiSynth::instance().setPaused(!musicEnabled_);
    platform::audioUnlock();
}

}  // namespace c3d
