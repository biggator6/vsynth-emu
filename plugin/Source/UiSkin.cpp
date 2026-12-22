// The skins' palettes, and the one worn and kept (UiSkin.h, v720)
#include "UiSkin.h"
#include "PluginAppFolder.h"
#include <algorithm>
#include <atomic>

namespace Skins {

namespace {

constexpr const char* kKey = "skin";   // the setting's name

// Every skin holds, by VSynthEmuEditorTest (EditorSkinTest.cpp): text 4.5:1 or more on all it is written on, a colour
// that means something 3:1 or more on a panel, and onLit 4.5:1 or more on the accent and every block's colour
constexpr Skin kSkins[] = {
    { .id = "dark",
      .name = "Dark",
      .light = false,
      .ground = 0xFF141518,
      .header = 0xFF0F1012,
      .panel = 0xFF1C1E22,
      .raised = 0xFF24272D,
      .lower = 0xFF1A1C20,
      .field = 0xFF0F1012,
      .edge = 0xFF2C2F36,
      .divider = 0xFF2A2D33,
      .track = 0xFF33363D,
      .text = 0xFFECEDEF,
      .label = 0xFFA3A8B2,
      .muted = 0xFF8E949F,
      .dim = 0xFF6B717C,
      .accent = 0xFFF5A524,
      .mod = 0xFF46C2E0,
      .ready = 0xFF5FD28B,
      .warning = 0xFFE8743B,
      .onLit = 0xFF141518,
      .onChosen = 0xFF000000,
      .whiteKey = 0xFFC9CCD2,
      .blackKey = 0xFF141518,
      .zoneLift = 0.1f,
      .blocks = { 0xFFF5A524, 0xFFFF6B8A, 0xFFB9A3FF, 0xFF5B8CFF, 0xFFA8D34B, 0xFFC9CCD2 } },
    { .id = "light",
      .name = "Light",
      .light = true,
      .ground = 0xFFECEEF1,
      .header = 0xFFE1E4E9,
      .panel = 0xFFFFFFFF,
      .raised = 0xFFD3D8E0,
      .lower = 0xFFF6F7F9,
      .field = 0xFFF0F2F5,
      .edge = 0xFFC9CED6,
      .divider = 0xFFCDD2DA,
      .track = 0xFFC3C8D1,
      .text = 0xFF1A1C20,
      .label = 0xFF454B56,
      .muted = 0xFF535A66,
      .dim = 0xFF7A818D,
      .accent = 0xFF8F5400,
      .mod = 0xFF006A82,
      .ready = 0xFF14693A,
      .warning = 0xFFA83A0C,
      .onLit = 0xFFFFFFFF,
      .onChosen = 0xFFFFFFFF,
      .whiteKey = 0xFFFFFFFF,
      .blackKey = 0xFF24272D,
      .zoneLift = 0.06f,
      .blocks = { 0xFF8F5400, 0xFFB82249, 0xFF6845C4, 0xFF2152CC, 0xFF466B00, 0xFF565D68 } },
    { .id = "contrast",
      .name = "High contrast",
      .light = false,
      .ground = 0xFF000000,
      .header = 0xFF000000,
      .panel = 0xFF0A0A0B,
      .raised = 0xFF2A2B2E,
      .lower = 0xFF000000,
      .field = 0xFF000000,
      .edge = 0xFF8A8D94,
      .divider = 0xFF5C5F66,
      .track = 0xFF5C5F66,
      .text = 0xFFFFFFFF,
      .label = 0xFFE8EAED,
      .muted = 0xFFD0D3D8,
      .dim = 0xFFA6A9B0,
      .accent = 0xFFFFC21A,
      .mod = 0xFF5CE6FF,
      .ready = 0xFF74FFA6,
      .warning = 0xFFFF9A5C,
      .onLit = 0xFF000000,
      .onChosen = 0xFF000000,
      .whiteKey = 0xFFFFFFFF,
      .blackKey = 0xFF000000,
      .zoneLift = 0.1f,
      .blocks = { 0xFFFFC21A, 0xFFFF93A9, 0xFFCFC0FF, 0xFF86B2FF, 0xFFC4F25A, 0xFFE8EAED } },
};

std::atomic<const Skin*> g_worn { &kSkins[0] };   // written on the message thread, where all that reads it draws

}

std::span<const Skin> all() {
    return kSkins;
}

const Skin& worn() {
    return *g_worn.load(std::memory_order_acquire);
}

void wear(const Skin& skin) {
    g_worn.store(&skin, std::memory_order_release);
}

const Skin& kept() {
    const juce::String id = appSettings()->getValue(kKey);
    const auto* it = std::ranges::find(kSkins, id, [](const Skin& s) { return juce::String(s.id); });
    return it != std::end(kSkins) ? *it : kSkins[0];
}

void keep(const Skin& skin) {
    keepSetting(kKey, skin.id);
}

}
