// Copyright (c) 2026 Qingwu IME contributors.
// GPL-3.0-only.
//
// Thin C ABI around KuroCat's MIT-licensed Cairo cat renderer and physics.
// The desktop pet (scripts/qingwu-pet) owns the window, input socket, drag and
// menu; this library only turns Qingwu key events + the pointer into frames.
#include <cairo.h>
#include <X11/keysym.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "linux/src/CatRenderer.hpp"

namespace {

// The renderer's 360x320 canvas has a lot of transparent margin. The pet uses
// this fixed 240x240 viewport so its window hugs the cat and the keyboard.
constexpr double ViewX = 56.0;
constexpr double ViewY = 64.0;
constexpr double ViewW = 240.0;
constexpr double ViewH = 240.0;

// KuroCat's built-in look range is deliberately subtle for a desktop mascot.
// Qingwu amplifies the pointer offset around the head so the eyes, head and
// body lean follow the mouse in a much more readable way; the physics clamps
// the final yaw/pitch, so a far-away cursor simply pegs the pose instead of
// producing an out-of-range rotation.
constexpr double PointerGain = 2.4;
// Head/eye centre written back into the cropped viewport: the renderer draws
// the 360x320 canvas 1:1 and translates it by (-ViewX, -ViewY).
constexpr double HeadAnchorX = 184.0 - ViewX;
constexpr double HeadAnchorY = 124.0 - ViewY;

CatSettings g_settings;
CatPhysics g_physics;
InputEngine g_engine;
SkinSpec g_mimiSkin;
SkinSpec g_extraSkin;
std::string g_extraName;
KeyboardSkinSpec g_mimiKeyboard;
bool g_mimiTried = false;
bool g_mimiReady = false;
bool g_extraReady = false;
int g_pet_kind = 0;  // 0 = 梧小喵 black cat, 1 = loaded .kurocat skin
bool g_ready = false;
bool g_havePointer = false;
double g_pointerX = 180.0;
double g_pointerY = 110.0;
double g_releaseAt = 0.0;
PhysicalKey g_activeKey = PhysicalKey::None;
bool g_nextTapLeft = true;

PhysicalKey mapKeysym(unsigned int sym) {
    if (sym >= XK_a && sym <= XK_z) {
        static const PhysicalKey letters[26] = {
            PhysicalKey::A, PhysicalKey::B, PhysicalKey::C, PhysicalKey::D,
            PhysicalKey::E, PhysicalKey::F, PhysicalKey::G, PhysicalKey::H,
            PhysicalKey::I, PhysicalKey::J, PhysicalKey::K, PhysicalKey::L,
            PhysicalKey::M, PhysicalKey::N, PhysicalKey::O, PhysicalKey::P,
            PhysicalKey::Q, PhysicalKey::R, PhysicalKey::S, PhysicalKey::T,
            PhysicalKey::U, PhysicalKey::V, PhysicalKey::W, PhysicalKey::X,
            PhysicalKey::Y, PhysicalKey::Z};
        return letters[sym - XK_a];
    }
    if (sym >= XK_A && sym <= XK_Z) return mapKeysym(sym - XK_A + XK_a);
    if (sym >= XK_1 && sym <= XK_9) {
        return static_cast<PhysicalKey>(static_cast<int>(PhysicalKey::K1) +
                                        (int)(sym - XK_1));
    }
    if (sym == XK_0) return PhysicalKey::K0;
    // Keypad digits/operators produce their own keysyms; map them onto the
    // matching main-keyboard key so the paw still lands on the right cap.
    if (sym >= XK_KP_1 && sym <= XK_KP_9) {
        return static_cast<PhysicalKey>(static_cast<int>(PhysicalKey::K1) +
                                        (int)(sym - XK_KP_1));
    }
    if (sym == XK_KP_0) return PhysicalKey::K0;
    // Shifted punctuation reaches fcitx as the shifted keysym (!, @, ?, ...).
    // Map those back to the physical key that produced them instead of
    // falling back to a generic paw tap.
    switch (sym) {
        case XK_exclam: return PhysicalKey::K1;
        case XK_at: return PhysicalKey::K2;
        case XK_numbersign: return PhysicalKey::K3;
        case XK_dollar: return PhysicalKey::K4;
        case XK_percent: return PhysicalKey::K5;
        case XK_asciicircum: return PhysicalKey::K6;
        case XK_ampersand: return PhysicalKey::K7;
        case XK_asterisk: return PhysicalKey::K8;
        case XK_parenleft: return PhysicalKey::K9;
        case XK_parenright: return PhysicalKey::K0;
        case XK_underscore: return PhysicalKey::Minus;
        case XK_plus: return PhysicalKey::Equal;
        case XK_braceleft: return PhysicalKey::LeftBracket;
        case XK_braceright: return PhysicalKey::RightBracket;
        case XK_bar: return PhysicalKey::Backslash;
        case XK_colon: return PhysicalKey::Semicolon;
        case XK_quotedbl: return PhysicalKey::Quote;
        case XK_less: return PhysicalKey::Comma;
        case XK_greater: return PhysicalKey::Period;
        case XK_question: return PhysicalKey::Slash;
        case XK_asciitilde: return PhysicalKey::Grave;
        case XK_KP_Decimal: return PhysicalKey::Period;
        case XK_KP_Add: return PhysicalKey::Equal;
        case XK_KP_Subtract: return PhysicalKey::Minus;
        case XK_KP_Divide: return PhysicalKey::Slash;
        case XK_space: return PhysicalKey::Space;
        case XK_Return: case XK_KP_Enter: return PhysicalKey::Enter;
        case XK_BackSpace: return PhysicalKey::Backspace;
        case XK_Tab: return PhysicalKey::Tab;
        case XK_Escape: return PhysicalKey::Escape;
        case XK_Shift_L: return PhysicalKey::LeftShift;
        case XK_Shift_R: return PhysicalKey::RightShift;
        case XK_Control_L: return PhysicalKey::LeftControl;
        case XK_Control_R: return PhysicalKey::RightControl;
        case XK_Alt_L: return PhysicalKey::LeftOption;
        case XK_Alt_R: return PhysicalKey::RightOption;
        case XK_Super_L: return PhysicalKey::LeftCommand;
        case XK_Super_R: return PhysicalKey::RightCommand;
        case XK_Caps_Lock: return PhysicalKey::CapsLock;
        case XK_minus: return PhysicalKey::Minus;
        case XK_equal: return PhysicalKey::Equal;
        case XK_bracketleft: return PhysicalKey::LeftBracket;
        case XK_bracketright: return PhysicalKey::RightBracket;
        case XK_backslash: return PhysicalKey::Backslash;
        case XK_semicolon: return PhysicalKey::Semicolon;
        case XK_apostrophe: return PhysicalKey::Quote;
        case XK_comma: return PhysicalKey::Comma;
        case XK_period: return PhysicalKey::Period;
        case XK_slash: return PhysicalKey::Slash;
        case XK_grave: return PhysicalKey::Grave;
        case XK_Left: return PhysicalKey::ArrowLeft;
        case XK_Right: return PhysicalKey::ArrowRight;
        case XK_Up: return PhysicalKey::ArrowUp;
        case XK_Down: return PhysicalKey::ArrowDown;
        default: return PhysicalKey::None;
    }
}

std::string readFile(const std::string& path) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return {};
    std::string out;
    char buf[16384];
    std::size_t n;
    while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
    std::fclose(f);
    return out;
}

