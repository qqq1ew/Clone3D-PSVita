// net_vita.cpp - PS Vita SceNet TCP relay client/host implementation.
#include "net_vita.h"
#include "platform_vita.h"

#include <psp2/common_dialog.h>
#include <psp2/display.h>
#include <psp2/ime_dialog.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/sysmodule.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace net {
namespace {

constexpr const char* kServerCfgPath = "ux0:data/Clone3D/server.txt";
constexpr size_t kNetMemSize = 256 * 1024;

bool g_netInited = false;
std::vector<uint8_t> g_netMem;
int g_sock = -1;
State g_state = State::Idle;
std::string g_serverAddr = "127.0.0.1:7777";
std::string g_ctrlBuf;

void loadServerCfg() {
    FILE* f = std::fopen(kServerCfgPath, "r");
    if (!f) {
        FILE* wf = std::fopen(kServerCfgPath, "w");
        if (wf) {
            std::fprintf(wf, "%s\n", g_serverAddr.c_str());
            std::fclose(wf);
        }
        return;
    }
    char buf[128]{};
    if (std::fgets(buf, sizeof(buf), f)) {
        std::string s(buf);
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) {
            s.pop_back();
        }
        if (!s.empty()) g_serverAddr = s;
    }
    std::fclose(f);
}

bool parseHostPort(const std::string& hp, std::string& outHost, uint16_t& outPort) {
    size_t colon = hp.find(':');
    if (colon == std::string::npos) {
        outHost = hp;
        outPort = 7777;
    } else {
        outHost = hp.substr(0, colon);
        int p = std::atoi(hp.substr(colon + 1).c_str());
        outPort = (p > 0 && p <= 65535) ? static_cast<uint16_t>(p) : 7777;
    }
    return !outHost.empty();
}

bool connectRelay(const std::string& cmdLine) {
    disconnect();
    if (!init()) {
        g_state = State::Failed;
        return false;
    }

    std::string host;
    uint16_t port = 7777;
    if (!parseHostPort(g_serverAddr, host, port)) {
        g_state = State::Failed;
        return false;
    }

    SceNetInAddr addr{};
    if (sceNetInetPton(SCE_NET_AF_INET, host.c_str(), &addr) <= 0) {
        int rid = sceNetResolverCreate("c3d_dns", nullptr, 0);
        if (rid < 0) {
            g_state = State::Failed;
            return false;
        }
        int rc = sceNetResolverStartNtoa(rid, host.c_str(), &addr, 3000 * 1000, 2, 0);
        sceNetResolverDestroy(rid);
        if (rc < 0) {
            g_state = State::Failed;
            return false;
        }
    }

    g_sock = sceNetSocket("c3d_relay", SCE_NET_AF_INET, SCE_NET_SOCK_STREAM, 0);
    if (g_sock < 0) {
        g_state = State::Failed;
        return false;
    }

    SceNetSockaddrIn sa{};
    sa.sin_len = sizeof(sa);
    sa.sin_family = SCE_NET_AF_INET;
    sa.sin_port = sceNetHtons(port);
    sa.sin_addr = addr;

    if (sceNetConnect(g_sock, reinterpret_cast<SceNetSockaddr*>(&sa), sizeof(sa)) < 0) {
        sceNetSocketClose(g_sock);
        g_sock = -1;
        g_state = State::Failed;
        return false;
    }

    int nbio = 1;
    sceNetSetsockopt(g_sock, SCE_NET_SOL_SOCKET, SCE_NET_SO_NBIO, &nbio, sizeof(nbio));
    sceNetSend(g_sock, cmdLine.data(), cmdLine.size(), 0);
    g_ctrlBuf.clear();
    g_state = State::Connecting;
    return true;
}

}  // namespace

bool init() {
    loadServerCfg();
    if (g_netInited) return true;

    sceSysmoduleLoadModule(SCE_SYSMODULE_NET);
    g_netMem.resize(kNetMemSize);
    SceNetInitParam initParam{};
    initParam.memory = g_netMem.data();
    initParam.size = static_cast<int>(g_netMem.size());
    initParam.flags = 0;

    int rc = sceNetInit(&initParam);
    if (rc < 0 && rc != static_cast<int>(SCE_NET_ERROR_EEXIST)) {
        platform::log("net: sceNetInit failed 0x%08X", rc);
        return false;
    }
    sceNetCtlInit();
    g_netInited = true;
    return true;
}

void shutdown() {
    disconnect();
    if (g_netInited) {
        sceNetCtlTerm();
        sceNetTerm();
        g_netMem.clear();
        g_netInited = false;
    }
}

const std::string& serverAddress() { return g_serverAddr; }

void setServerAddress(const std::string& hostPort) {
    g_serverAddr = hostPort;
    FILE* wf = std::fopen(kServerCfgPath, "w");
    if (wf) {
        std::fprintf(wf, "%s\n", g_serverAddr.c_str());
        std::fclose(wf);
    }
}

