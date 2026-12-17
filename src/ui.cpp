#include "ui.h"
#include <cstdio>

namespace wce2d {

#define ID_LISTBOX   101
#define ID_EDIT      102
#define ID_SEND      103
#define ID_STATUS    104

MainWindow::MainWindow()
    : hwnd_(NULL), listBox_(NULL), editBox_(NULL), sendButton_(NULL),
      statusText_(NULL), instance_(NULL),
      sendCallback_(NULL), sendUserData_(NULL) {}

MainWindow::~MainWindow() {}

static std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), NULL, 0);
    if (len <= 0) return L"";
    std::wstring out(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), &out[0], len);
    return out;
}

bool MainWindow::Create(HINSTANCE hInstance) {
    instance_ = hInstance;

    WNDCLASS wc;
    memset(&wc, 0, sizeof(wc));
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = TEXT("WindowsCE2DiscordMain");
    if (!RegisterClass(&wc)) return false;

    hwnd_ = CreateWindowEx(
        0, TEXT("WindowsCE2DiscordMain"), TEXT("WindowsCE2Discord"),
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, 480, 320,
        NULL, NULL, hInstance, this);
    return hwnd_ != NULL;
}

void MainWindow::Run() {
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
}

void MainWindow::SetSendCallback(SendCallback cb, void* userData) {
    sendCallback_ = cb;
    sendUserData_ = userData;
}

LRESULT CALLBACK MainWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    MainWindow* self = NULL;
    if (msg == WM_NCCREATE) {
        CREATESTRUCT* cs = reinterpret_cast<CREATESTRUCT*>(lParam);
        self = static_cast<MainWindow*>(cs->lpCreateParam);
        SetWindowLong(hwnd, GWL_USERDATA, reinterpret_cast<LONG>(self));
    } else {
        self = reinterpret_cast<MainWindow*>(GetWindowLong(hwnd, GWL_USERDATA));
    }

    switch (msg) {
        case WM_CREATE: {
            if (!self) break;
            CREATESTRUCT* cs = reinterpret_cast<CREATESTRUCT*>(lParam);
            self->hwnd_ = hwnd;
            self->listBox_ = CreateWindowEx(WS_EX_CLIENTEDGE, TEXT("LISTBOX"), NULL,
                WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY,
                0, 0, 100, 100, hwnd, reinterpret_cast<HMENU>(ID_LISTBOX), self->instance_, NULL);
            self->editBox_ = CreateWindowEx(WS_EX_CLIENTEDGE, TEXT("EDIT"), NULL,
                WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
                0, 0, 100, 24, hwnd, reinterpret_cast<HMENU>(ID_EDIT), self->instance_, NULL);
            self->sendButton_ = CreateWindowEx(0, TEXT("BUTTON"), TEXT("Send"),
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                0, 0, 100, 24, hwnd, reinterpret_cast<HMENU>(ID_SEND), self->instance_, NULL);
            self->statusText_ = CreateWindowEx(0, TEXT("STATIC"), TEXT("Starting..."),
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                0, 0, 100, 20, hwnd, reinterpret_cast<HMENU>(ID_STATUS), self->instance_, NULL);
            self->OnSize(cs->cx, cs->cy);
            break;
        }
        case WM_SIZE:
            if (self) self->OnSize(LOWORD(lParam), HIWORD(lParam));
            break;
        case WM_COMMAND:
            if (self && LOWORD(wParam) == ID_SEND && HIWORD(wParam) == BN_CLICKED)
                self->OnSendClicked();
            break;
        case WM_DESTROY:
            PostQuitMessage(0);
            break;
        default:
            return DefWindowProc(hwnd, msg, wParam, lParam);
    }
    return 0;
}

void MainWindow::OnSize(int width, int height) {
    const int editHeight = 26;
    const int statusHeight = 20;
    const int sendWidth = 70;
    if (width < 120) width = 120;
    if (height < 100) height = 100;
    if (listBox_) MoveWindow(listBox_, 4, 4, width - 8, height - editHeight - statusHeight - 16, TRUE);
    if (editBox_) MoveWindow(editBox_, 4, height - editHeight - statusHeight - 8, width - sendWidth - 16, editHeight, TRUE);
    if (sendButton_) MoveWindow(sendButton_, width - sendWidth - 8, height - editHeight - statusHeight - 8, sendWidth, editHeight, TRUE);
    if (statusText_) MoveWindow(statusText_, 4, height - statusHeight - 4, width - 8, statusHeight, TRUE);
}

void MainWindow::AddMessage(const std::string& text) {
    if (!listBox_) return;
    std::wstring wide = Utf8ToWide(text);
    int index = static_cast<int>(SendMessage(listBox_, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wide.c_str())));
    SendMessage(listBox_, LB_SETTOPINDEX, index, 0);
}

void MainWindow::SetStatus(const std::string& status) {
    if (!statusText_) return;
    std::wstring wide = Utf8ToWide(status);
    SetWindowText(statusText_, wide.c_str());
}

std::string MainWindow::GetInputText() {
    if (!editBox_) return "";
    int len = GetWindowTextLength(editBox_);
    std::wstring wide(len + 1, L'\0');
    GetWindowText(editBox_, &wide[0], len + 1);
    int bytes = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()), NULL, 0, NULL, NULL);
    if (bytes <= 0) return "";
    std::string out(bytes, '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()), &out[0], bytes, NULL, NULL);
    return out;
}

void MainWindow::ClearInput() {
    if (editBox_) SetWindowText(editBox_, TEXT(""));
}

void MainWindow::OnSendClicked() {
    if (sendCallback_) sendCallback_(sendUserData_, GetInputText());
}

} // namespace wce2d
