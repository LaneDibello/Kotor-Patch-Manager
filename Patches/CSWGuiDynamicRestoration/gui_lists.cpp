#include "gui_internal.h"
#include "two_da.h"
#include <charconv>
#include <string>
#include <vector>

struct Item {
    int title = -1, description = -1, value = -1;
    std::string target, script;
};

struct GuiList {
    GuiPanel* panel;
    void* list;
    void* description;
    std::vector<Item> items;
};

namespace {
// The game stores row indices in a signed 16-bit field.
constexpr int MaxListRows = 32767;
constexpr DWORD ButtonVTable = 0x989BAC;
constexpr DWORD LabelVTable = 0x98998C;

struct Extent { int left, top, width, height; };

// only bind list actions to list controls
Control* listByTag(GuiPanel* panel, const char* tag) {
    auto control = controlByTag(panel, tag);
    return control && control->type == ListType ? control : nullptr;
}

// ignore selections outside the visible list
int currentRow(GuiList* data) {
    int row = member<short>(data->list, K2::SelectedRow);
    return row >= 0 && size_t(row) < data->items.size() ? row : -1;
}

// show localized row text or clear an empty description
void talkText(void* params, int ref) {
    GameString text{};
    if (ref >= 0) gameCall(0x627E40, *engine<void**>(0xA11C10), &text, DWORD(ref));
    gameCall(0x915200, params, &text);
}

// preview mouse and keyboard selections without triggering their actions
void __fastcall preview(GuiList* data, void*, void*) {
    int row = currentRow(data);
    if (row < 0) return;
    auto label = member<BYTE*>(data->description, K2::ListPrototype);
    talkText(label + 0xF0, data->items[row].description);
    auto bounds = member<Extent>(label, 4);
    auto height = engine<int(__thiscall*)(void*)>(0x915C10);
    auto scale = engine<float(__cdecl*)()>(0x8D03C0);
    bounds.height = int(height(label + 0xD8) * scale());
    gameCall(0x917C40, label, &bounds);
    gameCall(K2::SetRows, data->description, &label, 1, 0, 0, 0);
    gameCall(K2::SelectRow, data->description, 0, 0);
}

// run the selected action only when the player activates the row
void __fastcall choose(GuiList* data, void*, void* control) {
    int row = currentRow(data);
    if (row < 0 || !member<int>(control, K2::ControlPressed)) return;
    const auto& item = data->items[row];
    if (!item.target.empty()) openLayout(member<void*>(data->panel, K2::PanelManager), item.target.c_str());
    else runGuiScript(item.script.c_str(), item.value);
}

// The list takes ownership of every constructed row, including partial results.
bool createRows(GuiList* data, void* prototype) {
    std::vector<void*> rows(data->items.size());
    int count = 0;
    for (const auto& item : data->items) {
        auto row = static_cast<BYTE*>(engine<void*(__cdecl*)(size_t)>(K2::Allocate)(K2::ButtonSize));
        if (!row) break;
        gameCall(K2::ButtonConstructor, row);
        auto init = reinterpret_cast<void(__thiscall*)(void*, Extent*, void*)>(
            member<void**>(row, 0)[0x98 / sizeof(void*)]);
        init(row, &member<Extent>(prototype, 4), prototype);
        talkText(row + 0x178, item.title);
        if (data->description) gameCall(K2::BindEvent, row, K2::PreviewEvent, data, &preview);
        rows[count++] = row;
    }
    gameCall(K2::SetRows, data->list, rows.data(), count, 1, 0, 0);
    return size_t(count) == rows.size();
}

// fill the list and select the requested starting row
bool populateList(GuiPanel* panel, Control* control, const char* descriptionTag,
                  std::vector<Item> items, int initial) {
    if (!control || control->binding) return false;
    auto prototype = member<void*>(control->object, K2::ListPrototype);
    if (!prototype || member<void**>(prototype, 0) != engine<void**>(ButtonVTable)) return false;
    void* description = nullptr;
    if (descriptionTag && *descriptionTag) {
        auto box = listByTag(panel, descriptionTag);
        if (!box || box == control || box->binding) return false;
        auto label = member<void*>(box->object, K2::ListPrototype);
        if (!label || member<void**>(label, 0) != engine<void**>(LabelVTable)) return false;
        description = box->object;
    }
    auto data = new(std::nothrow) GuiList{panel, control->object, description, std::move(items)};
    if (!data) return false;
    control->binding = data;
    if (!createRows(data, prototype)) return false;

    auto selectOnClick = reinterpret_cast<void(__thiscall*)(void*, int)>(
        member<void**>(data->list, 0)[0xA4 / sizeof(void*)]);
    selectOnClick(data->list, 1);
    gameCall(K2::BindEvent, data->list, K2::ActivateEvent, data, &choose);
    gameCall(K2::SelectRow, data->list, initial, 0);
    if (!panel->firstLink) panel->firstLink = data->list;
    return true;
}

// skip blank or invalid text references
int parseRef(const char* text) {
    int result;
    auto end = text + strlen(text);
    auto parsed = std::from_chars(text, end, result);
    return parsed.ec == std::errc{} && parsed.ptr == end ? result : -1;
}

// preserve the source row number when skipping blank titles
bool readRows(const Layout& layout, DWORD record, std::vector<Item>& rows) {
    char name[17]{}, script[17]{};
    GameString column{}, description{};
    layout.resource(record, "ONSELECT", script);
    if (layout.resource(record, "TABLE", name)) {
        if (!layout.text(record, "COLUMN", column)) return false;
        layout.text(record, "DESCCOLUMN", description);
        TwoDA table(name);
        int title = table.column(column.data), details = table.column(description.data);
        if (title < 0) return false;
        for (int i = 0; i < table.rows() && i < MaxListRows; ++i) {
            int ref = parseRef(table.cell(i, title));
            if (ref < 0) continue;
            rows.push_back({ref, parseRef(table.cell(i, details)), i, {}, script});
        }
        return true;
    }

    struct GffList { DWORD parent; char label[16]; } items{};
    if (!engine<int(__thiscall*)(void*, void*, DWORD*, const char*)>(0x6248C0)(
            layout.gff, &items, &record, "ITEMS")) return false;
    int count = engine<int(__thiscall*)(void*, void*)>(K2::ListCount)(layout.gff, &items);
    for (int i = 0; i < count && i < MaxListRows; ++i) {
        DWORD entry;
        if (!engine<int(__thiscall*)(void*, DWORD*, void*, int)>(K2::ListElement)(
                layout.gff, &entry, &items, i)) break;
        int ref = layout.strRef(entry, "STRREF");
        if (ref < 0) continue;
        char target[17]{}, action[17]{};
        Item item{ref, layout.strRef(entry, "DESCRIPTION"), i, {}, {}};
        if (layout.resource(entry, "OPENGUI", target)) item.target = target;
        item.script = layout.resource(entry, "ONSELECT", action) ? action : script;
        rows.push_back(std::move(item));
    }
    return true;
}
}

