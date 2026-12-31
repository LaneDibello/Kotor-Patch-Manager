#pragma once
#include "engine.h"
#include "dynamic_gui.h"

// Native field offsets and function addresses for the supported GOG Aspyr executable.
namespace K2 {
constexpr DWORD PanelManager = 0x1C;
constexpr DWORD PanelControls = 0x24;
constexpr DWORD PanelControlCount = 0x28;
constexpr DWORD PanelLayout = 0x30;
constexpr DWORD LayoutControls = 0x34;
constexpr DWORD PanelFlags = 0x48;
constexpr DWORD ControlPressed = 0x50;
constexpr DWORD SliderValue = 0x78;
constexpr DWORD ListPrototype = 0x2DC;
constexpr DWORD SelectedRow = 0x2D6;

constexpr DWORD InitControl = 0x90DAA0;
constexpr DWORD BindEvent = 0x916D90;
constexpr DWORD Allocate = 0x921347;
constexpr DWORD ButtonConstructor = 0x512A40;
constexpr DWORD ButtonSize = 0x1D0;
constexpr DWORD ListCount = 0x624970;
constexpr DWORD ListElement = 0x6249F0;
constexpr DWORD SetRows = 0x91DD30;
constexpr DWORD SelectRow = 0x91C810;

constexpr int PreviewEvent = 0;
constexpr int ActivateEvent = 39;
}

// match the native control ids used in layout files
enum ControlKind { LabelType = 4, ButtonType = 6, SliderType = 8, ListType = 11 };
struct GuiList;
struct Control {
    GameString tag{};
    void* object = nullptr;
    DWORD record = 0;
    int type = 0;
    GuiList* binding = nullptr;
};

struct DynamicGui::Panel {
    BYTE native[0x68];
    // preserve native type information and panel methods
    void* methods[1 + 28];
    Control* controls;
    unsigned count;
    Input input;
    Cleanup cleanup;
    void* firstLink;
    bool shown;
};
static_assert(sizeof(void*) == 4);

// find the control registered under a layout tag
inline Control* controlByTag(DynamicGui::Panel* panel, const char* tag) {
    if (!panel || !tag) return nullptr;
    for (unsigned i = 0; i < panel->count; ++i)
        if (!strcmp(panel->controls[i].tag.data, tag)) return &panel->controls[i];
    return nullptr;
}

// reject empty or oversized resource names
inline bool validResRef(const char* name) {
    return name && *name && strnlen(name, 17) <= 16 && strcmp(name, "****");
}

// read control fields the same way for native and dynamic menus
struct Layout {
    void* gff;
    void* list;
    int count;
    explicit Layout(void* panel) : gff(member<void*>(panel, K2::PanelLayout)),
        list(static_cast<BYTE*>(panel) + K2::LayoutControls),
        count(gff ? engine<int(__thiscall*)(void*, void*)>(K2::ListCount)(gff, list) : 0) {}
    // locate a control record in the layout
    bool element(int i, DWORD& record) const {
        return engine<int(__thiscall*)(void*, DWORD*, void*, int)>(K2::ListElement)(gff, &record, list, i) != 0;
    }
    // read a numeric layout setting
    int number(DWORD record, const char* key) const {
        int found;
        return engine<int(__thiscall*)(void*, DWORD*, const char*, int*, int)>(0x624DE0)(
            gff, &record, key, &found, -1);
    }
    // support both current and legacy text reference formats
    int strRef(DWORD record, const char* key) const {
        int found;
        DWORD value = engine<DWORD(__thiscall*)(void*, DWORD*, const char*, int*, DWORD)>(
            0x624D60)(gff, &record, key, &found, 0xFFFFFFFF);
        return found ? int(value) : number(record, key);
    }
    // read a text field into a native game string
    bool text(DWORD record, const char* key, GameString& out) const {
        int found;
        GameString empty("");
        // pass the output buffer expected by ReadFieldCExoString
        engine<GameString*(__thiscall*)(void*, GameString*, DWORD*, const char*, int*,
            const GameString*)>(0x6250F0)(gff, &out, &record, key, &found, &empty);
        return found && out.data && *out.data;
    }
    // read resource names from current and older layouts
    bool resource(DWORD record, const char* key, char (&out)[17]) const {
        // leave room to terminate a full 16 byte resource name
        char empty[16]{};
        int found;
        engine<char*(__thiscall*)(void*, char*, DWORD*, const char*, int*, const char*)>(
            0x624FA0)(gff, out, &record, key, &found, empty);
        out[16] = 0;
        if (!found) {
            // support older layouts that store resource names as strings
            GameString old{};
            if (!text(record, key, old) || !validResRef(old.data)) {
                out[0] = 0;
                return false;
            }
            strcpy_s(out, old.data);
            return true;
        }
        if (validResRef(out)) return true;
        out[0] = 0;
        return false;
    }
};

using GuiPanel = DynamicGui::Panel;
bool loadBindings(GuiPanel*, const Layout&);
void releaseBindings(GuiPanel*);
int __cdecl setList(GuiPanel*, const char*, const char*, const DynamicGui::Row*, int, int);
int __cdecl selectedRow(GuiPanel*, const char*);
void openLayout(void* manager, const char* target);
void changeScriptMenu(void* manager, const char* layout);
void runGuiScript(const char* script, int value);
void bindSlider(GuiPanel*, const Control&, const Layout&);
void releaseSliders(GuiPanel*);
