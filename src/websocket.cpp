#include "websocket.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace wce2d {

WebSocket::WebSocket() : sock_(INVALID_SOCKET) {}

WebSocket::~WebSocket() { Close(); }

void WebSocket::Close() {
    if (sock_ != INVALID_SOCKET) {
        closesocket(sock_);
        sock_ = INVALID_SOCKET;
    }
    buffer_.clear();
}

bool WebSocket::SendRaw(const char* data, int len) {
    int sent = 0;
    while (sent < len) {
        int n = send(sock_, data + sent, len - sent, 0);
        if (n <= 0) return false;
        sent += n;
    }
    return true;
}

bool WebSocket::EnsureBytes(size_t n) {
    while (buffer_.size() < n) {
        char chunk[4096];
        int r = recv(sock_, chunk, sizeof(chunk), 0);
        if (r <= 0) return false;
        buffer_.insert(buffer_.end(), chunk, chunk + r);
    }
    return true;
}

bool WebSocket::Connect(const std::string& host, int port, const std::string& path) {
    Close();

    hostent* he = gethostbyname(host.c_str());
    if (!he || he->h_addrtype != AF_INET) return false;

    sock_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock_ == INVALID_SOCKET) return false;

    sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<u_short>(port));
    addr.sin_addr.s_addr = *reinterpret_cast<u_long*>(he->h_addr_list[0]);

    if (connect(sock_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        Close();
        return false;
    }

    // Build the upgrade request. The key does not need to be cryptographically
    // strong for this client; any base64 nonce works.
    char key[32];
    sprintf(key, "%lu%ld", static_cast<unsigned long>(GetTickCount()), rand());
    std::string request;
    request += "GET " + path + " HTTP/1.1\r\n";
    request += "Host: " + host + "\r\n";
    request += "Upgrade: websocket\r\n";
    request += "Connection: Upgrade\r\n";
    request += "Sec-WebSocket-Key: ";
    request += key;
    request += "\r\n";
    request += "Sec-WebSocket-Version: 13\r\n";
    request += "\r\n";

    if (!SendRaw(request.c_str(), static_cast<int>(request.size()))) {
        Close();
        return false;
    }

    // Read the response headers (up to \r\n\r\n) and check for 101.
    std::string response;
    char chunk[1024];
    while (response.find("\r\n\r\n") == std::string::npos) {
        int n = recv(sock_, chunk, sizeof(chunk), 0);
        if (n <= 0) { Close(); return false; }
        response.append(chunk, n);
        if (response.size() > 8192) { Close(); return false; }
    }
    if (response.find("101") == std::string::npos) {
        Close();
        return false;
    }

    // Any bytes after the header terminator belong to the first frame(s).
    size_t headerEnd = response.find("\r\n\r\n") + 4;
    buffer_.assign(response.begin() + headerEnd, response.end());
    return true;
}

bool WebSocket::SendFrame(int opcode, const std::string& payload) {
    // Client frames MUST be masked (RFC 6455 section 5.3).
    unsigned char mask[4];
    mask[0] = static_cast<unsigned char>(rand() & 0xFF);
    mask[1] = static_cast<unsigned char>(rand() & 0xFF);
    mask[2] = static_cast<unsigned char>(rand() & 0xFF);
    mask[3] = static_cast<unsigned char>(rand() & 0xFF);

    std::string frame;
    frame += static_cast<char>(0x80 | (opcode & 0x0F)); // FIN + opcode
    size_t len = payload.size();
    if (len < 126) {
        frame += static_cast<char>(0x80 | len); // MASK bit + len
    } else if (len <= 0xFFFF) {
        frame += static_cast<char>(0x80 | 126);
        frame += static_cast<char>((len >> 8) & 0xFF);
        frame += static_cast<char>(len & 0xFF);
    } else {
        frame += static_cast<char>(0x80 | 127);
        for (int i = 7; i >= 0; --i)
            frame += static_cast<char>((len >> (i * 8)) & 0xFF);
    }
    frame.append(reinterpret_cast<const char*>(mask), 4);
    for (size_t i = 0; i < len; ++i)
        frame += static_cast<char>(payload[i] ^ mask[i % 4]);

    return SendRaw(frame.c_str(), static_cast<int>(frame.size()));
}

bool WebSocket::SendText(const std::string& text) {
    if (!IsConnected()) return false;
    return SendFrame(1, text); // text frame
}

bool WebSocket::RecvFrame(bool& fin, int& opcode, std::string& payload) {
    if (!EnsureBytes(2)) return false;
    unsigned char b0 = static_cast<unsigned char>(buffer_[0]);
    unsigned char b1 = static_cast<unsigned char>(buffer_[1]);
    fin = (b0 & 0x80) != 0;
    opcode = b0 & 0x0F;
    bool masked = (b1 & 0x80) != 0;
    unsigned long long len = b1 & 0x7F;
    size_t headerLen = 2;

    if (len == 126) {
        if (!EnsureBytes(4)) return false;
        len = (static_cast<unsigned char>(buffer_[2]) << 8) |
              static_cast<unsigned char>(buffer_[3]);
        headerLen = 4;
    } else if (len == 127) {
        if (!EnsureBytes(10)) return false;
        len = 0;
        for (int i = 0; i < 8; ++i)
            len = (len << 8) | static_cast<unsigned char>(buffer_[2 + i]);
        headerLen = 10;
    }

    unsigned char mask[4] = {0, 0, 0, 0};
    if (masked) {
        if (!EnsureBytes(headerLen + 4)) return false;
        for (int i = 0; i < 4; ++i)
            mask[i] = static_cast<unsigned char>(buffer_[headerLen + i]);
        headerLen += 4;
    }

    if (!EnsureBytes(headerLen + static_cast<size_t>(len))) return false;
    payload.assign(buffer_.begin() + headerLen,
                   buffer_.begin() + headerLen + static_cast<size_t>(len));
    if (masked) {
        for (size_t i = 0; i < payload.size(); ++i)
            payload[i] = static_cast<char>(payload[i] ^ mask[i % 4]);
    }
    buffer_.erase(buffer_.begin(), buffer_.begin() + headerLen + static_cast<size_t>(len));
    return true;
}

bool WebSocket::RecvText(std::string& out) {
    out.clear();
    bool assembling = false;
    while (true) {
        bool fin = false;
        int opcode = 0;
        std::string payload;
        if (!RecvFrame(fin, opcode, payload)) return false;
        switch (opcode) {
            case 0: // continuation frame
                out += payload;
                if (fin) return true;
                break;
            case 1: // text frame
            case 2: // binary frame (treated as text)
                if (assembling) return false; // protocol error
                out = payload;
                if (fin) return true;
                assembling = true;
                break;
            case 8: // close
                Close();
                return false;
            case 9: // ping -> pong with the same payload
                SendFrame(10, payload);
                break;
            case 10: // pong — ignore
                break;
            default:
                break;
        }
    }
}

} // namespace wce2d
