// midi_synth.cpp - Standard MIDI File (SMF) parser and 48kHz wavetable synthesizer.
#include "midi_synth.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <utility>

namespace c3d {

namespace {

constexpr double kTau = 6.283185307179586;

uint16_t readU16BE(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
}

uint32_t readU32BE(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) |
           static_cast<uint32_t>(p[3]);
}

int32_t readVarLen(const uint8_t* p, int& q, int end) {
    int32_t v = 0;
    for (int i = 0; i < 4 && q < end; ++i) {
        const uint8_t b = p[q++];
        v = (v << 7) | (b & 0x7Fu);
        if ((b & 0x80u) == 0) break;
    }
    return v;
}

}  // namespace

bool parseSmfMidi(const std::vector<uint8_t>& raw, MidiSequence& out) {
    out.events.clear();
    out.lengthMs = 0.0;
    const int n = static_cast<int>(raw.size());
    if (n < 14) return false;

    const uint8_t* p = raw.data();
    if (std::memcmp(p, "MThd", 4) != 0) return false;

    const uint32_t headerLen = readU32BE(p + 4);
    if (headerLen < 6 || headerLen > static_cast<uint32_t>(n - 8)) return false;

    const int division = static_cast<int>(readU16BE(p + 12));
    double smpteTicksPerMs = 0.0;
    if ((division & 0x8000) != 0) {
        const int fps = 256 - (division >> 8);
        const int sub = division & 0xFF;
        smpteTicksPerMs = static_cast<double>(fps * sub) / 1000.0;
        if (smpteTicksPerMs <= 0.0) return false;
    } else if (division == 0) {
        return false;
    }

    struct RawEvent {
        int64_t tick = 0;
        uint32_t msg = 0;
    };
    std::vector<RawEvent> rawEvents;
    std::vector<std::pair<int64_t, int32_t>> tempos;
    int64_t endTick = 0;

    int off = 8 + static_cast<int>(headerLen);
    while (off + 8 <= n) {
        const uint32_t chunkLen = readU32BE(p + off + 4);
        const int start = off + 8;
        const int end = static_cast<int>(std::min<int64_t>(static_cast<int64_t>(start) + chunkLen, n));
        if (std::memcmp(p + off, "MTrk", 4) == 0) {
            int q = start;
            int status = 0;
            int64_t tick = 0;
            while (q < end) {
                tick += readVarLen(p, q, end);
                if (q >= end) break;
                if ((p[q] & 0x80u) != 0) {
                    status = p[q++];
                }
                if (status == 0xFF) {
                    if (q >= end) break;
                    const int metaType = p[q++];
                    const int len = readVarLen(p, q, end);
                    if (metaType == 0x51 && len == 3 && q + 3 <= end) {
                        const int32_t usPerQn = (static_cast<int32_t>(p[q]) << 16) |
                                                (static_cast<int32_t>(p[q + 1]) << 8) |
                                                static_cast<int32_t>(p[q + 2]);
                        if (usPerQn > 0) {
                            tempos.emplace_back(tick, usPerQn);
                        }
                    }
                    q += std::min(len, end - q);
                    status = 0;
                    if (metaType == 0x2F) break;
                } else if (status == 0xF0 || status == 0xF7) {
                    const int len = readVarLen(p, q, end);
                    q += std::min(len, end - q);
                    status = 0;
                } else if (status >= 0x80) {
                    const int hi = status & 0xF0;
                    const int count = (hi == 0xC0 || hi == 0xD0) ? 1 : 2;
                    if (q + count > end) break;
                    const uint32_t msg = static_cast<uint32_t>(status) |
                                         (static_cast<uint32_t>(p[q]) << 8) |
                                         (count == 2 ? (static_cast<uint32_t>(p[q + 1]) << 16) : 0u);
                    rawEvents.push_back({tick, msg});
                    q += count;
                } else {
                    break;
                }
            }
            endTick = std::max(endTick, tick);
        }
        off = end;
    }

    if (rawEvents.empty()) return false;

    std::stable_sort(rawEvents.begin(), rawEvents.end(),
                     [](const RawEvent& a, const RawEvent& b) { return a.tick < b.tick; });
    std::stable_sort(tempos.begin(), tempos.end(),
                     [](const auto& a, const auto& b) { return a.first < b.first; });

    size_t ti = 0;
    int64_t segTick = 0;
    double segMs = 0.0;
    int32_t tempo = 500000;
    auto tickToMs = [&](int64_t tick) -> double {
        if (smpteTicksPerMs > 0.0) return static_cast<double>(tick) / smpteTicksPerMs;
        while (ti < tempos.size() && tempos[ti].first <= tick) {
            segMs += static_cast<double>(tempos[ti].first - segTick) * tempo / division / 1000.0;
            segTick = tempos[ti].first;
            tempo = tempos[ti].second;
            ++ti;
        }
        return segMs + static_cast<double>(tick - segTick) * tempo / division / 1000.0;
    };

    out.events.reserve(rawEvents.size());
    for (const RawEvent& ev : rawEvents) {
        out.events.push_back({tickToMs(ev.tick), ev.msg});
    }
    out.lengthMs = tickToMs(endTick);
    if (!out.events.empty()) {
        out.lengthMs = std::max(out.lengthMs, out.events.back().ms);
    }
    return out.lengthMs > 0.0;
}

