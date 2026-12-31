#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace {
// match the game's control bounds so hooks can update them in place
struct Rect { int left, top, width, height; };
// identify the panel and read its bounds without copying the whole object
struct Panel { unsigned vtable; Rect rect; };

const auto imageBase = reinterpret_cast<char*>(GetModuleHandleW(nullptr));

// keep panels and controls on the same 800 by 600 coordinate system
struct Layout {
    int width, height;

    // recover the display dimensions from the game's scale factors
    static Layout fromScale(float sx, float sy) {
        return {int(800 * sx + 0.5f), int(600 * sy + 0.5f)};
    }

    // limit horizontal correction to displays wider than 4:3
    bool wide() const { return width * 3 > height * 4; }
    // center the 4:3 area between equal side margins
    int margin() const { return wide() ? (width - height * 4 / 3) / 2 : 0; }
    // use the limiting dimension to preserve the original proportions
    int pixels(int units) const {
        return wide() ? units * height / 600 : units * width / 800;
    }
    // reverse pixel truncation so repeated resolution changes do not shrink controls
    int units(int pixels) const {
        const int size = wide() ? height : width;
        const int value = pixels * (wide() ? 600 : 800);
        return (value + (value < 0 ? 1 - size : size - 1)) / size;
    }
};

// identify the hud on both game builds
bool isHud(const Panel* panel) {
    const auto rva = panel->vtable - reinterpret_cast<unsigned>(imageBase);
    return rva == 0x58D734 || rva == 0x59DCC4;
}

// let the main menu scene and backdrop fill the screen while the buttons stay centered
bool isMenuBackground(const Panel* panel, const char* control) {
    const auto rva = panel->vtable - reinterpret_cast<unsigned>(imageBase);
    if (rva != 0x58EEBC && rva != 0x5A597C) return false;
    const auto* menu = reinterpret_cast<const char*>(panel);
    return control == menu + 0x378 || control == menu + 0x117C;
}

// access game fields and stack variables at their original offsets
template<class T>
T& slot(char* frame, int offset) {
    return *reinterpret_cast<T*>(frame + offset);
}
}

// keep smaller panels centered within the 4:3 layout
extern "C" void __cdecl scalePanel(char* frame) {
    const auto* panel = slot<Panel*>(frame, -0xBC);
    const auto layout = Layout::fromScale(slot<float>(frame, -0x10), slot<float>(frame, -0x14));
    if (!layout.wide() || isHud(panel)) return;

    auto& rect = slot<Rect>(frame, -0x28);
    // extend the background and its clipping region to both screen edges
    if (panel->rect.left == 0 && panel->rect.width == 800 && slot<int>(frame, 0x10)) {
        rect.width = layout.width;
        return;
    }
    // respect the panel's separate size and position settings
    if (slot<int>(frame, 0x10))
        rect.width = layout.pixels(panel->rect.width);
    if (slot<int>(frame, 0x0C))
        rect.left = layout.margin() + layout.pixels(panel->rect.left);
}

// align the hover text and its background with the bottom left action bar
extern "C" void __cdecl anchorActionDescription(unsigned modeRva) {
    slot<int>(imageBase, modeRva) = 1;
}

// preserve control proportions and apply the side margin only once
extern "C" void __cdecl scaleControl(char* frame) {
    const auto* panel = slot<Panel*>(frame, -0x8C);
    auto* control = slot<char*>(frame, 8);
    auto& rect = slot<Rect>(frame, -0x18);

    // restore the 2:1 minimap before the game caches its size for zoom and fog
    if (isHud(panel)) {
        if (control == reinterpret_cast<const char*>(panel) + 0x5AB4)
            rect.width = 2 * rect.height;
        return;
    }
    const auto layout = Layout::fromScale(slot<float>(frame, -4), slot<float>(frame, -8));
    if (!layout.wide() || isMenuBackground(panel, control)) return;

    const auto& source = slot<Rect>(control, 4);
    const bool fullWidth = panel->rect.left == 0 && panel->rect.width == layout.width;
    const int margin = fullWidth ? layout.margin() : 0;
    rect.left = margin + layout.pixels(source.left);
    rect.width = layout.pixels(source.width);
}

// restore the original layout coordinates before resizing each control
extern "C" void __cdecl resizeControl(char* frame, char* control) {
    const auto* panel = slot<Panel*>(control, 0x38);
    if (isHud(panel) || isMenuBackground(panel, control)) return;
    const Layout next{slot<int>(frame, 8), slot<int>(frame, 12)};
    const Layout old{int(next.width / slot<float>(frame, -4) + 0.5f),
                     int(next.height / slot<float>(frame, -0x0C) + 0.5f)};
    const auto& source = slot<Rect>(control, 4);
    auto& rect = slot<Rect>(frame, -0x1C);
    rect.left = next.margin() + next.pixels(old.units(source.left - old.margin()));
    rect.width = next.pixels(old.units(source.width));
}

// keep the map image, fog, markers and click targets aligned
extern "C" void __cdecl scaleMap(float* x, const float* y) {
    if (*x > *y) *x = *y;
}
