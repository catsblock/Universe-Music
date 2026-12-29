#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <mmsystem.h>
#include <string>
#include <vector>
#include "Playback.h"
#include "Store.h"
#include "Strings.h"

namespace {
um::Playback state;
HWND window, list, status, buttons[4], seekBar, volumeBar, volumeLabel, timeLabel;
int volume = 80;
bool dragging = false;
std::wstring title;

bool mci(const std::wstring& command) { return mciSendStringW(command.c_str(), nullptr, 0, window) == 0; }
bool exists(const std::wstring& path) { return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

std::wstring dataFile() {
    wchar_t base[MAX_PATH]{};
    DWORD length = GetEnvironmentVariableW(L"APPDATA", base, MAX_PATH);
    if (!length || length >= MAX_PATH) return {};
    std::wstring folder = std::wstring(base) + L"\\UniverseMusic";
    CreateDirectoryW(folder.c_str(), nullptr);
    return folder + L"\\queue.dat";
}
void save() {
    std::wstring path = dataFile(), temp = path + L".tmp", text = um::encode({volume, state.queue});
    if (path.empty()) return;
    HANDLE file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD size = (DWORD)(text.size() * sizeof(wchar_t)), written = 0;
    bool ok = WriteFile(file, text.data(), size, &written, nullptr) && written == size;
    CloseHandle(file);
    if (ok) MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
}
void load() {
    HANDLE file = CreateFileW(dataFile().c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD size = GetFileSize(file, nullptr), read = 0;
    if (size <= (8u << 20)) {
        std::wstring text(size / sizeof(wchar_t), L'\0');
        if (ReadFile(file, &text[0], size & ~1u, &read, nullptr)) {
            um::Saved saved = um::decode(text);
            volume = saved.volume;
            state.queue = saved.queue;
        }
    }
    CloseHandle(file);
}
int query(const wchar_t* item) {
    wchar_t value[32]{};
    mciSendStringW((std::wstring(L"status track ") + item).c_str(), value, 32, nullptr);
    return _wtoi(value);
}
void setVolume() { mci(L"setaudio track volume to " + std::to_wstring(volume * 10)); }
void seek(int seconds) {
    wchar_t mode[32]{};
    mciSendStringW(L"status track mode", mode, 32, nullptr);
    if (!*mode || !mci(L"seek track to " + std::to_wstring(seconds * 1000LL)) || !mci(L"play track notify")) return;
    state.started();
    if (!wcscmp(mode, L"paused")) mci(L"pause track");
    SetWindowTextW(status, title.c_str());
}
void refresh() {
    save();
    SendMessageW(list, LB_RESETCONTENT, 0, 0);
    for (const auto& path : state.queue)
        SendMessageW(list, LB_ADDSTRING, 0, (LPARAM)(path.c_str() + path.find_last_of(L'\\') + 1));
}
void halt() { mci(L"close track"); state.stopped(); }
void play(const std::wstring& path) {
    if (path.empty()) { refresh(); return; }
    halt();
    refresh();
    title = path.substr(path.find_last_of(L'\\') + 1);
    if (mci(L"open \"" + path + L"\" type mpegvideo alias track") && mci(L"play track notify")) {
        state.started();
        mci(L"set track time format milliseconds");
        setVolume();
        SendMessageW(seekBar, TBM_SETRANGEMAX, TRUE, query(L"length") / 1000);
        SetWindowTextW(status, title.c_str());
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
        load();
        seekBar = child(TRACKBAR_CLASSW, s.seek, WS_TABSTOP | TBS_NOTICKS, 0);
        timeLabel = child(L"STATIC", L"0:00 / 0:00", SS_RIGHT, 0);
        volumeLabel = child(L"STATIC", s.volume, SS_RIGHT, 0);
        volumeBar = child(TRACKBAR_CLASSW, s.volume, WS_TABSTOP | TBS_NOTICKS, 0);
        SendMessageW(volumeBar, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
        SendMessageW(volumeBar, TBM_SETPOS, TRUE, volume);
        refresh();
        SetTimer(h, 1, 250, nullptr);
        return 0;
    }
    case WM_SIZE:
        MoveWindow(list, 16, 16, LOWORD(l) - 32, HIWORD(l) - 144, TRUE);
        MoveWindow(status, 16, HIWORD(l) - 120, LOWORD(l) - 32, 24, TRUE);
        for (int i = 0; i < 4; ++i) MoveWindow(buttons[i], 16 + i * 112, HIWORD(l) - 48, 104, 32, TRUE);
        MoveWindow(seekBar, 8, HIWORD(l) - 88, LOWORD(l) - 144, 32, TRUE);
        MoveWindow(timeLabel, LOWORD(l) - 128, HIWORD(l) - 80, 112, 24, TRUE);
        MoveWindow(volumeLabel, 464, HIWORD(l) - 40, 64, 24, TRUE);
        MoveWindow(volumeBar, 536, HIWORD(l) - 48, LOWORD(l) - 544, 32, TRUE);
        return 0;
    case WM_COMMAND:
        if (LOWORD(w) == 100) addFiles();
        else if (LOWORD(w) == 101) toggle();
        else if (LOWORD(w) == 102) play(state.advance(exists));
        else if (LOWORD(w) == 103) { halt(); SetWindowTextW(status, strings().ready); }
        else if (LOWORD(w) == 200 && HIWORD(w) == LBN_DBLCLK)
            play(state.take((size_t)SendMessageW(list, LB_GETCURSEL, 0, 0)));
        return 0;
    case WM_GETMINMAXINFO:
        ((MINMAXINFO*)l)->ptMinTrackSize = {680, 360};
        return 0;
    case WM_HSCROLL:
        if ((HWND)l == volumeBar) {
            volume = (int)SendMessageW(volumeBar, TBM_GETPOS, 0, 0);
            setVolume();
            if (LOWORD(w) == TB_ENDTRACK) save();
        } else if ((HWND)l == seekBar) {
            dragging = LOWORD(w) != TB_ENDTRACK;
            if (!dragging) seek((int)SendMessageW(seekBar, TBM_GETPOS, 0, 0));
        }
        return 0;
    case MM_MCINOTIFY:
        if (w == MCI_NOTIFY_SUCCESSFUL) state.finished(GetTickCount64());
        return 0;
    case WM_TIMER: {
        int position = query(L"position") / 1000, length = query(L"length") / 1000;
        wchar_t time[48];
        wsprintfW(time, L"%d:%02d / %d:%02d", position / 60, position % 60, length / 60, length % 60);
        wchar_t shown[48]{};
        GetWindowTextW(timeLabel, shown, 48);
        if (wcscmp(time, shown)) SetWindowTextW(timeLabel, time);
        if (!dragging) SendMessageW(seekBar, TBM_SETPOS, TRUE, position);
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
    }
    case WM_DESTROY:
        halt();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, message, w, l);
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_BAR_CLASSES};
    InitCommonControlsEx(&controls);
    WNDCLASSW type{};
    type.lpfnWndProc = proc;
    type.hInstance = instance;
    type.hCursor = LoadCursor(nullptr, IDC_ARROW);
    type.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    type.lpszClassName = L"UniverseMusic";
    RegisterClassW(&type);
    HWND h = CreateWindowW(type.lpszClassName, L"Universe Music", WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 720, 480, nullptr, nullptr, instance, nullptr);
    ShowWindow(h, show);
    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0)
        if (!IsDialogMessageW(h, &message)) { TranslateMessage(&message); DispatchMessageW(&message); }
    return 0;
}
