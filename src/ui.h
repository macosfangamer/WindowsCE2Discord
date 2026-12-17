#pragma once
#include <windows.h>
#include <string>

namespace wce2d {

// Called when the user presses Send. Runs on the UI thread.
typedef void (*SendCallback)(void* userData, const std::string& text);

// Minimal Win32 UI: a message list, an input box and a Send button.
// Designed for small CE screens (netbooks / kiosks).
class MainWindow {
public:
    MainWindow();
    ~MainWindow();

    bool Create(HINSTANCE hInstance);
    void Run();

    void SetSendCallback(SendCallback cb, void* userData);

    void AddMessage(const std::string& text);
    void SetStatus(const std::string& status);
    std::string GetInputText();
    void ClearInput();

    HWND GetHwnd() const { return hwnd_; }

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    void OnSize(int width, int height);
    void OnSendClicked();

    HWND hwnd_;
    HWND listBox_;
    HWND editBox_;
    HWND sendButton_;
    HWND statusText_;
    HINSTANCE instance_;

    SendCallback sendCallback_;
    void* sendUserData_;
};

} // namespace wce2d
