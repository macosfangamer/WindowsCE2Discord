# WindowsCE2Discord

A lightweight Discord client for old netbooks and computer kiosks running **Windows CE 6.0**.

Built with the classic Win32 API and Winsock so it runs on low-power ARM/x86 hardware
where modern Electron clients (and even most browsers) are hopeless.

- **Platform:** Windows CE 6.0
- **Language:** C++
- **Description:** A Discord client for old netbooks and computer kiosks running Windows CE 6

## Features

- Connects to the Discord Gateway over WebSocket (identify, heartbeat, message dispatch)
- Displays incoming messages in a simple Win32 list view
- Send messages to a channel by ID
- Minimal JSON parser and WebSocket implementation — zero third-party dependencies
- Written in C++ for Visual Studio 2008 + Windows CE 6.0 SDK

## Requirements

- Visual Studio 2008 (Professional/Standard) with **Windows CE 6.0** platform support
- Windows CE 6.0 SDK (e.g. *Standard SDK for Windows CE 6.0*)
- A Windows CE 6.0 device or emulator with network access

## Building

1. Open `WindowsCE2Discord.sln` in Visual Studio 2008.
2. Select the **Windows CE 6.0** platform and your target CPU
   (e.g. *Standard SDK for Windows CE 6.0* / ARMV4I or x86).
3. Build (F7). The output is `WindowsCE2Discord.exe` for the selected CPU.

> If the project file doesn't load in your VS2008 install, create a new
> *Smart Device → C++ → Windows CE 6.0* project and add every `.cpp`/`.h`
> file from `src/` to it.

## Configuration

Create these files next to the executable:

- `token.txt` — your Discord bot/user token (see `token.txt.example`)
- `channel.txt` — the channel ID to post messages to (see `channel.txt.example`)

## Known limitations

- **TLS:** Discord's API requires TLS 1.2+. Windows CE 6.0's built-in SChannel only
  supports up to TLS 1.0, so a direct `wss://` connection will be rejected by Discord.
  Options:
  - Run a small relay/proxy (e.g. a WebSocket bridge on a modern machine) and point
    the client at it, or
  - Port a lightweight TLS library (e.g. mbedTLS) and plug it into the transport layer.
- The UI is intentionally minimal — designed for kiosks and netbooks with small screens.
- Voice, DMs UI, embeds and reactions are not implemented.

## Project layout

```
src/
  main.cpp            WinMain entry point, config loading, client wiring
  ui.h / ui.cpp       Win32 UI (message list, input box, send button, status bar)
  discord_client.*    Discord Gateway client (identify, heartbeat, messages)
  websocket.*         Minimal WebSocket client (RFC 6455) over Winsock
  json.*              Minimal JSON parser/serializer
```

## License

MIT — see [LICENSE](LICENSE).
