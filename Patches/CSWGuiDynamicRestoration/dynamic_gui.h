#pragma once
#include <windows.h>

// handle input on the gui thread and return nonzero to stop further handling
struct DynamicGui {
    struct Panel;
    using Input = int (__cdecl*)(Panel*, int event, int state);
    Panel* (__cdecl* create)(void* manager, const char* resref, Input input);
    void* (__cdecl* find)(Panel*, const char* tag);
    int (__cdecl* show)(Panel*, const char* focusTag);
    // let the game retire visible panels and release unused panels immediately
    void (__cdecl* close)(Panel*);
    // clean up while controls are still available even on forced dismissal
    using Cleanup = void (__cdecl*)(Panel*);
    void (__cdecl* beforeDestroy)(Panel*, Cleanup);
    // register callbacks before the game loads the menu
    using Click = void (__cdecl*)(void* manager, void* button);
    using Lifecycle = void (__cdecl*)(void* button);
    int (__cdecl* bindButton)(const char*, const char*, Click, Lifecycle, Lifecycle);
    int registerButton(const char* menu, const char* tag, Click click,
                       Lifecycle bind = nullptr, Lifecycle remove = nullptr) const {
        return bindButton(menu, tag, click, bind, remove);
    }
    // copy the supplied rows so callers can release their list after setList
    struct Row { int title, description; };
    int (__cdecl* setList)(Panel*, const char* listTag, const char* descTag,
                           const Row*, int count, int selected);
    int (__cdecl* selectedRow)(Panel*, const char* listTag);
};

// connect to the loaded restoration patch
inline const DynamicGui* getDynamicGui() {
    auto module = GetModuleHandleW(L"cswgui-dynamic-restoration.dll");
    if (!module) return nullptr;
    using Getter = const DynamicGui* (__cdecl*)();
    auto get = reinterpret_cast<Getter>(GetProcAddress(module, "CSWGuiDynamicV5"));
    return get ? get() : nullptr;
}