bool editServerAddressIme() {
    loadServerCfg();
    SceWChar16 initText[64]{};
    SceWChar16 outText[64]{};
    for (size_t i = 0; i < g_serverAddr.size() && i < 63; ++i) {
        initText[i] = static_cast<SceWChar16>(static_cast<uint8_t>(g_serverAddr[i]));
    }
    SceCommonDialogConfigParam cfg{};
    sceCommonDialogConfigParamInit(&cfg);
    sceCommonDialogSetConfigParam(&cfg);

    SceImeDialogParam param{};
    sceImeDialogParamInit(&param);
    param.title = reinterpret_cast<const SceWChar16*>(u"Server IP:Port");
    param.supportedLanguages = 0;
    param.languagesForced = SCE_FALSE;
    param.type = SCE_IME_TYPE_BASIC_LATIN;
    param.maxTextLength = 63;
    param.initialText = initText;
    param.inputTextBuffer = outText;

    const int rc = sceImeDialogInit(&param);
    if (rc < 0) {
        platform::log("net: sceImeDialogInit failed 0x%08X", rc);
        return false;
    }

    while (sceImeDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_RUNNING) {
        sceDisplayWaitVblankStart();
    }

    SceImeDialogResult result{};
    std::memset(&result, 0, sizeof(result));
    sceImeDialogGetResult(&result);
    const bool accepted = (result.button == SCE_IME_DIALOG_BUTTON_ENTER);
    sceImeDialogTerm();

    if (accepted) {
        std::string nextAddr;
        for (size_t i = 0; i < 63 && outText[i] != 0; ++i) {
            if (outText[i] >= 32 && outText[i] < 127) {
                nextAddr.push_back(static_cast<char>(outText[i]));
            }
        }
        if (!nextAddr.empty()) {
            setServerAddress(nextAddr);
            return true;
        }
    }
    return false;
}

bool startHost(const char* gameId) {
    return connectRelay(std::string("HOST ") + gameId + "\n");
}

bool startJoin(const char* gameId) {
    return connectRelay(std::string("JOIN ") + gameId + "\n");
}

bool pingServer(int& outMs) {
    outMs = -1;
    if (!init()) return false;

    std::string host;
    uint16_t port = 7777;
    if (!parseHostPort(g_serverAddr, host, port)) return false;

    SceNetInAddr addr{};
    if (sceNetInetPton(SCE_NET_AF_INET, host.c_str(), &addr) <= 0) {
        int rid = sceNetResolverCreate("c3d_ping_dns", nullptr, 0);
        if (rid < 0) return false;
        int rc = sceNetResolverStartNtoa(rid, host.c_str(), &addr, 2000 * 1000, 1, 0);
        sceNetResolverDestroy(rid);
        if (rc < 0) return false;
    }

    int s = sceNetSocket("c3d_ping", SCE_NET_AF_INET, SCE_NET_SOCK_STREAM, 0);
    if (s < 0) return false;

    SceNetSockaddrIn sa{};
    sa.sin_len = sizeof(sa);
    sa.sin_family = SCE_NET_AF_INET;
    sa.sin_port = sceNetHtons(port);
    sa.sin_addr = addr;

    const uint64_t t0 = sceKernelGetProcessTimeWide();
    const int rc = sceNetConnect(s, reinterpret_cast<SceNetSockaddr*>(&sa), sizeof(sa));
    const uint64_t t1 = sceKernelGetProcessTimeWide();
    sceNetSocketClose(s);
    if (rc < 0) return false;

    outMs = static_cast<int>((t1 - t0) / 1000ULL);
    if (outMs < 1) outMs = 1;
    return true;
}

void disconnect() {
    if (g_sock >= 0) {
        sceNetSocketClose(g_sock);
        g_sock = -1;
    }
    g_ctrlBuf.clear();
    g_state = State::Idle;
}

State poll() {
    if (g_sock < 0) return g_state;
    if (g_state == State::Connecting || g_state == State::WaitingForPeer) {
        char buf[128];
        const int n = sceNetRecv(g_sock, buf, sizeof(buf), 0);
        if (n > 0) {
            g_ctrlBuf.append(buf, static_cast<size_t>(n));
            size_t nl = 0;
            while ((nl = g_ctrlBuf.find('\n')) != std::string::npos) {
                std::string line = g_ctrlBuf.substr(0, nl);
                g_ctrlBuf.erase(0, nl + 1);
                if (line == "WAIT") {
                    g_state = State::WaitingForPeer;
                } else if (line == "GO") {
                    g_state = State::Connected;
                    return g_state;
                } else if (line == "NONE") {
                    disconnect();
                    g_state = State::Failed;
                    return g_state;
                }
            }
        }
    }
    return g_state;
}

int sendBytes(const uint8_t* data, size_t len) {
    if (g_sock < 0 || g_state != State::Connected || !data || len == 0) return -1;
    return sceNetSend(g_sock, data, len, 0);
}

int recvBytes(uint8_t* out, size_t maxLen) {
    if (g_sock < 0 || g_state != State::Connected || !out || maxLen == 0) return -1;
    return sceNetRecv(g_sock, out, maxLen, 0);
}

}  // namespace net
