#pragma once
#include "websocket.h"
#include "json.h"
#include <string>

namespace wce2d {

struct DiscordMessage {
    std::string id;
    std::string channelId;
    std::string author;
    std::string content;
};

// Called on the client's receive thread for every MESSAGE_CREATE event.
typedef void (*DiscordMessageCallback)(void* userData, const DiscordMessage& message);
// Called for status changes (connected, disconnected, errors).
typedef void (*DiscordStatusCallback)(void* userData, const std::string& status);

// Discord Gateway client: identify, heartbeat and message dispatch.
// See https://discord.com/developers/docs/topics/gateway
class DiscordClient {
public:
    DiscordClient();
    ~DiscordClient();

    void SetMessageCallback(DiscordMessageCallback cb, void* userData);
    void SetStatusCallback(DiscordStatusCallback cb, void* userData);

    // Connects to the gateway and starts the heartbeat/receive threads.
    // gatewayUrl is a ws:// URL, e.g. "ws://gateway.discord.gg/?v=9&encoding=json"
    bool Connect(const std::string& token, const std::string& gatewayUrl);
    void Disconnect();

    // Sends a message to a channel via the REST API (plain HTTP POST).
    // NOTE: Discord requires HTTPS for REST; see README.md.
    bool SendChannelMessage(const std::string& channelId, const std::string& content);

private:
    static DWORD WINAPI HeartbeatThreadProc(LPVOID param);
    static DWORD WINAPI ReceiveThreadProc(LPVOID param);

    void HeartbeatLoop();
    void ReceiveLoop();
    void HandlePayload(const std::string& text);
    void SendIdentify();
    void SendHeartbeat();
    void NotifyStatus(const std::string& status);

    std::string token_;
    WebSocket socket_;
    HANDLE heartbeatThread_;
    HANDLE receiveThread_;
    volatile bool running_;
    long heartbeatIntervalMs_;
    long lastSequence_;
    CRITICAL_SECTION sendLock_;

    DiscordMessageCallback messageCallback_;
    void* messageUserData_;
    DiscordStatusCallback statusCallback_;
    void* statusUserData_;
};

} // namespace wce2d
