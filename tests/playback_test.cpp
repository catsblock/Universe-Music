#include <cassert>
#include "../src/Playback.h"
#include "../src/Store.h"

int main() {
    auto ok = [](const std::wstring& t) { return t != L"bad"; };
    um::Playback p;
    p.queue = {L"bad", L"a", L"b"};
    p.started();
    p.finished(1000);
    p.finished(5000);
    assert(p.deadline == 16000);
    assert(p.tick(15999, ok).empty());
    assert(p.tick(90000, ok) == L"a" && p.queue.size() == 1);
    p.started();
    p.finished(0);
    p.stopped();
    assert(p.tick(90000, ok).empty());
    p.finished(0);
    assert(!p.deadline);
    assert(p.take(9).empty() && p.take(0) == L"b");
    assert(p.advance(ok).empty());
    um::Saved s = um::decode(um::encode({35, {L"a", L"b\"c"}}));
    assert(s.volume == 35 && s.queue.size() == 1);
    assert(um::decode(L"x\na\n").queue.empty());
}
