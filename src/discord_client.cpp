#include "discord_client.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace wce2d {

DiscordClient::DiscordClient()
    : heartbeatThread_(NULL), receiveThread_(NULL), running_(false),
      heartbeatIntervalMs_(0), lastSequence_(0),
      messageCallback_(NULL), messageUserData_(NULL),
      statusCallback_(NULL), statusUserData_(NULL) {
    InitializeCriticalSection(&sendLock_);
}

DiscordClient::~DiscordClient() {
    Disconnect();
    DeleteCriticalSection(&sendLock_);
}

void DiscordClient::SetMessageCallback(DiscordMessageCallback cb, void* userData) {
    messageCallback_ = cb;
    messageUserData_ = userData;
}

void DiscordClient::SetStatusCallback(DiscordStatusCallback cb, void* userData) {
    statusCallback_ = cb;
    statusUserData_ = userData;
}

void DiscordClient::NotifyStatus(const std::string& status) {
    if (statusCallback_) statusCallback_(statusUserData_, status);
}

bool DiscordClient::Connect(const std::string& token, const std::string& gatewayUrl) {
    Disconnect();
    token_ = token;

    // Parse ws://host[:port]/path
    std::string rest = gatewayUrl;
    const std::string scheme = "ws://";
    if (rest.compare(0, scheme.size(), scheme) != 0) return false;
    rest = rest.substr(scheme.size());

    std::string host = rest;
    std::string path = "/";
    size_t slash = rest.find('/');
    if (slash != std::string::npos) {
        host = rest.substr(0, slash);
        path = rest.substr(slash);
    }
    int port = 80;
    size_t colon = host.find(':');
    if (colon != std::string::npos) {
        port = atoi(host.substr(colon + 1).c_str());
        host = host.substr(0, colon);
    }

    if (!socket_.Connect(host, port, path)) {
        NotifyStatus("WebSocket connect failed");
        return false;
    }

    running_ = true;
    receiveThread_ = CreateThread(NULL, 0, ReceiveThreadProc, this, 0, NULL);
    heartbeatThread_ = CreateThread(NULL, 0, HeartbeatThreadProc, this, 0, NULL);
    NotifyStatus("Connected, waiting for Hello...");
    return true;
}

void DiscordClient::Disconnect() {
    running_ = false;
    socket_.Close();
    if (heartbeatThread_) {
        WaitForSingleObject(heartbeatThread_, 2000);
        CloseHandle(heartbeatThread_);
        heartbeatThread_ = NULL;
    }
    if (receiveThread_) {
        WaitForSingleObject(receiveThread_, 2000);
        CloseHandle(receiveThread_);
        receiveThread_ = NULL;
    }
}

DWORD WINAPI DiscordClient::HeartbeatThreadProc(LPVOID param) {
    static_cast<DiscordClient*>(param)->HeartbeatLoop();
    return 0;
}

DWORD WINAPI DiscordClient::ReceiveThreadProc(LPVOID param) {
    static_cast<DiscordClient*>(param)->ReceiveLoop();
    return 0;
}

void DiscordClient::HeartbeatLoop() {
    while (running_) {
        long interval = heartbeatIntervalMs_;
        if (interval <= 0) interval = 30000;
        // Sleep in small slices so Disconnect() stays responsive.
        for (long waited = 0; waited < interval && running_; waited += 250)
            Sleep(250);
        if (!running_) break;
        SendHeartbeat();
    }
}

void DiscordClient::ReceiveLoop() {
    std::string text;
    while (running_ && socket_.RecvText(text)) {
        HandlePayload(text);
    }
    if (running_) NotifyStatus("Disconnected");
}

