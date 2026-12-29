#include <windows.h>
#include <commdlg.h>
#include <mmsystem.h>
#include <string>
#include <vector>
#include "Playback.h"
#include "Strings.h"

namespace {
um::Playback state;
HWND window, list, status, buttons[4];

bool mci(const std::wstring& command) { return mciSendStringW(command.c_str(), nullptr, 0, window) == 0; }
bool exists(const std::wstring& path) { return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

void refresh() {
    SendMessageW(list, LB_RESETCONTENT, 0, 0);
    for (const auto& path : state.queue)
        SendMessageW(list, LB_ADDSTRING, 0, (LPARAM)(path.c_str() + path.find_last_of(L'\\') + 1));
}
void halt() { mci(L"close track"); state.stopped(); }
void play(const std::wstring& path) {
    if (path.empty()) return;
    halt();
    refresh();
    if (mci(L"open \"" + path + L"\" type mpegvideo alias track") && mci(L"play track notify")) {
        state.started();
        SetWindowTextW(status, path.c_str() + path.find_last_of(L'\\') + 1);
    } else {
        mci(L"close track");
        SetWindowTextW(status, strings().error);
    }
}
void toggle() {
    wchar_t mode[32]{};
    mciSendStringW(L"status track mode", mode, 32, nullptr);
    if (!wcscmp(mode, L"playing")) mci(L"pause track");
    else if (!wcscmp(mode, L"paused")) mci(L"resume track");
    else play(state.advance(exists));
}
void addFiles() {
    std::vector<wchar_t> buffer(32768);
    std::wstring filter = std::wstring(strings().filter) + L'\0' + L"*.mp3;*.wav;*.wma" + L'\0';
    OPENFILENAMEW dialog{sizeof(dialog)};
    dialog.hwndOwner = window;
    dialog.lpstrFilter = filter.c_str();
    dialog.lpstrFile = buffer.data();
    dialog.nMaxFile = (DWORD)buffer.size();
    dialog.Flags = OFN_EXPLORER | OFN_ALLOWMULTISELECT | OFN_FILEMUSTEXIST;
    if (!GetOpenFileNameW(&dialog)) return;
    std::wstring first = buffer.data();
    const wchar_t* name = buffer.data() + first.size() + 1;
    if (!*name) state.queue.push_back(first);
    for (; *name; name += wcslen(name) + 1) state.queue.push_back(first + L'\\' + name);
    refresh();
}
HWND child(const wchar_t* type, const wchar_t* text, DWORD style, int id) {
    HWND h = CreateWindowW(type, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, window, (HMENU)(INT_PTR)id, nullptr, nullptr);
    SendMessageW(h, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
    return h;
}
LRESULT CALLBACK proc(HWND h, UINT message, WPARAM w, LPARAM l) {
    switch (message) {
    case WM_CREATE: {
        window = h;
        const Strings& s = strings();
        const wchar_t* labels[4]{s.add, s.play, s.next, s.stop};
        for (int i = 0; i < 4; ++i) buttons[i] = child(L"BUTTON", labels[i], WS_TABSTOP, 100 + i);
        list = child(L"LISTBOX", L"", WS_TABSTOP | WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT, 200);
        status = child(L"STATIC", s.ready, SS_NOPREFIX | SS_ENDELLIPSIS, 0);
        SetTimer(h, 1, 250, nullptr);
        return 0;
    }
    case WM_SIZE:
        MoveWindow(list, 16, 16, LOWORD(l) - 32, HIWORD(l) - 112, TRUE);
        MoveWindow(status, 16, HIWORD(l) - 80, LOWORD(l) - 32, 24, TRUE);
        for (int i = 0; i < 4; ++i) MoveWindow(buttons[i], 16 + i * 112, HIWORD(l) - 48, 104, 32, TRUE);
        return 0;
    case WM_COMMAND:
        if (LOWORD(w) == 100) addFiles();
        else if (LOWORD(w) == 101) toggle();
        else if (LOWORD(w) == 102) play(state.advance(exists));
        else if (LOWORD(w) == 103) halt();
        else if (LOWORD(w) == 200 && HIWORD(w) == LBN_DBLCLK)
            play(state.take((size_t)SendMessageW(list, LB_GETCURSEL, 0, 0)));
        return 0;
    case MM_MCINOTIFY:
        if (w == MCI_NOTIFY_SUCCESSFUL) state.finished(GetTickCount64());
        return 0;
    case WM_TIMER:
        if (state.deadline) {
            uint64_t now = GetTickCount64();
            if (now < state.deadline) {
                wchar_t text[96];
                wsprintfW(text, strings().next_in, (int)((state.deadline - now + 999) / 1000));
                SetWindowTextW(status, text);
            } else {
                std::wstring track = state.tick(now, exists);
                if (track.empty()) SetWindowTextW(status, strings().ready);
                play(track);
            }
        }
        return 0;
    case WM_DESTROY:
        halt();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, message, w, l);
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    WNDCLASSW type{};
    type.lpfnWndProc = proc;
    type.hInstance = instance;
    type.hCursor = LoadCursor(nullptr, IDC_ARROW);
    type.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    type.lpszClassName = L"UniverseMusic";
    RegisterClassW(&type);
    HWND h = CreateWindowW(type.lpszClassName, L"Universe Music", WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 640, 480, nullptr, nullptr, instance, nullptr);
    ShowWindow(h, show);
    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0)
        if (!IsDialogMessageW(h, &message)) { TranslateMessage(&message); DispatchMessageW(&message); }
    return 0;
}
