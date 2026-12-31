#include "gui_internal.h"
#include <algorithm>
#include <cstring>
#include <new>
#include <iterator>
#include <forward_list>
#include <string>

namespace {
using Panel = DynamicGui::Panel;

constexpr DWORD ConstructPanel = 0x90CB30;
constexpr DWORD DestroyPanel = 0x53A810;
constexpr DWORD StartLoadFromLayout = 0x90D2C0;
constexpr DWORD StopLoadFromLayout = 0x90DA20;
constexpr DWORD DefaultInput = 0x90CF20;
constexpr DWORD SetFocusControl = 0x90D080;
constexpr DWORD PushPanel = 0x90E9B0;
constexpr DWORD GetLayoutResRef = 0x61ABD0;

constexpr unsigned LayoutLoaded = 0x02;
constexpr unsigned PanelStateMask = 0x380;
constexpr unsigned ClosingState = 0x200;

bool isCancelEvent(int event) {
    return event == 40 || event == 46;
}

// match each layout control type to its native size and constructor
struct ControlType { size_t bytes; DWORD constructor; };
constexpr ControlType controlTypes[] = {
    // 4 label
    {0x148, 0x9179E0},
    // 5 highlighted label
    {0x1C0, 0x52A060},
    // 6 button
    {K2::ButtonSize, K2::ButtonConstructor},
    // 7 toggle button
    {0x2C8, 0x9185D0},
    // 8 slider
    {0x1C4, 0x918C90},
    // 9 scroll bar
    {0x190, 0x919FE0},
    // 10 progress bar
    {0x15C, 0x919890},
    // 11 list box
    {0x2F0, 0x91AEA0},
};

// allocate controls with the game allocator so the game can release them
void* allocate(size_t size) {
    return engine<void*(__cdecl*)(size_t)>(K2::Allocate)(size);
}

// find a native control by its layout tag
void* __cdecl findControl(Panel* panel, const char* tag) {
    auto control = controlByTag(panel, tag);
    return control ? control->object : nullptr;
}

// create all controls before the game connects their navigation links
bool loadControls(Panel* panel) {
    if (!(member<unsigned>(panel, K2::PanelFlags) & LayoutLoaded)) return false;
    Layout layout(panel);
    if (layout.count <= 0) return false;
    panel->controls = new(std::nothrow) Control[layout.count];
    if (!panel->controls) return false;
    for (int i = 0; i < layout.count; ++i) {
        DWORD record;
        if (!layout.element(i, record)) return false;
        int kind = layout.number(record, "CONTROLTYPE");
        if (kind < LabelType || kind > ListType) continue;
        auto& entry = panel->controls[panel->count];
        if (!layout.text(record, "TAG", entry.tag) || findControl(panel, entry.tag.data))
            return false;
        entry.record = record;
        entry.type = kind;
        const auto type = controlTypes[kind - LabelType];
        entry.object = allocate(type.bytes);
        if (!entry.object) return false;
        gameCall(type.constructor, entry.object);
        ++panel->count;
        gameCall(K2::InitControl, panel, entry.object, &entry.tag, 1, 1);
    }
    return panel->count && loadBindings(panel, layout);
}

void releaseButtons(void* owner);

// release each control through its native destructor
void releaseControl(void* object) {
    auto release = member<void*(__thiscall**)(void*, unsigned)>(object, 0)[0];
    release(object, 1);
}

// detach callbacks before destroying the panel and its controls
void* __fastcall destroy(Panel* panel, void*, unsigned flags) {
    if (panel->cleanup) panel->cleanup(panel);
    releaseBindings(panel);
    releaseSliders(panel);
    releaseButtons(panel);
    for (unsigned i = 0; i < panel->count; ++i) releaseControl(panel->controls[i].object);
    delete[] panel->controls;
    // prevent the game from revisiting freed controls
    member<int>(panel, K2::PanelControlCount) = 0;
    return engine<void*(__thiscall*)(void*, unsigned)>(DestroyPanel)(panel, flags);
}

// let the game retire visible panels after input handling finishes
void __cdecl closePanel(Panel* panel) {
    if (!panel) return;
    if (!panel->shown) {
        destroy(panel, nullptr, 1);
        return;
    }
    auto& flags = member<unsigned>(panel, K2::PanelFlags);
    flags = (flags & ~PanelStateMask) | ClosingState;
}

// let the menu handle input before the game applies default navigation
void __fastcall dispatch(Panel* panel, void*, int event, int state) {
    if (panel->input && panel->input(panel, event, state)) return;
    if (state && isCancelEvent(event)) closePanel(panel);
    else gameCall(DefaultInput, panel, event, state);
}

// prepare the panel so callers can fill lists before showing it
Panel* __cdecl createPanel(void* manager, const char* resref, DynamicGui::Input input) {
    if (!manager || !validResRef(resref)) return nullptr;
    char layout[16]{};
    std::memcpy(layout, resref, strlen(resref));

    auto memory = allocate(sizeof(Panel));
    if (!memory) return nullptr;
    auto panel = new(memory) Panel{};
    gameCall(ConstructPanel, panel, manager);
    panel->input = input;
    auto& methods = member<void**>(panel, 0);
    // Keep the RTTI pointer just before the vtable and override only this panel's methods.
    std::copy_n(methods - 1, std::size(panel->methods), panel->methods);
    methods = panel->methods + 1;
    methods[0] = reinterpret_cast<void*>(&destroy);
    methods[15] = reinterpret_cast<void*>(&dispatch);

    gameCall(StartLoadFromLayout, panel, layout, 1, 1);
    bool ready = loadControls(panel);
    gameCall(StopLoadFromLayout, panel);
    if (ready) return panel;
    closePanel(panel);
    return nullptr;
}

// give keyboard focus to the requested control or the first available link
int __cdecl showPanel(Panel* panel, const char* focusTag) {
    if (!panel || panel->shown) return 0;
    auto focus = focusTag ? findControl(panel, focusTag) : panel->firstLink;
    if (focusTag && !focus) return 0;
    gameCall(0x90CE80, panel);
    if (focus) gameCall(SetFocusControl, panel, focus, 0);
    panel->shown = true;
    gameCall(PushPanel, member<void*>(panel, K2::PanelManager), panel, 1, 1);
    return 1;
}

// match both the menu and tag so callbacks stay local to their menu
struct ButtonHandler {
    std::string menu, tag;
    DynamicGui::Click click;
    DynamicGui::Lifecycle bind, remove;
};
std::forward_list<ButtonHandler> handlers;

// find the handler registered for this menu and button
const ButtonHandler* lookupButton(const char* menu, const char* tag) {
    for (const auto& handler : handlers)
        if (!_stricmp(handler.menu.c_str(), menu) && handler.tag == tag) return &handler;
    return nullptr;
}

// register one handler per button before the layout loads
int __cdecl registerButton(const char* menu, const char* tag, DynamicGui::Click click,
                           DynamicGui::Lifecycle bind, DynamicGui::Lifecycle remove) {
    if (!validResRef(menu) || !tag || !*tag || !click || lookupButton(menu, tag)) return 0;
    handlers.push_front({menu, tag, click, bind, remove});
    return 1;
}

struct Link {
    void* owner;
    void* button;
    bool owned;
    const ButtonHandler* handler;
    char target[17];
    char script[17];
    int value;
    Link* next;
};
Link* links = nullptr;

// detach button handlers when their owner closes
void releaseButtons(void* owner) {
    auto cursor = &links;
    while (*cursor) {
        auto link = *cursor;
        if (link->owner != owner) {
            cursor = &link->next;
            continue;
        }
        *cursor = link->next;
        if (link->handler && link->handler->remove) link->handler->remove(link->button);
        if (link->owned) releaseControl(link->button);
        delete link;
    }
}

// dispatch the action assigned to the pressed button
void __fastcall activate(Link* link, void*, void* button) {
    // ignore the enter key release so the popup stays closed
    if (button != link->button || !member<int>(button, K2::ControlPressed)) return;
    auto manager = member<void*>(link->owner, K2::PanelManager);
    if (link->handler) {
        link->handler->click(manager, button);
        return;
    }
    if (*link->script) runGuiScript(link->script, link->value);
    else openLayout(manager, link->target);
}

// reject duplicate tags and ids so InitControl cannot replace another control
bool uniqueButton(const Layout& layout, int index, int id, const char* tag) {
    for (int i = 0; i < layout.count; ++i) {
        DWORD other;
        if (i == index || !layout.element(i, other)) continue;
        if (layout.number(other, "ID") == id) return false;
        GameString name{};
        if (layout.text(other, "TAG", name) && !_stricmp(name.data, tag)) return false;
    }
    return true;
}

// create a native button for a new layout entry
void* createButton(void* owner, GameString& tag) {
    const auto& type = controlTypes[ButtonType - LabelType];
    auto button = allocate(type.bytes);
    if (!button) return nullptr;
    gameCall(type.constructor, button);
    gameCall(K2::InitControl, owner, button, &tag, 1, 1);
    return button;
}

// connect layout buttons to their menu script or registered handler
void attachButtons(void* owner) {
    Layout layout(owner);
    if (layout.count <= 0) return;
    char menu[17]{};
    if (!handlers.empty() && member<void*>(layout.gff, 0x14)) {
        // use GetResRef to match callbacks to the loaded layout
        WORD type;
        gameCall(GetLayoutResRef, layout.gff, menu, &type);
    }
    // Dynamic panels already own their buttons. Native menus need new buttons for unused IDs.
    bool dynamic = member<void**>(owner, 0)[0] == reinterpret_cast<void*>(&destroy);
    for (int i = 0; i < layout.count; ++i) {
        DWORD record;
        if (!layout.element(i, record) || layout.number(record, "CONTROLTYPE") != ButtonType) continue;
        int id = layout.number(record, "ID");
        if (id < 0 || id > 0x7FFF) continue;
        auto existingButton = id < member<int>(owner, K2::PanelControlCount)
            ? member<void**>(owner, K2::PanelControls)[id] : nullptr;
        // leave existing game buttons untouched
        if ((dynamic && !existingButton) || (!dynamic && existingButton)) continue;
        char target[17]{}, script[17]{};
        GameString tag{};
        if (!layout.text(record, "TAG", tag)) continue;
        const ButtonHandler* handler = nullptr;
        // prefer layout actions over registered callbacks
        if (!layout.resource(record, "OPENGUI", target) &&
            !layout.resource(record, "ONCLICK", script)) {
            handler = lookupButton(menu, tag.data);
            if (!handler) continue;
        }
        if (!uniqueButton(layout, i, id, tag.data)) continue;
        if (dynamic && existingButton != findControl(static_cast<Panel*>(owner), tag.data)) continue;

        auto link = new(std::nothrow) Link{};
        if (!link) return;
        link->owner = owner;
        link->owned = !dynamic;
        link->button = existingButton;
        if (dynamic) {
            auto panel = static_cast<Panel*>(owner);
            if (!panel->firstLink) panel->firstLink = existingButton;
        } else {
            link->button = createButton(owner, tag);
            if (!link->button) { delete link; return; }
        }
        link->handler = handler;
        if (*target) strcpy_s(link->target, target);
        if (*script) {
            strcpy_s(link->script, script);
            link->value = layout.number(record, "VALUE");
        }
        link->next = links;
        links = link;
        if (link->handler && link->handler->bind) link->handler->bind(link->button);
        gameCall(K2::BindEvent, link->button, K2::ActivateEvent, link, &activate);
    }
}
}