// The Qingwu New Year kitten is a normal KuroCat .kurocat / .kurokb skin:
// a cream-red-gold calico recolour of the MIT-licensed orangeWhite template,
// parsed by KuroCat's own open-source SkinSpec / KeyboardSkinSpec parsers.
void ensureMimiSkin() {
    if (g_mimiTried) return;
    g_mimiTried = true;
    std::vector<std::string> dirs;
    if (const char* override_dir = std::getenv("QINGWU_PET_DATA_DIR")) {
        if (*override_dir) dirs.push_back(override_dir);
    }
    dirs.push_back("/usr/share/qingwu/pet");
    dirs.push_back("/usr/local/share/qingwu/pet");
#ifdef QINGWU_PET_DATA_SOURCE
    dirs.push_back(QINGWU_PET_DATA_SOURCE);
#endif
    std::string skinErr, kbErr;
    for (const std::string& dir : dirs) {
        if (g_mimiSkin.name.empty()) {
            std::string bytes = readFile(dir + "/qingwu-mimi.kurocat");
            if (!bytes.empty() && !SkinSpec::parse(bytes, g_mimiSkin, skinErr)) {
                g_mimiSkin = SkinSpec();
            }
        }
        if (g_mimiKeyboard.name.empty()) {
            std::string bytes = readFile(dir + "/qingwu-mimi.kurokb");
            if (!bytes.empty()) {
                KeyboardSkinSpec parsed;
                if (KeyboardSkinSpec::parse(bytes, parsed, kbErr)) {
                    g_mimiKeyboard = std::move(parsed);
                }
            }
        }
    }
    if (g_mimiSkin.name.empty()) {
        // Fallback to KuroCat's polished built-in white/orange coat when the
        // data files are missing (never falls back to the black cat).
        g_mimiSkin = builtInSkin(CatCoatTheme::OrangeWhite);
        g_mimiSkin.name = "梧小咪·青梧新岁";
        g_mimiSkin.palette.iris = SkinColor::hex(0x36C2AC);
    }
    if (g_mimiKeyboard.name.empty()) {
        g_mimiKeyboard = KeyboardSkinSpec::builtInTheme(0);
        g_mimiKeyboard.name = "青梧新岁";
        g_mimiKeyboard.base = SkinColor::hex(0x400A0E);
        g_mimiKeyboard.deck = SkinColor::hex(0xA31B22);
        g_mimiKeyboard.key = SkinColor::hex(0xFFF7EF);
        g_mimiKeyboard.keyBorder = SkinColor::hex(0xC53030);
        g_mimiKeyboard.accent = SkinColor::hex(0xC53030);
        g_mimiKeyboard.mouseBody = SkinColor::hex(0xC53030);
        g_mimiKeyboard.mouseBorder = SkinColor::hex(0x560A10);
        g_mimiKeyboard.wheel = SkinColor::hex(0xF4C35C);
        g_mimiKeyboard.darkText = true;
    }
    g_mimiReady = true;
}

