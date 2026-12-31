#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstddef>

// access a native field at its offset in the supported game version
template<typename T>
T& member(void* object, size_t offset) {
    return *reinterpret_cast<T*>(static_cast<BYTE*>(object) + offset);
}

// resolve native calls even when the game loads at a different address
template<typename T>
T engine(DWORD address) {
    return reinterpret_cast<T>(reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr))
        + (address - 0x400000));
}

// call a native method on the supplied game object
template<typename... Args>
void gameCall(DWORD preferredAddress, void* self, Args... args) {
    engine<void(__thiscall*)(void*, Args...)>(preferredAddress)(self, args...);
}

struct GameString {
    char* data;
    unsigned length;
    GameString() = default;
    // let the game manage the text buffer for native string calls
    explicit GameString(const char* text) { gameCall(0x605680, this, text); }
    ~GameString() { gameCall(0x605890, this); }
};