// Open a child menu from a button or list without replacing its parent.
void openLayout(void* manager, const char* target) {
    auto child = createPanel(manager, target, nullptr);
    if (child && !showPanel(child, nullptr)) closePanel(child);
}

// ShowGUI and HideGUI share one panel. Other patches manage their own panels.
void changeScriptMenu(void* manager, const char* layout) {
    static Panel* active = nullptr;
    if (active) {
        closePanel(active);
        active = nullptr;
    }
    if (!*layout) return;

    active = createPanel(manager, layout, nullptr);
    if (!active) return;
    // Escape or a game-driven dismissal can also destroy the menu.
    active->cleanup = [](Panel* panel) {
        if (active == panel) active = nullptr;
    };
    if (!showPanel(active, nullptr)) closePanel(active);
}

// attach buttons while the game still has the layout open
extern "C" void __cdecl AttachGuiButtons(BYTE* frame) {
    attachButtons(member<void*>(frame - 0x0C, 0));
}

// remove button bindings before the game frees the panel
extern "C" void __cdecl ReleaseGuiButtons(BYTE* frame) {
    // This hook reads the owner from the original function stack frame.
    if (links) releaseButtons(member<void*>(frame - 0x24, 0));
}

// share the menu functions with other patches
extern "C" const DynamicGui* __cdecl CSWGuiDynamicV5() {
    static const DynamicGui api{createPanel, findControl, showPanel, closePanel,
        [](Panel* panel, DynamicGui::Cleanup fn) { panel->cleanup = fn; }, registerButton, setList, selectedRow};
    return &api;
}