MidiSynth& MidiSynth::instance() {
    static MidiSynth inst;
    return inst;
}

void MidiSynth::init() {
    if (initialized_) return;
    for (int i = 0; i < kWaveSize; ++i) {
        const double t = kTau * i / kWaveSize;
        const double s = std::sin(t);
        const double h2 = std::sin(2.0 * t);
        const double h3 = std::sin(3.0 * t);
        const double h5 = std::sin(5.0 * t);
        const double shapes[kWaveCount] = {
            s * 0.75 + h2 * 0.18 + h3 * 0.07,
            s,
            s * 0.65 + h3 * 0.25 + h5 * 0.10,
            s * 0.60 + h2 * 0.24 + h3 * 0.16,
            s * 0.55 + h2 * 0.27 + h3 * 0.10 + h5 * 0.08,
            s * 0.70 + h5 * 0.30,
            s,
            0.0,
        };
        for (int j = 0; j < kWaveCount; ++j) {
            wave_[j][i] = static_cast<int16_t>(shapes[j] * 2300.0);
        }
    }
    for (int i = 0; i < 128; ++i) {
        const double hz = std::pow(2.0, (i - 69) / 12.0) * 440.0;
        step_[i] = static_cast<uint32_t>(hz * (4294967296.0 / kSampleRate));
    }
    noise_ = 1;
    resetNotes();
    initialized_ = true;
}

void MidiSynth::resetNotes() {
    std::fill_n(voices_, kMaxVoices, Voice{});
    std::fill_n(channels_, 16, Channel{});
}

void MidiSynth::setTrack(MidiSequence seq, bool loop) {
    init();
    seq_ = std::move(seq);
    loop_ = loop;
    nextEvent_ = 0;
    posSample_ = 0;
    lengthSamples_ = static_cast<int64_t>(std::min(seq_.lengthMs, 3600000.0) * (kSampleRate / 1000.0) + 0.5);
    resetNotes();
    loaded_ = !seq_.events.empty() && lengthSamples_ > 0;
    paused_ = false;
    updateEventTime();
}

void MidiSynth::setPaused(bool paused) {
    paused_ = paused;
    if (paused_) {
        resetNotes();
    }
}

void MidiSynth::stop() {
    loaded_ = false;
    paused_ = false;
    seq_.events.clear();
    seq_.lengthMs = 0.0;
    nextEvent_ = 0;
    posSample_ = 0;
    eventSample_ = 0;
    lengthSamples_ = 0;
    resetNotes();
}

uint32_t MidiSynth::bentStep(int key, int bend) const {
    const int k = std::clamp(key, 0, 127);
    if (bend == 8192) return step_[k];
    return static_cast<uint32_t>(step_[k] * std::pow(2.0, (bend - 8192) / (8192.0 * 6.0)));
}

void MidiSynth::handleMessage(uint32_t msg) {
    const int ch = static_cast<int>(msg & 15u);
    const int type = static_cast<int>(msg & 0xF0u);
    const int a = static_cast<int>((msg >> 8) & 127u);
    const int b = static_cast<int>((msg >> 16) & 127u);
    Channel& c = channels_[ch];

    if (type == 0x90 && b > 0) {
        Voice* target = &voices_[0];
        for (Voice& v : voices_) {
            if (v.velocity == 0) {
                target = &v;
                break;
            }
            if ((v.off && !target->off) || (v.off == target->off && v.age > target->age)) {
                target = &v;
            }
        }
        static constexpr int kFamily[16] = {0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 1, 4, 5, 3, 0, 4};
        const int progGroup = std::clamp(c.program >> 3, 0, 15);
        *target = Voice{};
        target->ch = ch;
        target->key = a;
        target->velocity = b;
        target->shape = (ch == 9) ? (a < 37 ? 6 : 7) : kFamily[progGroup];
        target->speed = (ch == 9 && a < 37) ? step_[37] : bentStep(a, c.bend);
    } else if (type == 0x80 || type == 0x90) {
        for (Voice& v : voices_) {
            if (v.velocity > 0 && v.ch == ch && v.key == a) {
                v.held = c.pedal;
                v.off = !c.pedal;
            }
        }
    } else if (type == 0xC0) {
        c.program = a;
    } else if (type == 0xE0) {
        c.bend = a | (b << 7);
        if (ch != 9) {
            for (Voice& v : voices_) {
                if (v.velocity > 0 && v.ch == ch) {
                    v.speed = bentStep(v.key, c.bend);
                }
            }
        }
    } else if (type == 0xB0) {
        if (a == 7) c.volume = b;
        if (a == 11) c.expression = b;
        if (a == 64 || a == 121) {
            if (a == 121) {
                const int program = c.program;
                c = Channel{};
                c.program = program;
                for (Voice& v : voices_) {
                    if (v.velocity > 0 && v.ch == ch) {
                        v.speed = step_[std::clamp(v.key, 0, 127)];
                    }
                }
            }
            c.pedal = (a == 64 && b >= 64);
            if (!c.pedal) {
                for (Voice& v : voices_) {
                    if (v.ch == ch && v.held) {
                        v.held = false;
                        v.off = true;
                    }
                }
            }
        }
        if (a == 120 || a == 123) {
            for (Voice& v : voices_) {
                if (v.ch == ch) {
                    if (a == 120) {
                        v.velocity = 0;
                    } else {
                        v.off = true;
                    }
                }
            }
        }
    }
}

