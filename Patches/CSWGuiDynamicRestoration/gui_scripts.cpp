#include "gui_internal.h"
#include <forward_list>

// wait for the first GUI update before running scripts
static bool scriptsEnabled = false;

namespace {
constexpr DWORD Application = 0xA11C04;
constexpr DWORD ScriptVM = 0xA11C08;
constexpr DWORD GetPlayerId = 0x64C310;
constexpr DWORD RunScriptVar = 0xA149CC;
constexpr DWORD RunScript = 0x640AF0;

constexpr DWORD InvalidObjectId = 0x7F000000;
constexpr char RequestPrefix[] = "ShowGUI:";
constexpr size_t PrefixLength = sizeof(RequestPrefix) - 1;
}

// run menu scripts on the current player after character creation
void runGuiScript(const char* script, int value) {
    if (!scriptsEnabled || !validResRef(script)) return;
    auto app = *engine<void**>(Application);
    auto vm = *engine<void**>(ScriptVM);
    auto server = app ? member<void*>(app, 8) : nullptr;
    if (!server || !vm) return;
    DWORD player = engine<DWORD(__thiscall*)(void*)>(GetPlayerId)(server);
    if (player == InvalidObjectId) return;

    GameString name(script);
    // pass the control value through GetRunScriptVar and restore the previous value afterward
    auto& argument = *engine<int*>(RunScriptVar);
    int previous = argument;
    argument = value;
    engine<int(__thiscall*)(void*, GameString*, DWORD, int)>(RunScript)(vm, &name, player, 1);
    argument = previous;
}

namespace {
struct Slider {
    GuiPanel* panel;
    void* control;
    int last;
    char script[17];
};
std::forward_list<Slider> sliders;
// Only the last request before the next GUI update is kept.
struct MenuRequest {
    bool queued;
    char layout[17]; // Empty for HideGUI.
};
MenuRequest pending{};
}

// watch sliders that request a script when their value changes
void bindSlider(GuiPanel* panel, const Control& control, const Layout& layout) {
    if (!panel->firstLink) panel->firstLink = control.object;
    Slider slider{panel, control.object, member<int>(control.object, K2::SliderValue), {}};
    if (layout.resource(control.record, "ONCHANGE", slider.script))
        sliders.push_front(slider);
}

// stop watching sliders when their panel closes
void releaseSliders(GuiPanel* panel) {
    sliders.remove_if([panel](const Slider& slider) { return slider.panel == panel; });
}

// Let the script finish before changing the active menu.
extern "C" void __cdecl GuiScriptRequest(BYTE* frame) {
    auto message = member<GameString>(frame - 0x18, 0).data;
    if (!message) return;
    if (!strcmp(message, "HideGUI")) {
        pending = {true, {}};
    } else if (!strncmp(message, RequestPrefix, PrefixLength)) {
        const char* layout = message + PrefixLength;
        if (!validResRef(layout)) return;
        strcpy_s(pending.layout, layout);
        pending.queued = true;
    }
}

extern "C" void __cdecl GuiUpdate(void* manager) {
    scriptsEnabled = true;
    if (pending.queued) {
        auto request = pending;
        pending = {};
        changeScriptMenu(manager, request.layout);
    }
    // handle one slider change per update because a script may close its panel
    for (auto& slider : sliders) {
        int value = member<int>(slider.control, K2::SliderValue);
        if (value == slider.last || !slider.panel->shown) continue;
        slider.last = value;
        runGuiScript(slider.script, value);
        return;
    }
}
