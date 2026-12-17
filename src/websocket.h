#pragma once
#include <string>
#include <vector>

#include <winsock2.h>
#include <windows.h>

namespace wce2d {

// Minimal WebSocket (RFC 6455) client over a plain TCP socket.
// Handles the HTTP upgrade handshake, masked client frames, fragmentation,
// ping/pong and close frames. TLS (wss://) is intentionally left to the
// transport layer — see README.md ("Known limitations").
class WebSocket {
public:
    WebSocket();
    ~WebSocket();

    // Connects to host:port and performs the upgrade handshake on path.
    bool Connect(const std::string& host, int port, const std::string& path);
    void Close();
    bool IsConnected() const { return sock_ != INVALID_SOCKET; }

    bool SendText(const std::string& text);
    // Blocks until a full text message arrives. Returns false on close/error.
    bool RecvText(std::string& out);

private:
    bool SendRaw(const char* data, int len);
    bool SendFrame(int opcode, const std::string& payload);
    // Reads one frame. Returns false on close/error.
    bool RecvFrame(bool& fin, int& opcode, std::string& payload);
    // Fills the receive buffer until it holds at least n bytes.
    bool EnsureBytes(size_t n);

    SOCKET sock_;
    std::vector<char> buffer_; // unprocessed received bytes
};

} // namespace wce2d