void initOnce() {
    if (g_ready) return;
    g_ready = true;
    g_settings.showKeyBadges = true;
    g_settings.showMouseBadges = true;
    g_settings.showKeyLegends = true;
    g_settings.keyboardMarquee = true;
    g_settings.whiteOutline = true;
    g_settings.petInteraction = true;
    g_settings.eyeTheme = EyeColorTheme::NeonChartreuse;

    const double now = nowSeconds();
    g_engine.lastKeyActivityTime = now;
    g_engine.lastMouseMoveTime = now;
    g_engine.lastCursorPos = {180.0f, 110.0f};
    g_engine.mouseVelocity = {0.0f, 0.0f};
}

void releaseKey() {
    if (g_activeKey == PhysicalKey::None) return;
    g_engine.activeKeys.erase(g_activeKey);
    g_engine.pressedOrder.erase(
        std::remove(g_engine.pressedOrder.begin(), g_engine.pressedOrder.end(),
                    g_activeKey),
        g_engine.pressedOrder.end());
    g_activeKey = PhysicalKey::None;
}

}  // namespace

extern "C" {

int qingwu_cat_view_width() { return (int)ViewW; }
int qingwu_cat_view_height() { return (int)ViewH; }

void qingwu_cat_init() { initOnce(); }

void qingwu_pet_set_kind(int kind) {
    initOnce();
    ensureMimiSkin();
    const int wanted = kind ? 1 : 0;
    const bool changed = g_extraReady || wanted != g_pet_kind;
    g_extraReady = false;
    g_extraName.clear();
    g_pet_kind = wanted;
    if (!changed) return;
    g_settings.eyeTheme = wanted ? EyeColorTheme::IceCyan
                                 : EyeColorTheme::NeonChartreuse;
    g_physics.triggerPluginBounce();
}

int qingwu_pet_get_kind() {
    initOnce();
    return g_pet_kind;
}

// Load any KuroCat `.kurocat` skin file (used for the community kitten skins
// in data/pet/skins). Returns 1 when parsed and applied, 0 on failure while
// keeping the current look untouched.
int qingwu_pet_set_skin_file(const char* path) {
    initOnce();
    ensureMimiSkin();
    if (!path || !*path) return 0;
    const std::string bytes = readFile(path);
    if (bytes.empty()) {
        std::fprintf(stderr, "qingwu-pet: 无法读取皮肤 %s\n", path);
        return 0;
    }
    SkinSpec parsed;
    std::string error;
    if (!SkinSpec::parse(bytes, parsed, error)) {
        std::fprintf(stderr, "qingwu-pet: 皮肤解析失败 %s: %s\n", path,
                     error.c_str());
        return 0;
    }
    g_extraSkin = std::move(parsed);
    g_extraName = g_extraSkin.name;
    g_extraReady = true;
    g_pet_kind = 1;
    g_settings.eyeTheme = EyeColorTheme::IceCyan;
    g_physics.triggerPluginBounce();
    return 1;
}

// Display name of the active non-classic skin, or "" for the classic black cat.
const char* qingwu_pet_get_skin_name() {
    initOnce();
    if (g_extraReady) return g_extraName.c_str();
    ensureMimiSkin();
    if (g_pet_kind == 1) return g_mimiSkin.name.c_str();
    return "";
}

void qingwu_cat_tick(double dt) {
    initOnce();
    const double now = nowSeconds();
    if (g_activeKey != PhysicalKey::None && now >= g_releaseAt) releaseKey();
    g_physics.step((float)std::clamp(dt, 0.0, 1.0 / 15.0), 0.0f, 0.0f,
                   (float)ViewW, g_engine, g_settings);
}

void qingwu_cat_key(unsigned int keysym) {
    initOnce();
    PhysicalKey key = mapKeysym(keysym);
    if (key == PhysicalKey::None) {
        // Punctuation outside the drawn keyboard still gets a paw tap.
        key = g_nextTapLeft ? PhysicalKey::F : PhysicalKey::J;
        g_nextTapLeft = !g_nextTapLeft;
    }
    releaseKey();
    const double now = nowSeconds();
    g_activeKey = key;
    g_engine.activeKeys.insert(key);
    g_engine.pressedOrder.erase(
        std::remove(g_engine.pressedOrder.begin(), g_engine.pressedOrder.end(),
                    key),
        g_engine.pressedOrder.end());
    g_engine.pressedOrder.push_back(key);
    g_engine.lastKeyActivityTime = now;
    g_physics.triggerKeyDown(key, g_settings);
    g_releaseAt = now + 0.10;
}

void qingwu_cat_commit() {
    initOnce();
    g_physics.triggerPluginBounce();
}

// Label of the keycap a keysym lands on, or "" when the key is not drawn.
// The desktop shell uses this for tests and debugging; the renderer itself
// still draws the key from the PhysicalKey passed to qingwu_cat_key().
const char* qingwu_cat_keycap_label(unsigned int keysym) {
    static std::string label;
    const PhysicalKey key = mapKeysym(keysym);
    label = key == PhysicalKey::None ? "" : keyBadgeLabel(key);
    return label.c_str();
}

void qingwu_cat_pet() {
    initOnce();
    g_physics.registerPetStroke({184.0f, 118.0f}, 24.0f, true, g_settings);
}

void qingwu_cat_pointer(double x, double y, double dt) {
    initOnce();
    const double now = nowSeconds();
    // The physics engine projects canvas positions through its own
    // window-width scale (winW / CanvasWidth). Feed it window pixels, not
    // canvas pixels: the fixed viewport crop is already accounted for by that
    // projection, so adding ViewX/ViewY here would make the cat look below and
    // to the right of the real cursor.
    const double cx = HeadAnchorX + (x - HeadAnchorX) * PointerGain;
    const double cy = HeadAnchorY + (y - HeadAnchorY) * PointerGain;
    if (!g_havePointer) {
        g_havePointer = true;
        g_pointerX = cx;
        g_pointerY = cy;
        g_engine.lastCursorPos = {(float)cx, (float)cy};
        return;
    }
    const double dx = cx - g_pointerX;
    const double dy = cy - g_pointerY;
    g_pointerX = cx;
    g_pointerY = cy;
    if (std::hypot(dx, dy) < 0.5) {
        g_engine.mouseVelocity = {0.0f, 0.0f};
        return;
    }
    g_engine.lastCursorPos = {(float)cx, (float)cy};
    g_engine.mouseVelocity = {
        (float)(dx / std::max(dt, 0.016)),
        (float)(dy / std::max(dt, 0.016))};
    g_engine.lastMouseMoveTime = now;
}

void qingwu_cat_render(unsigned char* data, int width, int height, int stride) {
    initOnce();
    cairo_surface_t* surface = cairo_image_surface_create_for_data(
        data, CAIRO_FORMAT_ARGB32, width, height, stride);
    cairo_t* cr = cairo_create(surface);
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgba(cr, 0, 0, 0, 0);
    cairo_paint(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
    cairo_scale(cr, (double)width / ViewW, (double)height / ViewH);
    cairo_translate(cr, -ViewX, -ViewY);
    if (g_extraReady) {
        CatRenderer::draw(cr, g_physics, g_settings, g_extraSkin,
                          g_mimiKeyboard);
    } else if (g_pet_kind == 1 && g_mimiReady) {
        CatRenderer::draw(cr, g_physics, g_settings, g_mimiSkin,
                          g_mimiKeyboard);
    } else {
        CatRenderer::draw(cr, g_physics, g_settings);
    }
    cairo_destroy(cr);
    cairo_surface_mark_dirty(surface);
    cairo_surface_destroy(surface);
}

}  // extern "C"
