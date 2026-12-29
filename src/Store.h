#pragma once
#include <deque>
#include <string>

namespace um {
struct Saved {
    int volume = 80;
    std::deque<std::wstring> queue;
};

inline std::wstring encode(const Saved& saved) {
    std::wstring text = std::to_wstring(saved.volume) + L'\n';
    for (const auto& path : saved.queue) text += path + L'\n';
    return text;
}

inline Saved decode(const std::wstring& text) {
    Saved saved;
    bool first = true;
    for (std::size_t start = 0, end; (end = text.find(L'\n', start)) != std::wstring::npos; start = end + 1) {
        std::wstring line = text.substr(start, end - start);
        if (first) {
            int value = 0;
            for (wchar_t c : line) {
                if (c < L'0' || c > L'9' || value > 100) return Saved{};
                value = value * 10 + (c - L'0');
            }
            saved.volume = value > 100 ? 100 : value;
            first = false;
        } else if (!line.empty() && line.find(L'"') == std::wstring::npos) {
            saved.queue.push_back(line);
        }
    }
    return saved;
}
}
