#include <winsock2.h>
#include <windows.h>
#include <cstdio>

#include "ui.h"
#include "discord_client.h"

using namespace wce2d;

namespace {

MainWindow g_window;
DiscordClient g_client;
std::string g_channelId; // channel to post to (set via channel.txt)

void OnDiscordMessage(void* userData, const DiscordMessage& msg) {
    MainWindow* window = static_cast<MainWindow*>(userData);
    char line[1024];
    sprintf(line, "[%s] %s", msg.author.c_str(), msg.content.c_str());
    window->AddMessage(line);
}

void OnDiscordStatus(void* userData, const std::string& status) {
    static_cast<MainWindow*>(userData)->SetStatus(status);
}

void OnSendClicked(void* userData, const std::string& text) {
    MainWindow* window = static_cast<MainWindow*>(userData);
    if (text.empty() || g_channelId.empty()) return;
    if (g_client.SendChannelMessage(g_channelId, text)) {
        window->AddMessage("You: " + text);
        window->ClearInput();
    } else {
        window->SetStatus("Failed to send message");
    }
}

std::string ReadFirstLine(const char* path) {
    FILE* f = fopen(path, "r");
    if (!f) return "";
    char buf[512];
    std::string out;
    if (fgets(buf, sizeof(buf), f)) {
        out = buf;
        // Trim trailing whitespace/newlines.
        while (!out.empty() && (out[out.size() - 1] == '\n' || out[out.size() - 1] == '\r' ||
                                out[out.size() - 1] == ' ' || out[out.size() - 1] == '\t'))
            out.erase(out.size() - 1);
    }
    fclose(f);
    return out;
}

} // namespace

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow) {
    (void)hPrevInstance; (void)lpCmdLine; (void)nCmdShow;

    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        MessageBox(NULL, TEXT("Winsock failed to start."), TEXT("WindowsCE2Discord"), MB_OK | MB_ICONERROR);
        return 1;
    }

    if (!g_window.Create(hInstance)) {
        MessageBox(NULL, TEXT("Failed to create window."), TEXT("WindowsCE2Discord"), MB_OK | MB_ICONERROR);
        WSACleanup();
        return 1;
    }

    g_client.SetMessageCallback(OnDiscordMessage, &g_window);
    g_client.SetStatusCallback(OnDiscordStatus, &g_window);
    g_window.SetSendCallback(OnSendClicked, &g_window);

    std::string token = ReadFirstLine("token.txt");
    g_channelId = ReadFirstLine("channel.txt");
    if (token.empty()) {
        g_window.SetStatus("Missing token.txt - put your Discord token next to the exe");
    } else {
        // NOTE: Discord's gateway is wss:// (TLS 1.2+). Windows CE 6.0 cannot
        // speak it directly — point this at a relay. See README.md.
        g_client.Connect(token, "ws://gateway.discord.gg/?v=9&encoding=json");
    }

    g_window.Run();

    g_client.Disconnect();
    WSACleanup();
    return 0;
}
