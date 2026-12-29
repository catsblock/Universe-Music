#pragma once
#include <windows.h>

struct Strings { const wchar_t *add, *play, *next, *stop, *next_in, *ready, *error, *filter, *seek, *volume; };

inline const Strings& strings() {
    static const Strings en{L"Add files", L"Play / Pause", L"Next", L"Stop", L"Next track in %d s",
        L"Double-click a track to play", L"This file cannot be played", L"Audio", L"Position", L"Volume"};
    static const Strings pt{L"Adicionar", L"Tocar / Pausar", L"Próxima", L"Parar", L"Próxima faixa em %d s",
        L"Clique duas vezes em uma faixa", L"Não foi possível tocar este arquivo", L"Áudio", L"Posição", L"Volume"};
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_PORTUGUESE ? pt : en;
}
