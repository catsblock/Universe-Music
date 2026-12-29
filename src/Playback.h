#pragma once
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>

namespace um {
constexpr uint64_t kCountdownMs = 15000;

struct Playback {
    std::deque<std::wstring> queue;
    uint64_t deadline = 0;
    bool active = false;

    void started() { deadline = 0; active = true; }
    void stopped() { deadline = 0; active = false; }
    void finished(uint64_t now) {
        if (!active) return;
        active = false;
        deadline = now + kCountdownMs;
    }
    template <class Playable> std::wstring advance(Playable playable) {
        deadline = 0;
        while (!queue.empty()) {
            std::wstring track = queue.front();
            queue.pop_front();
            if (playable(track)) return track;
        }
        return {};
    }
    template <class Playable> std::wstring tick(uint64_t now, Playable playable) {
        return deadline && now >= deadline ? advance(playable) : std::wstring();
    }
    std::wstring take(std::size_t index) {
        if (index >= queue.size()) return {};
        std::wstring track = queue[index];
        queue.erase(queue.begin() + index);
        return track;
    }
};
}
