// platform_vita.h - PS Vita platform initialization, storage, logging, and SceAudio mixer.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace platform {

bool init();
void shutdown();
void pumpAudio();
void log(const char* fmt, ...);
void audioLog(const char* fmt, ...);
const std::string& dataDir();
const std::string& saveDir();
bool hasGameData();

// Native SceAudio 48kHz stereo voice mixer API
void audioPlay(int slot, const int16_t* pcm48kStereo, size_t sampleCount, int loopCount);
void audioStop(int slot);
void audioStopAll();
void audioSetVolume(int level0to100);
void audioLock();
void audioUnlock();

}  // namespace platform
