// net_vita.h - PS Vita SceNet TCP relay client/host for Clone 3D multiplayer.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace net {

enum class State {
    Idle,
    Connecting,
    WaitingForPeer,
    Connected,
    Failed,
};

bool init();
void shutdown();

const std::string& serverAddress();
void setServerAddress(const std::string& hostPort);
bool editServerAddressIme();

bool startHost(const char* gameId = "CLONE3D");
bool startJoin(const char* gameId = "CLONE3D");
bool pingServer(int& outMs);
void disconnect();

State poll();
int sendBytes(const uint8_t* data, size_t len);
int recvBytes(uint8_t* out, size_t maxLen);

}  // namespace net