// connect layout lists and sliders to their actions
bool loadBindings(GuiPanel* panel, const Layout& layout) {
    for (unsigned i = 0; i < panel->count; ++i) {
        auto& control = panel->controls[i];
        if (control.type == SliderType) bindSlider(panel, control, layout);
        if (control.type != ListType) continue;
        std::vector<Item> items;
        if (!readRows(layout, control.record, items) || items.empty()) continue;
        GameString descriptionTag{};
        layout.text(control.record, "DESCBOX", descriptionTag);
        if (!populateList(panel, &control, descriptionTag.data, std::move(items), 0)) return false;
    }
    return true;
}

// release row data before the panel destroys its controls
void releaseBindings(GuiPanel* panel) {
    for (unsigned i = 0; i < panel->count; ++i) {
        auto data = panel->controls[i].binding;
        if (!data) continue;
        // detach the preview before the list frees its prototype
        if (data->description) gameCall(0x91B2A0, data->description);
        delete data;
        panel->controls[i].binding = nullptr;
    }
}

// let another patch supply its own menu choices
int __cdecl setList(GuiPanel* panel, const char* tag, const char* descriptionTag,
                    const DynamicGui::Row* rows, int count, int initial) {
    if (!rows || count <= 0 || count > MaxListRows || initial < 0 || initial >= count) return 0;
    std::vector<Item> items;
    items.reserve(count);
    for (int i = 0; i < count; ++i)
        items.push_back({rows[i].title, rows[i].description, i, {}, {}});
    return populateList(panel, listByTag(panel, tag), descriptionTag, std::move(items), initial);
}

// return the selected row or signal that nothing is selected
int __cdecl selectedRow(GuiPanel* panel, const char* tag) {
    auto control = listByTag(panel, tag);
    return control && control->binding ? currentRow(control->binding) : -1;
}
