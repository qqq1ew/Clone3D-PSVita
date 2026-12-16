// midi_synth.h - Standard MIDI File (SMF) parser and 48kHz wavetable synthesizer.
#pragma once

#include <cstdint>
#include <vector>

namespace c3d {

struct MidiEvent {
    double ms = 0.0;
    uint32_t msg = 0;
};

struct MidiSequence {
    std::vector<MidiEvent> events;
    double lengthMs = 0.0;
};

// Parses a standard SMF (.mid) file into flattened millisecond-timed channel events.
bool parseSmfMidi(const std::vector<uint8_t>& raw, MidiSequence& out);

class MidiSynth {
public:
    static constexpr int kSampleRate = 48000;
    static constexpr int kMaxVoices = 24;
    static constexpr int kWaveCount = 8;
    static constexpr int kWaveSize = 256;

    static MidiSynth& instance();

    void init();

    // Caller must hold platform::audioLock() when calling mutators below.
    void setTrack(MidiSequence seq, bool loop);
    void setPaused(bool paused);
    void stop();
    bool hasTrack() const { return loaded_; }
    bool isPlaying() const { return loaded_ && !paused_; }

    // Called inside the audio mixer thread (under platform audio lock).
    void mixStereo48k(int32_t* accumStereo, int frames, int volPercent);

private:
    struct Channel {
        int program = 0;
        int volume = 100;
        int expression = 127;
        int bend = 8192;
        bool pedal = false;
    };

    struct Voice {
        int ch = 0;
        int key = 0;
        int velocity = 0;
        int shape = 0;
        int envelope = 0;
        int age = 0;
        bool off = false;
        bool held = false;
        uint32_t phase = 0;
        uint32_t speed = 0;
    };

    MidiSynth() = default;

    void resetNotes();
    uint32_t bentStep(int key, int bend) const;
    void handleMessage(uint32_t msg);
    void updateEventTime();
    void mixSpan(int32_t* sums, int count);

    bool initialized_ = false;
    bool loaded_ = false;
    bool paused_ = false;
    bool loop_ = true;

    MidiSequence seq_;
    size_t nextEvent_ = 0;
    int64_t posSample_ = 0;
    int64_t eventSample_ = 0;
    int64_t lengthSamples_ = 0;

    Channel channels_[16]{};
    Voice voices_[kMaxVoices]{};
    uint32_t noise_ = 1;

    int16_t wave_[kWaveCount][kWaveSize]{};
    uint32_t step_[128]{};
};

}  // namespace c3d