void MidiSynth::updateEventTime() {
    if (nextEvent_ < seq_.events.size()) {
        const double ms = std::min(seq_.events[nextEvent_].ms, 3600000.0);
        eventSample_ = static_cast<int64_t>(ms * (kSampleRate / 1000.0) + 0.5);
    } else {
        eventSample_ = lengthSamples_;
    }
}

void MidiSynth::mixSpan(int32_t* sums, int count) {
    if (count <= 0) return;
    for (Voice& n : voices_) {
        if (n.velocity == 0) continue;
        const Channel& c = channels_[n.ch];
        const int gain = (n.velocity * c.volume * c.expression) >> 14;
        const bool drum = (n.ch == 9);
        const int drumCutoff = (n.shape == 6) ? 1034 : 348; // ~950/320 scaled from 44.1kHz to 48kHz
        for (int i = 0; i < count; ++i) {
            ++n.age;
            if (drum && n.age > drumCutoff) n.off = true;
            if (n.off) {
                n.envelope -= drum ? 14 : 4;
            } else {
                n.envelope = std::min(4096, n.envelope + 30);
            }
            if (n.envelope <= 0) {
                n.velocity = 0;
                break;
            }
            int sample = wave_[n.shape][n.phase >> 24];
            if (n.shape == 7) {
                noise_ ^= noise_ << 13;
                noise_ ^= noise_ >> 17;
                noise_ ^= noise_ << 5;
                sample = static_cast<int>(noise_ & 4095u) - 2048;
            }
            n.phase += n.speed;
            sums[i] += (((sample * n.envelope) >> 12) * gain) >> 7;
        }
    }
}

void MidiSynth::mixStereo48k(int32_t* accumStereo, int frames, int volPercent) {
    if (!initialized_ || !loaded_ || paused_ || lengthSamples_ <= 0 || volPercent <= 0 || frames <= 0) {
        return;
    }

    std::array<int32_t, 2048> mono{};
    int offset = 0;
    while (offset < frames) {
        const int chunk = std::min(frames - offset, static_cast<int>(mono.size()));
        int filled = 0;
        while (filled < chunk) {
            if (posSample_ >= lengthSamples_) {
                if (!loop_) {
                    stop();
                    break;
                }
                resetNotes();
                posSample_ = 0;
                nextEvent_ = 0;
                updateEventTime();
            }
            while (nextEvent_ < seq_.events.size() && eventSample_ <= posSample_) {
                handleMessage(seq_.events[nextEvent_++].msg);
                updateEventTime();
            }
            const int64_t nextStop = std::min(lengthSamples_, std::max(posSample_, eventSample_));
            int span = static_cast<int>(std::min<int64_t>(chunk - filled, nextStop - posSample_));
            if (span <= 0) {
                // Guard against zero-delta edge cases if eventSample_ < lengthSamples_
                span = static_cast<int>(std::min<int64_t>(chunk - filled, lengthSamples_ - posSample_));
                if (span <= 0) {
                    posSample_ = lengthSamples_;
                    continue;
                }
            }
            mixSpan(mono.data() + filled, span);
            filled += span;
            posSample_ += span;
        }

        for (int i = 0; i < filled; ++i) {
            const int32_t s = (mono[static_cast<size_t>(i)] * 3 * volPercent) / 200;
            const int idx = (offset + i) * 2;
            accumStereo[idx + 0] += s;
            accumStereo[idx + 1] += s;
        }
        std::fill_n(mono.begin(), filled, 0);
        offset += filled;
        if (!loaded_) break;
    }
}

}  // namespace c3d
