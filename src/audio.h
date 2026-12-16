// audio.h - Port of Net Lizard class `x` (AudioPlayer) with WAV PCM decoding.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace c3d {

struct AudioClip {
    // Interleaved 48kHz 16-bit stereo samples (L, R, L, R, ...).
    std::vector<int16_t> pcm48kStereo;
    bool loaded = false;
};

class AudioPlayer {
public:
    static AudioPlayer& instance();

    // Decode RIFF PCM WAV bytes (8/16-bit, mono/stereo, any rate) into 48kHz stereo PCM.
    static bool decodeWav48kStereo(const std::vector<uint8_t>& raw, AudioClip& out);

    // x.a() / x.b() -> initialize sound slots and preload /1.wav .. /<N>.wav.
    void init(int maxSlots = 7);
    void shutdown();

    // x.a(String, int) -> load a specific slot from resource path.
    bool loadSlot(int slot, const std::string& resourceName);

    // x.b(int) / x.c(int) / x.a(int, boolean) -> play clip.
    void play(int slot, int loopCount = 1);
    void stop(int slot);
    void stopAll();

    // x.c() / r -> set volume 0..100.
    void setVolume(int level);
    int volume() const { return volume_; }

    // Background MIDI music playback (`mm.mid`, `mm0.mid`..`mm2.mid`).
    bool playMusic(const std::string& resourceName, bool loop = true);
    void stopMusic();
    void setMusicEnabled(bool enabled);
    bool isMusicEnabled() const { return musicEnabled_; }
    const std::string& currentMusic() const { return currentMusic_; }

    bool isSlotLoaded(int slot) const;

private:
    std::vector<AudioClip> slots_;
    int volume_ = 100;
    int currentSlot_ = -1;
    bool musicEnabled_ = true;
    std::string currentMusic_;
};

}  // namespace c3d