void DiscordClient::HandlePayload(const std::string& text) {
    JsonValue root;
    if (!ParseJson(text, root)) return;

    long op = root.GetIntField("op", -1);
    const JsonValue* d = root.Find("d");
    long seq = root.GetIntField("s", 0);
    if (seq != 0) lastSequence_ = seq;

    switch (op) {
        case 10: { // Hello
            if (d) heartbeatIntervalMs_ = d->GetIntField("heartbeat_interval", 30000);
            SendIdentify();
            break;
        }
        case 11: // Heartbeat ACK — nothing to do
            break;
        case 0: { // Dispatch
            std::string event = root.GetStringField("t", "");
            if (event == "MESSAGE_CREATE" && d) {
                DiscordMessage msg;
                msg.id = d->GetStringField("id", "");
                msg.channelId = d->GetStringField("channel_id", "");
                msg.content = d->GetStringField("content", "");
                const JsonValue* author = d->Find("author");
                if (author) msg.author = author->GetStringField("username", "unknown");
                if (messageCallback_) messageCallback_(messageUserData_, msg);
            } else if (event == "READY") {
                NotifyStatus("Ready");
            }
            break;
        }
        default:
            break;
    }
}

void DiscordClient::SendIdentify() {
    JsonValue payload = JsonValue::MakeObject();
    payload.SetField("op", JsonValue::MakeInt(2));

    JsonValue d = JsonValue::MakeObject();
    d.SetField("token", JsonValue::MakeString(token_));
    // GUILD_MESSAGES (1<<9) | MESSAGE_CONTENT (1<<15)
    d.SetField("intents", JsonValue::MakeInt(33280));

    JsonValue props = JsonValue::MakeObject();
    props.SetField("os", JsonValue::MakeString("Windows CE"));
    props.SetField("browser", JsonValue::MakeString("WindowsCE2Discord"));
    props.SetField("device", JsonValue::MakeString("WindowsCE2Discord"));
    d.SetField("properties", props);
    payload.SetField("d", d);

    EnterCriticalSection(&sendLock_);
    socket_.SendText(payload.Serialize());
    LeaveCriticalSection(&sendLock_);
}

void DiscordClient::SendHeartbeat() {
    JsonValue payload = JsonValue::MakeObject();
    payload.SetField("op", JsonValue::MakeInt(1));
    payload.SetField("d", JsonValue::MakeInt(lastSequence_));

    EnterCriticalSection(&sendLock_);
    socket_.SendText(payload.Serialize());
    LeaveCriticalSection(&sendLock_);
}

bool DiscordClient::SendChannelMessage(const std::string& channelId, const std::string& content) {
    // REST: POST /api/v9/channels/{channel_id}/messages
    // NOTE: Discord requires HTTPS here; this plain-HTTP version is a stub
    // for relay setups. See README.md.
    std::string path = "/api/v9/channels/" + channelId + "/messages";

    JsonValue body = JsonValue::MakeObject();
    body.SetField("content", JsonValue::MakeString(content));
    std::string bodyText = body.Serialize();

    std::string request;
    request += "POST " + path + " HTTP/1.1\r\n";
    request += "Host: discord.com\r\n";
    request += "Authorization: Bot " + token_ + "\r\n";
    request += "Content-Type: application/json\r\n";
    char lenBuf[64];
    sprintf(lenBuf, "Content-Length: %ld\r\n", static_cast<long>(bodyText.size()));
    request += lenBuf;
    request += "Connection: close\r\n";
    request += "\r\n";
    request += bodyText;

    hostent* he = gethostbyname("discord.com");
    if (!he) return false;
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return false;

    sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(80);
    addr.sin_addr.s_addr = *reinterpret_cast<u_long*>(he->h_addr_list[0]);
    if (connect(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        closesocket(s);
        return false;
    }

    int sent = 0;
    while (sent < static_cast<int>(request.size())) {
        int n = send(s, request.c_str() + sent, static_cast<int>(request.size()) - sent, 0);
        if (n <= 0) { closesocket(s); return false; }
        sent += n;
    }

    char buf[1024];
    int n = recv(s, buf, sizeof(buf) - 1, 0);
    closesocket(s);
    if (n <= 0) return false;
    buf[n] = '\0';
    // Look for " 200 " in the status line.
    return strstr(buf, " 200 ") != NULL;
}

} // namespace wce2d
