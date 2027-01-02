// Copyright (c) 2026 Qingwu IME contributors.
// GPL-3.0-only.
//
// Thin C ABI around KuroCat's MIT-licensed Cairo cat renderer and physics.
// The desktop pet (scripts/qingwu-pet) owns the window, input socket, drag and
// menu; this library only turns Qingwu key events + the pointer into frames.
#include <cairo.h>
#include <X11/keysym.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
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

// ---------------------------------------------------------------------------
// Whale-girl companion "鲸鱼娘·大肥鱼"
//
// Port of qianyiai/KuroCat's MIT-licensed DaFeiYuRenderer (which builds on
// PC2005-cloud/dsh-pet's sprites and character design). The four expression
// sprites are bundled under data/pet/whale/ (converted losslessly from the
// upstream WebP files to PNG so Cairo can load them directly). This is an
// independent render kind: it never enters the `.kurocat` cat skin system and
// only reacts to Qingwu input events fed through the C ABI above.
// ---------------------------------------------------------------------------

constexpr double kWhalePI = 3.14159265358979323846;
constexpr double kWhaleNativeW = 224.0;
constexpr double kWhaleNativeH = 278.0;
// The 360x320 renderer canvas is cropped to a 240x240 viewport at (56, 64).
// The whale is placed to fill that viewport while sitting behind the shared
// KuroCat keyboard deck (x=109..281, y=242..287).
constexpr double kWhaleCharX = 184.0;
constexpr double kWhaleBaseY = 303.0;
constexpr double kWhaleDrawW = 212.0;
constexpr double kWhalePivotOff = 48.0;
constexpr double kWhaleClipBottom = 291.0;
constexpr double kWhaleViewRight = ViewX + ViewW;

struct WhaleSprites {
    cairo_surface_t* idle = nullptr;
    cairo_surface_t* blink = nullptr;
    cairo_surface_t* shy = nullptr;
    cairo_surface_t* happy = nullptr;
    cairo_surface_t* neutralBlink = nullptr;
    cairo_surface_t* bangs = nullptr;
    bool tried = false;
    bool ready = false;
};
WhaleSprites g_whaleSprites;

struct WhalePoint {
    double x = 0.0;
    double y = 0.0;
};

struct WhaleHand {
    double x = 0.0;
    double y = 0.0;
    double tx = 0.0;
    double ty = 0.0;
    double lastAt = -1000.0;
    double squash = 0.0;
};

struct WhaleTail {
    double relX = 84.0;
    double relY = -38.0;
    double activeWag = 0.0;
    double wagPhaseX = 0.0;
    double wagPhaseY = 0.0;
    double slapUntil = -1000.0;
    double slapTargetX = 260.0;
    double slapTargetY = 252.0;
    double squash = 0.0;
    double phase = 0.0;
};

struct WhaleRipple {
    double x = 0.0;
    double y = 0.0;
    double r = 0.0;
    double life = 0.0;
};

struct WhaleParticle {
    double x = 0.0;
    double y = 0.0;
    double vx = 0.0;
    double vy = 0.0;
    double life = 1.0;
    int kind = 0;  // 0 = water drop, 1 = heart
};

struct WhaleState {
    double time = 0.0;
    std::vector<double> keyTimes;
    double typingHeat = 0.0;
    double blush = 0.0;
    int moodTier = 0;
    double moodChangedAt = -1000.0;
    double nextBlinkAt = 4.0;
    double blinkUntil = 0.0;
    double happyUntil = -1000.0;
    double shyUntil = -1000.0;
    double lastPetAt = -1000.0;
    double lastKeyAt = -1000.0;
    double lastKeyGazeAt = -1000.0;
    double lastKeyPtX = 200.0;
    double lastKeyPtY = 252.0;
    double pointerX = 180.0;
    double pointerY = 150.0;
    double lastPointerMoveAt = -1000.0;
    bool havePointer = false;
    double eyeGazeX = 0.0;
    double eyeGazeY = 0.0;
    double eyeGazeTargetX = 0.0;
    double eyeGazeTargetY = 0.0;
    double bodyShiftX = 0.0;
    double bodyShiftVel = 0.0;
    double bodyShiftTarget = 0.0;
    double bodyTilt = 0.0;
    double bodyTiltVel = 0.0;
    double bodyTiltTarget = 0.0;
    double bodyBob = 0.0;
    WhaleHand leftHand;
    WhaleHand rightHand;
    WhaleTail tail;
    bool handsInitialized = false;
    std::vector<WhaleRipple> ripples;
    std::vector<WhaleParticle> particles;
    uint32_t rng = 0x51a7c0deu;
};
WhaleState g_whale;

double whaleRand(WhaleState& s) {
    s.rng = s.rng * 1664525u + 1013904223u;
    return static_cast<double>((s.rng >> 8) & 0xFFFFFFu) / 16777216.0;
}

struct WhaleGeom {
    double charCenterX = 0.0;
    double charBaseY = 0.0;
    double drawW = kWhaleDrawW;
    double drawH = kWhaleDrawW * kWhaleNativeH / kWhaleNativeW;
    double pivotOff = kWhalePivotOff;
    double pivotY = 0.0;
};

WhaleGeom computeWhaleGeom(const WhaleState& s) {
    WhaleGeom g;
    g.drawW = kWhaleDrawW;
    g.drawH = g.drawW * kWhaleNativeH / kWhaleNativeW;
    g.pivotOff = kWhalePivotOff;
    const double breath = std::sin(s.time * 3.4) * 2.2 + s.bodyBob * 3.4;
    g.charCenterX = kWhaleCharX + s.bodyShiftX;
    g.charBaseY = kWhaleBaseY + breath;
    g.pivotY = g.charBaseY - g.pivotOff;
    return g;
}

WhalePoint whalePoint(const WhaleState& s, const WhaleGeom& g, double nx, double ny) {
    const double lx = (nx - 0.5) * g.drawW;
    const double ly = ny * g.drawH - g.drawH + g.pivotOff;
    const double c = std::cos(s.bodyTilt);
    const double sn = std::sin(s.bodyTilt);
    return {g.charCenterX + lx * c - ly * sn,
            g.pivotY + lx * sn + ly * c};
}

void whaleSnapPose(WhaleState& s) {
    const WhaleGeom g = computeWhaleGeom(s);
    const WhalePoint shL = whalePoint(s, g, 0.39, 0.653);
    const WhalePoint shR = whalePoint(s, g, 0.61, 0.653);
    s.leftHand.x = s.leftHand.tx = shL.x - 15.0;
    s.leftHand.y = s.leftHand.ty = shL.y + 34.0;
    s.rightHand.x = s.rightHand.tx = shR.x + 15.0;
    s.rightHand.y = s.rightHand.ty = shR.y + 34.0;
    s.leftHand.squash = s.rightHand.squash = 0.0;
    const WhalePoint root = whalePoint(s, g, 0.56, 0.785);
    const double maxIdleOffX = std::clamp(kWhaleViewRight - 26.0 - root.x, 54.0, 86.0);
    s.tail.relX = maxIdleOffX;
    s.tail.relY = -38.0;
    s.tail.phase = 0.0;
    s.tail.squash = 0.0;
    s.tail.activeWag = 0.0;
    s.handsInitialized = true;
}

void resetWhaleState() {
    g_whale = WhaleState();
    g_whale.rng = 0x51a7c0deu;
    g_whale.nextBlinkAt = 3.8 + whaleRand(g_whale) * 2.4;
    whaleSnapPose(g_whale);
}

cairo_surface_t* loadWhalePng(const std::string& path) {
    cairo_surface_t* raw = cairo_image_surface_create_from_png(path.c_str());
    if (!raw) return nullptr;
    if (cairo_surface_status(raw) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(raw);
        return nullptr;
    }
    const int w = cairo_image_surface_get_width(raw);
    const int h = cairo_image_surface_get_height(raw);
    if (w != static_cast<int>(kWhaleNativeW) ||
        h != static_cast<int>(kWhaleNativeH)) {
        cairo_surface_destroy(raw);
        return nullptr;
    }
    cairo_surface_t* out =
        cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
    cairo_t* cr = cairo_create(out);
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgb(cr, 0, 0, 0);
    cairo_paint(cr);
    cairo_set_source_surface(cr, raw, 0, 0);
    cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_NEAREST);
    cairo_paint(cr);
    cairo_destroy(cr);
    cairo_surface_destroy(raw);
    cairo_surface_flush(out);
    return out;
}

double whaleSmoothstep01(double t) {
    const double c = std::clamp(t, 0.0, 1.0);
    return c * c * (3.0 - 2.0 * c);
}

double whaleNeutralBlinkWeight(int x, int y) {
    struct Rect { int l, t, r, b; };
    static constexpr Rect rects[2] = {
        {62, 120, 105, 151}, {119, 120, 158, 151}};
    constexpr double feather = 3.0;
    double weight = 0.0;
    for (const Rect& r : rects) {
        const double outsideX = std::max({double(r.l - x), double(x - r.r), 0.0});
        const double outsideY = std::max({double(r.t - y), double(y - r.b), 0.0});
        const double outside = std::max(outsideX, outsideY);
        weight = std::max(weight, 1.0 - whaleSmoothstep01(outside / feather));
    }
    return weight;
}

cairo_surface_t* buildWhaleNeutralBlink(cairo_surface_t* idle,
                                        cairo_surface_t* blink) {
    const int w = static_cast<int>(kWhaleNativeW);
    const int h = static_cast<int>(kWhaleNativeH);
    if (!idle || !blink) return nullptr;
    cairo_surface_t* out = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
    if (cairo_surface_status(out) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(out);
        return nullptr;
    }
    cairo_surface_flush(idle);
    cairo_surface_flush(blink);
    cairo_surface_flush(out);
    const int srcStride = cairo_image_surface_get_stride(idle);
    const int blinkStride = cairo_image_surface_get_stride(blink);
    const int dstStride = cairo_image_surface_get_stride(out);
    const uint8_t* src = cairo_image_surface_get_data(idle);
    const uint8_t* lids = cairo_image_surface_get_data(blink);
    uint8_t* dst = cairo_image_surface_get_data(out);
    for (int y = 0; y < h; ++y) {
        std::memcpy(dst + y * dstStride, src + y * srcStride,
                    static_cast<size_t>(w) * 4);
    }
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const double weight = whaleNeutralBlinkWeight(x, y);
            if (weight <= 0.0) continue;
            const uint32_t* ip = reinterpret_cast<const uint32_t*>(
                src + y * srcStride) + x;
            const uint32_t* bp = reinterpret_cast<const uint32_t*>(
                lids + y * blinkStride) + x;
            uint32_t* dp = reinterpret_cast<uint32_t*>(dst + y * dstStride) + x;
            const uint32_t a = *ip, b = *bp;
            auto mix = [weight](uint32_t ca, uint32_t cb) {
                return static_cast<uint32_t>(
                    std::lround(ca * (1.0 - weight) + cb * weight));
            };
            const uint32_t oa = mix((a >> 24) & 0xff, (b >> 24) & 0xff);
            const uint32_t orr = mix((a >> 16) & 0xff, (b >> 16) & 0xff);
            const uint32_t og = mix((a >> 8) & 0xff, (b >> 8) & 0xff);
            const uint32_t ob = mix(a & 0xff, b & 0xff);
            *dp = (oa << 24) | (orr << 16) | (og << 8) | ob;
        }
    }
    cairo_surface_mark_dirty(out);
    return out;
}

cairo_surface_t* buildWhaleBangs(cairo_surface_t* idle) {
    if (!idle) return nullptr;
    constexpr int cropX = 60, cropY = 105, cropW = 102, cropH = 42;
    cairo_surface_t* out =
        cairo_image_surface_create(CAIRO_FORMAT_ARGB32, cropW, cropH);
    if (cairo_surface_status(out) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(out);
        return nullptr;
    }
    cairo_surface_flush(idle);
    cairo_surface_flush(out);
    const int srcStride = cairo_image_surface_get_stride(idle);
    const int dstStride = cairo_image_surface_get_stride(out);
    const uint8_t* src = cairo_image_surface_get_data(idle);
    uint8_t* dst = cairo_image_surface_get_data(out);
    std::memset(dst, 0, static_cast<size_t>(dstStride) * cropH);
    for (int ly = 0; ly < cropH; ++ly) {
        const int y = cropY + ly;
        for (int lx = 0; lx < cropW; ++lx) {
            const int x = cropX + lx;
            const uint32_t* sp = reinterpret_cast<const uint32_t*>(
                src + y * srcStride) + x;
            const uint32_t p = *sp;
            const uint32_t a = (p >> 24) & 0xff;
            const uint32_t r = (p >> 16) & 0xff;
            const uint32_t g = (p >> 8) & 0xff;
            const uint32_t b = p & 0xff;
            const bool inCenterBangs =
                (x >= 96 && x <= 122 && y <= 137) ||
                (x >= 100 && x <= 118 && y <= 141);
            const bool inOuterHair = (x <= 69 || x >= 149) && y <= 145;
            const bool isHairPixel =
                a > 90 && ((r < 175 && b + 6 >= r) ||
                           (r < 125 && g < 120 && b < 165));
            if ((inCenterBangs || inOuterHair) && isHairPixel) {
                *reinterpret_cast<uint32_t*>(dst + ly * dstStride + lx * 4) = p;
            }
        }
    }
    cairo_surface_mark_dirty(out);
    return out;
}

bool ensureWhaleSprites() {
    if (g_whaleSprites.tried) return g_whaleSprites.ready;
    g_whaleSprites.tried = true;
    std::vector<std::string> dirs;
    if (const char* override_dir = std::getenv("QINGWU_PET_DATA_DIR")) {
        if (*override_dir) dirs.push_back(override_dir);
    }
    dirs.push_back("/usr/share/qingwu/pet");
    dirs.push_back("/usr/local/share/qingwu/pet");
#ifdef QINGWU_PET_DATA_SOURCE
    dirs.push_back(QINGWU_PET_DATA_SOURCE);
#endif
    std::string root;
    for (const std::string& dir : dirs) {
        const std::string candidate = dir + "/whale";
        if (!readFile(candidate + "/notail_idle.png").empty()) {
            root = candidate;
            break;
        }
    }
    if (root.empty()) {
        std::fprintf(stderr, "qingwu-pet: 未找到鲸鱼娘精灵 data/pet/whale\n");
        return false;
    }
    g_whaleSprites.idle = loadWhalePng(root + "/notail_idle.png");
    g_whaleSprites.blink = loadWhalePng(root + "/notail_blink.png");
    g_whaleSprites.shy = loadWhalePng(root + "/notail_shy.png");
    g_whaleSprites.happy = loadWhalePng(root + "/notail_happy2.png");
    if (!g_whaleSprites.idle || !g_whaleSprites.blink ||
        !g_whaleSprites.shy || !g_whaleSprites.happy) {
        std::fprintf(stderr, "qingwu-pet: 鲸鱼娘精灵加载失败\n");
        return false;
    }
    g_whaleSprites.neutralBlink =
        buildWhaleNeutralBlink(g_whaleSprites.idle, g_whaleSprites.blink);
    g_whaleSprites.bangs = buildWhaleBangs(g_whaleSprites.idle);
    g_whaleSprites.ready = true;
    return true;
}

int whaleExpression(const WhaleState& s) {
    if (s.time < s.happyUntil || s.moodTier == 2) return 3;  // happy
    if (s.time < s.shyUntil || s.moodTier == 1) return 2;    // shy
    if (s.time < s.blinkUntil) return 1;                     // blink
    return 0;                                                // idle
}

void whaleSpawnParticle(WhaleState& s, double x, double y, int kind,
                        bool dropSpread) {
    WhaleParticle p;
    p.x = x + (whaleRand(s) - 0.5) * (dropSpread ? 28.0 : 48.0);
    p.y = y + (whaleRand(s) - 0.5) * 16.0;
    p.vx = (whaleRand(s) - 0.5) * (dropSpread ? 2.2 : 0.8);
    p.vy = -1.1 - whaleRand(s) * 1.2;
    p.life = 1.0;
    p.kind = kind;
    s.particles.push_back(p);
    if (s.particles.size() > 64) {
        s.particles.erase(s.particles.begin(),
                          s.particles.begin() + (s.particles.size() - 64));
    }
}

void whaleOnKey(PhysicalKey key) {
    WhaleState& s = g_whale;
    const double now = s.time;
    s.lastKeyAt = now;
    s.lastKeyGazeAt = now;
    const Pt pt = KeyboardLayout::canvasPointForKey(key);
    s.lastKeyPtX = pt.x;
    s.lastKeyPtY = pt.y;
    s.keyTimes.push_back(now);
    if (s.keyTimes.size() > 256) {
        s.keyTimes.erase(s.keyTimes.begin(),
                         s.keyTimes.begin() + (s.keyTimes.size() - 256));
    }
    s.bodyBob = std::min(1.1, s.bodyBob + 0.72);
    // The right edge of the drawn keyboard is handled by the whale tail, which
    // slaps the key with a water ripple and splash particles; the left/middle
    // keys are hit by the round chibi hands.
    const bool rightEdge = pt.x > 236.0;
    const double normX =
        std::clamp((pt.x - 195.0) / (172.0 * 0.46), -1.0, 1.0);
    if (rightEdge) {
        s.tail.slapUntil = now + 0.22;
        s.tail.slapTargetX = pt.x;
        s.tail.slapTargetY = pt.y;
        s.tail.squash = 1.0;
        s.bodyTiltTarget = normX >= 0.0 ? -0.07 : 0.055;
        s.bodyShiftTarget = normX >= 0.0 ? -6.0 : 6.0;
        s.ripples.push_back({pt.x, pt.y, 6.0, 1.0});
        s.ripples.push_back({pt.x, pt.y, 2.0, 0.85});
        if (s.ripples.size() > 12) {
            s.ripples.erase(s.ripples.begin(),
                            s.ripples.begin() + (s.ripples.size() - 12));
        }
        for (int i = 0; i < 3; ++i) {
            whaleSpawnParticle(s, pt.x, pt.y - 8.0, 0, true);
        }
    } else {
        const bool leftSide = pt.x < 191.0;
        WhaleHand& h = leftSide ? s.leftHand : s.rightHand;
        h.tx = pt.x;
        h.ty = pt.y;
        h.lastAt = now;
        h.squash = 1.0;
        s.bodyTiltTarget = std::clamp((pt.x - 184.0) / 172.0 * 0.14,
                                      -0.10, 0.10);
        s.bodyShiftTarget = std::clamp((pt.x - 184.0) * 0.12, -8.0, 8.0);
    }
}

void whaleOnCommit() {
    WhaleState& s = g_whale;
    s.happyUntil = s.time + 1.6;
    s.bodyBob = std::min(1.2, s.bodyBob + 1.0);
    for (int i = 0; i < 3; ++i) {
        whaleSpawnParticle(s, kWhaleCharX, 136.0, 1, false);
    }
}

void whaleOnPet() {
    WhaleState& s = g_whale;
    if (s.time - s.lastPetAt < 1.2) {
        // Repeated petting turns the shy reaction into a happy one.
        s.happyUntil = s.time + 1.5;
        s.shyUntil = std::min(s.shyUntil, s.time + 0.15);
        for (int i = 0; i < 2; ++i) {
            whaleSpawnParticle(s, kWhaleCharX, 136.0, 1, false);
        }
    } else {
        s.shyUntil = s.time + 1.8;
    }
    s.lastPetAt = s.time;
    s.bodyBob = std::min(1.0, s.bodyBob + 0.7);
}

void whaleOnPointer(double x, double y, double /*dt*/) {
    WhaleState& s = g_whale;
    // Viewport coordinates -> canvas coordinates (the sprite lives on the
    // 360x320 canvas, rendered through the 240x240 crop).
    const double cx = x + ViewX;
    const double cy = y + ViewY;
    if (!s.havePointer) {
        s.havePointer = true;
        s.pointerX = cx;
        s.pointerY = cy;
        return;
    }
    const double dx = cx - s.pointerX;
    const double dy = cy - s.pointerY;
    s.pointerX = cx;
    s.pointerY = cy;
    if (std::hypot(dx, dy) > 0.5) s.lastPointerMoveAt = s.time;
}

void whaleTick(double dt) {
    WhaleState& s = g_whale;
    dt = std::clamp(dt, 0.0, 0.1);
    if (dt <= 0.0) return;
    s.time += dt;
    if (!s.handsInitialized) whaleSnapPose(s);

    // Calm 2.8s typing-speed window + hysteresis-locked blush mood.
    while (!s.keyTimes.empty() && s.time - s.keyTimes.front() > 2.8) {
        s.keyTimes.erase(s.keyTimes.begin());
    }
    const double typingCPS = static_cast<double>(s.keyTimes.size()) / 2.8;
    const double heatTarget =
        std::clamp((typingCPS - 2.4) / 5.4, 0.0, 1.0);
    if (heatTarget > s.typingHeat) {
        s.typingHeat += (heatTarget - s.typingHeat) * (1.0 - std::exp(-2.2 * dt));
    } else {
        s.typingHeat += (heatTarget - s.typingHeat) * (1.0 - std::exp(-0.65 * dt));
    }

    const double dwell = s.time - s.moodChangedAt;
    if (s.moodTier == 0) {
        if (s.typingHeat >= 0.40 && dwell >= 1.4) {
            s.moodTier = 1;
            s.moodChangedAt = s.time;
        }
    } else if (s.moodTier == 1) {
        if (s.typingHeat >= 0.78 && dwell >= 1.8) {
            s.moodTier = 2;
            s.moodChangedAt = s.time;
        } else if (s.typingHeat < 0.22 && dwell >= 2.2) {
            s.moodTier = 0;
            s.moodChangedAt = s.time;
        }
    } else if (s.moodTier == 2) {
        if (s.typingHeat < 0.55 && dwell >= 2.2) {
            s.moodTier = 1;
            s.moodChangedAt = s.time;
        }
    }

    const bool happyNow = s.time < s.happyUntil || s.moodTier == 2;
    const bool shyNow = s.time < s.shyUntil || s.moodTier == 1;
    const double targetBlush = std::max({
        s.typingHeat * 0.92,
        happyNow ? 0.45 : 0.0,
        shyNow ? 0.55 : 0.0,
        s.moodTier == 2 ? 0.85 : 0.0,
    });
    s.blush += (targetBlush - s.blush) * (1.0 - std::exp(-3.2 * dt));

    // Natural calm blinking every 4.5 - 7.2 s.
    if (s.time >= s.nextBlinkAt) {
        s.blinkUntil = s.time + 0.135;
        s.nextBlinkAt = s.time + 4.5 + whaleRand(s) * 2.7;
    }

    s.bodyBob *= std::exp(-12.0 * dt);
    const bool typingRecently =
        (s.time - s.lastKeyAt < 0.45) || s.tail.slapUntil > s.time;
    if (happyNow) {
        s.bodyShiftTarget = 0.0;
        s.bodyTiltTarget = std::sin(s.time * 8.0) * 0.03;
    } else if (!typingRecently) {
        s.bodyShiftTarget = 0.0;
        s.bodyTiltTarget = 0.0;
    }

    // Body spring physics (same feel as the upstream renderer).
    const int steps = std::max(1, static_cast<int>(std::ceil(dt * 240.0)));
    const double h = dt / steps;
    for (int i = 0; i < steps; ++i) {
        const double shiftAcc =
            (s.bodyShiftTarget - s.bodyShiftX) * 160.0 - s.bodyShiftVel * 18.0;
        s.bodyShiftVel += shiftAcc * h;
        s.bodyShiftX += s.bodyShiftVel * h;
        const double tiltAcc =
            (s.bodyTiltTarget - s.bodyTilt) * 180.0 - s.bodyTiltVel * 17.0;
        s.bodyTiltVel += tiltAcc * h;
        s.bodyTilt += s.bodyTiltVel * h;
    }

    const WhaleGeom g = computeWhaleGeom(s);

    // Gaze: look at the pointer, briefly glance at keys while typing.
    double gazeTx = 0.0, gazeTy = 0.0;
    bool hasTarget = false;
    const bool keyGaze =
        (s.time - s.lastKeyGazeAt < 0.95) &&
        (s.lastKeyGazeAt > s.lastPointerMoveAt || !s.havePointer);
    WhalePoint target{0.0, 0.0};
    if (keyGaze) {
        target = {s.lastKeyPtX, s.lastKeyPtY};
        hasTarget = true;
    } else if (s.havePointer) {
        target = {s.pointerX, s.pointerY};
        hasTarget = true;
    }
    if (hasTarget) {
        const WhalePoint eye = whalePoint(s, g, 0.49, 0.495);
        const double dx = target.x - eye.x;
        const double dy = target.y - eye.y;
        const double c = std::cos(-s.bodyTilt);
        const double sn = std::sin(-s.bodyTilt);
        const double lx = dx * c - dy * sn;
        const double ly = dx * sn + dy * c;
        gazeTx = std::clamp(lx / 21.0, -4.6, 4.6);
        gazeTy = std::clamp(ly / 29.0, -4.3, 4.3);
    }
    s.eyeGazeTargetX = gazeTx;
    s.eyeGazeTargetY = gazeTy;
    const double gazeRate = hasTarget ? 20.0 : 8.5;
    const double gazeLerp = 1.0 - std::exp(-gazeRate * dt);
    s.eyeGazeX += (gazeTx - s.eyeGazeX) * gazeLerp;
    s.eyeGazeY += (gazeTy - s.eyeGazeY) * gazeLerp;

    // Whale tail: idle wag, or slap the targeted right-edge key.
    const WhalePoint tailRoot = whalePoint(s, g, 0.56, 0.785);
    const double wagSpeed = happyNow ? 0.015
                                     : (s.typingHeat > 0.45
                                            ? 0.014
                                            : (s.time - s.lastKeyAt < 0.55
                                                   ? 0.0082
                                                   : 0.0042));
    const double wagRate = wagSpeed * 1000.0;
    s.tail.wagPhaseX =
        std::fmod(s.tail.wagPhaseX + dt * wagRate, 2.0 * kWhalePI);
    s.tail.wagPhaseY =
        std::fmod(s.tail.wagPhaseY + dt * wagRate * 1.15, 2.0 * kWhalePI);
    const double idleWag =
        std::sin(s.tail.wagPhaseX) *
        (happyNow ? 0.34 : 0.16 + s.typingHeat * 0.16);
    const double maxIdleOffX =
        std::clamp(kWhaleViewRight - 26.0 - tailRoot.x, 54.0, 86.0);
    const double idleOffX = maxIdleOffX + std::sin(s.tail.wagPhaseX) * 9.0;
    const double idleOffY = -38.0 + std::cos(s.tail.wagPhaseY) * 7.0;
    const bool holdingSlap = s.tail.slapUntil > s.time;
    const double targetPhase = holdingSlap ? 1.0 : 0.0;
    s.tail.phase += (targetPhase - s.tail.phase) * (1.0 - std::exp(-34.0 * dt));
    if (s.tail.phase < 0.002 && targetPhase == 0.0) s.tail.phase = 0.0;
    const double slapOffX = s.tail.slapTargetX - tailRoot.x;
    const double slapOffY = s.tail.slapTargetY - tailRoot.y;
    const double targetRelX =
        idleOffX + (slapOffX - idleOffX) * s.tail.phase;
    const double targetRelY =
        idleOffY + (slapOffY - idleOffY) * s.tail.phase;
    const double tLerp = 1.0 - std::exp(-36.0 * dt);
    s.tail.relX += (targetRelX - s.tail.relX) * tLerp;
    s.tail.relY += (targetRelY - s.tail.relY) * tLerp;
    s.tail.squash *= std::exp(-11.0 * dt);
    s.tail.activeWag = idleWag * (1.0 - s.tail.phase) - 0.08 * s.tail.phase;

    // Chibi sleeves and round hands.
    const WhalePoint shL = whalePoint(s, g, 0.39, 0.653);
    const WhalePoint shR = whalePoint(s, g, 0.61, 0.653);
    auto updateHand = [&](WhaleHand& h, bool left, const WhalePoint& sh) {
        double tx = sh.x + (left ? -15.0 : 15.0);
        double ty = sh.y + 34.0;
        if (happyNow) {
            const double cheer = std::sin(s.time * 8.0) * 5.0;
            tx = sh.x + (left ? -14.0 : 14.0);
            ty = sh.y + 4.0 + (left ? cheer : -cheer);
        } else if (s.time - h.lastAt < 0.38) {
            tx = h.tx;
            ty = h.ty;
        }
        const double lerp = 1.0 - std::exp(-26.0 * dt);
        h.x += (tx - h.x) * lerp;
        h.y += (ty - h.y) * lerp;
        h.squash *= std::exp(-14.0 * dt);
    };
    updateHand(s.leftHand, true, shL);
    updateHand(s.rightHand, false, shR);

    // Ripples and splash / heart particles.
    for (std::size_t i = s.ripples.size(); i-- > 0;) {
        WhaleRipple& rp = s.ripples[i];
        rp.r += 58.0 * dt;
        rp.life -= 2.2 * dt;
        if (rp.life <= 0.0) s.ripples.erase(s.ripples.begin() + i);
    }
    for (std::size_t i = s.particles.size(); i-- > 0;) {
        WhaleParticle& p = s.particles[i];
        p.x += p.vx * dt * 60.0;
        p.y += p.vy * dt * 60.0;
        p.life -= 1.25 * dt;
        if (p.life <= 0.0) s.particles.erase(s.particles.begin() + i);
    }
    if (happyNow && whaleRand(s) < 1.0 - std::exp(-3.6 * dt)) {
        whaleSpawnParticle(s, g.charCenterX, 130.0, 1, false);
    }
}

// --- Cairo drawing helpers --------------------------------------------------

void whaleEllipse(cairo_t* cr, double cx, double cy, double rx, double ry) {
    cairo_save(cr);
    cairo_translate(cr, cx, cy);
    cairo_scale(cr, rx, ry);
    cairo_arc(cr, 0.0, 0.0, 1.0, 0.0, 2.0 * kWhalePI);
    cairo_restore(cr);
}

void whaleQuadratic(cairo_t* cr, double cx, double cy, double ex, double ey) {
    double x0 = 0.0, y0 = 0.0;
    cairo_get_current_point(cr, &x0, &y0);
    cairo_curve_to(cr, x0 + 2.0 / 3.0 * (cx - x0),
                   y0 + 2.0 / 3.0 * (cy - y0),
                   ex + 2.0 / 3.0 * (cx - ex),
                   ey + 2.0 / 3.0 * (cy - ey), ex, ey);
}

struct WhalePt2 { double x, y; };

void whaleTraceClosedSpline(cairo_t* cr, const WhalePt2* pts, int n) {
    if (n < 3) return;
    cairo_move_to(cr, pts[0].x, pts[0].y);
    for (int i = 0; i < n; ++i) {
        const WhalePt2& p0 = pts[(i - 1 + n) % n];
        const WhalePt2& p1 = pts[i];
        const WhalePt2& p2 = pts[(i + 1) % n];
        const WhalePt2& p3 = pts[(i + 2) % n];
        const double cp1x = p1.x + (p2.x - p0.x) / 6.0;
        const double cp1y = p1.y + (p2.y - p0.y) / 6.0;
        const double cp2x = p2.x - (p3.x - p1.x) / 6.0;
        const double cp2y = p2.y - (p3.y - p1.y) / 6.0;
        cairo_curve_to(cr, cp1x, cp1y, cp2x, cp2y, p2.x, p2.y);
    }
    cairo_close_path(cr);
}

void drawWhaleLiveEyes(cairo_t* cr, double gazeX, double gazeY,
                       cairo_surface_t* bangs) {
    static const WhalePt2 leftEye[10] = {
        {69.8, 132.8}, {76.0, 128.0}, {85.0, 127.4}, {93.5, 129.4},
        {97.2, 134.5}, {95.5, 143.5}, {89.0, 147.2}, {80.0, 147.2},
        {72.5, 143.8}, {69.8, 138.0}};
    static const WhalePt2 rightEye[10] = {
        {120.8, 134.5}, {124.5, 129.2}, {133.5, 127.2}, {142.5, 128.0},
        {148.2, 132.8}, {148.2, 138.0}, {145.5, 143.8}, {138.0, 147.2},
        {129.0, 147.2}, {122.5, 143.5}};
    struct Eye {
        int side;
        double ix, iy, irx, iry;
        const WhalePt2* pts;
    };
    const Eye eyes[2] = {
        {-1, 84.5, 137.4, 9.7, 10.2, leftEye},
        {1, 133.5, 137.2, 9.8, 10.2, rightEye},
    };

    for (const Eye& e : eyes) {
        cairo_save(cr);
        whaleTraceClosedSpline(cr, e.pts, 10);
        cairo_clip(cr);

        // 1) Warm anime sclera + cool-lavender upper-lash cast shadow.
        cairo_pattern_t* sclera =
            cairo_pattern_create_linear(0.0, 127.0, 0.0, 146.0);
        cairo_pattern_add_color_stop_rgb(sclera, 0.0, 192 / 255.0,
                                         180 / 255.0, 200 / 255.0);
        cairo_pattern_add_color_stop_rgb(sclera, 0.28, 232 / 255.0,
                                         220 / 255.0, 226 / 255.0);
        cairo_pattern_add_color_stop_rgb(sclera, 0.58, 246 / 255.0,
                                         236 / 255.0, 240 / 255.0);
        cairo_pattern_add_color_stop_rgb(sclera, 1.0, 250 / 255.0,
                                         243 / 255.0, 245 / 255.0);
        cairo_set_source(cr, sclera);
        cairo_rectangle(cr, e.ix - 18.0, 125.0, 36.0, 25.0);
        cairo_fill(cr);
        cairo_pattern_destroy(sclera);

        // 2) Moving ocean-sapphire iris.
        const double icx = e.ix + gazeX;
        const double icy = e.iy + gazeY;
        cairo_set_source_rgb(cr, 0x1a / 255.0, 0x24 / 255.0, 0x46 / 255.0);
        whaleEllipse(cr, icx, icy, e.irx, e.iry);
        cairo_fill(cr);

        cairo_pattern_t* iris = cairo_pattern_create_linear(
            icx, icy - e.iry * 0.92, icx, icy + e.iry * 0.92);
        cairo_pattern_add_color_stop_rgb(iris, 0.0, 0x16 / 255.0,
                                         0x26 / 255.0, 0x54 / 255.0);
        cairo_pattern_add_color_stop_rgb(iris, 0.36, 0x28 / 255.0,
                                         0x40 / 255.0, 0x7c / 255.0);
        cairo_pattern_add_color_stop_rgb(iris, 0.66, 0x58 / 255.0,
                                         0x98 / 255.0, 0xca / 255.0);
        cairo_pattern_add_color_stop_rgb(iris, 0.88, 0xb6 / 255.0,
                                         0xe4 / 255.0, 0xf6 / 255.0);
        cairo_pattern_add_color_stop_rgb(iris, 1.0, 0x90 / 255.0,
                                         0xb8 / 255.0, 0xcc / 255.0);
        cairo_set_source(cr, iris);
        whaleEllipse(cr, icx, icy, e.irx * 0.91, e.iry * 0.91);
        cairo_fill(cr);
        cairo_pattern_destroy(iris);

        cairo_set_source_rgba(cr, 164 / 255.0, 226 / 255.0, 248 / 255.0, 0.62);
        whaleEllipse(cr, icx, icy + e.iry * 0.44, e.irx * 0.62, e.iry * 0.30);
        cairo_fill(cr);

        // Deep central pupil with subtle gaze parallax.
        const double pcx = icx + gazeX * 0.22;
        const double pcy = icy + gazeY * 0.22 - 0.4;
        const double prx = e.irx * 0.42;
        const double pry = e.iry * 0.46;
        cairo_set_source_rgba(cr, 10 / 255.0, 30 / 255.0, 74 / 255.0, 0.92);
        whaleEllipse(cr, pcx, pcy, prx, pry);
        cairo_fill(cr);
        cairo_set_source_rgba(cr, 4 / 255.0, 18 / 255.0, 52 / 255.0, 0.96);
        whaleEllipse(cr, pcx, pcy, prx * 0.52, pry * 0.52);
        cairo_fill(cr);

        // Soft upper-lash shadow across top of iris.
        cairo_set_source_rgba(cr, 18 / 255.0, 28 / 255.0, 64 / 255.0, 0.40);
        whaleEllipse(cr, icx, icy - e.iry * 0.72, e.irx * 0.95,
                     e.iry * 0.48);
        cairo_fill(cr);

        // Glossy starlight catchlights.
        const double hlX = icx + (e.side == -1 ? 0.6 : -0.3);
        const double hlY = icy - e.iry * 0.50;
        cairo_set_source_rgba(cr, 244 / 255.0, 250 / 255.0, 255 / 255.0, 0.97);
        cairo_arc(cr, hlX, hlY, 2.1, 0.0, 2.0 * kWhalePI);
        cairo_fill(cr);
        const double hl2X = icx + (e.side == -1 ? -3.4 : 3.4);
        const double hl2Y = icy + e.iry * 0.30;
        cairo_set_source_rgba(cr, 235 / 255.0, 250 / 255.0, 255 / 255.0, 0.78);
        cairo_arc(cr, hl2X, hl2Y, 0.85, 0.0, 2.0 * kWhalePI);
        cairo_fill(cr);

        cairo_restore(cr);
    }

    // Re-composite exact center bangs & outer side hair on top of eye sockets.
    if (bangs) {
        cairo_save(cr);
        cairo_set_source_surface(cr, bangs, 60.0, 105.0);
        cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_BILINEAR);
        cairo_paint(cr);
        cairo_restore(cr);
    }
}

void drawWhaleBody(cairo_t* cr, const WhaleState& s, const WhaleGeom& g) {
    const int expr = whaleExpression(s);
    cairo_surface_t* surf = g_whaleSprites.idle;
    if (expr == 3 && g_whaleSprites.happy) {
        surf = g_whaleSprites.happy;
    } else if (expr == 2 && g_whaleSprites.shy) {
        surf = g_whaleSprites.shy;
    } else if (expr == 1) {
        surf = g_whaleSprites.neutralBlink ? g_whaleSprites.neutralBlink
                                           : g_whaleSprites.blink;
    }
    if (!surf) return;

    cairo_save(cr);
    // Keep the lower dress hidden behind the keyboard's front bezel.
    cairo_rectangle(cr, 0.0, 0.0, 360.0, kWhaleClipBottom);
    cairo_clip(cr);

    cairo_translate(cr, g.charCenterX, g.pivotY);
    cairo_rotate(cr, s.bodyTilt);
    cairo_scale(cr, 1.0 + s.bodyBob * 0.022, 1.0 - s.bodyBob * 0.018);
    cairo_translate(cr, -g.drawW * 0.5, -g.drawH + g.pivotOff);
    cairo_scale(cr, g.drawW / kWhaleNativeW, g.drawH / kWhaleNativeH);

    cairo_set_source_surface(cr, surf, 0.0, 0.0);
    cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_GOOD);
    cairo_paint(cr);

    if (expr == 0) {
        drawWhaleLiveEyes(cr, s.eyeGazeX, s.eyeGazeY, g_whaleSprites.bangs);
    }

    // Soft watercolor cheek blush strictly below her eyes.
    if (s.blush > 0.08) {
        const double rX = (11.5 + s.blush * 4.5) * (kWhaleNativeW / g.drawW);
        const double rY = (6.2 + s.blush * 2.2) * (kWhaleNativeH / g.drawH);
        const double cheeksX[2] = {0.372 * kWhaleNativeW,
                                   0.616 * kWhaleNativeW};
        const double cheekY = 0.562 * kWhaleNativeH;
        for (double chx : cheeksX) {
            cairo_save(cr);
            cairo_translate(cr, chx, cheekY);
            cairo_scale(cr, rX, rY);
            cairo_pattern_t* grad =
                cairo_pattern_create_radial(0.0, 0.0, 0.08, 0.0, 0.0, 1.0);
            cairo_pattern_add_color_stop_rgba(
                grad, 0.0, 255 / 255.0, 110 / 255.0, 148 / 255.0,
                s.blush * 0.46);
            cairo_pattern_add_color_stop_rgba(
                grad, 0.55, 255 / 255.0, 138 / 255.0, 170 / 255.0,
                s.blush * 0.22);
            cairo_pattern_add_color_stop_rgba(
                grad, 1.0, 255 / 255.0, 140 / 255.0, 170 / 255.0, 0.0);
            cairo_set_source(cr, grad);
            cairo_arc(cr, 0.0, 0.0, 1.0, 0.0, 2.0 * kWhalePI);
            cairo_fill(cr);
            cairo_pattern_destroy(grad);
            cairo_restore(cr);

            if (s.blush > 0.52) {
                const double lineA =
                    std::min(1.0, (s.blush - 0.52) / 0.40) * 0.36;
                cairo_save(cr);
                cairo_set_source_rgba(cr, 235 / 255.0, 88 / 255.0,
                                      132 / 255.0, lineA);
                cairo_set_line_width(cr, 1.05);
                cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
                for (double ox : {-3.4, 0.0, 3.4}) {
                    cairo_move_to(cr, chx + ox - 0.9, cheekY + 1.8);
                    cairo_line_to(cr, chx + ox + 1.0, cheekY - 1.5);
                }
                cairo_stroke(cr);
                cairo_restore(cr);
            }
        }
    }
    cairo_restore(cr);
}

void drawWhaleTail(cairo_t* cr, double rootX, double rootY, double tipX,
                   double tipY, double slapPhase, double wagAngle,
                   double logicalW, bool front) {
    const double idleCtrlX = rootX + 52.0;
    const double idleCtrlY = rootY - 6.0;
    const double crossLeft =
        std::clamp((rootX + 24.0 - tipX) / 145.0, 0.0, 1.0);
    const double nearSlapCtrlX = std::min(
        logicalW - 18.0, std::max(rootX + 94.0, tipX + 42.0));
    const double nearSlapCtrlY =
        std::min(rootY - 42.0, (rootY + tipY) * 0.5 - 64.0);
    const double farSlapCtrlX = std::min(logicalW - 16.0, rootX + 104.0);
    const double farSlapCtrlY = std::max(rootY + 28.0, tipY - 14.0);
    const double slapCtrlX =
        nearSlapCtrlX + (farSlapCtrlX - nearSlapCtrlX) * crossLeft;
    const double slapCtrlY =
        nearSlapCtrlY + (farSlapCtrlY - nearSlapCtrlY) * crossLeft;
    const double ctrlX = idleCtrlX + (slapCtrlX - idleCtrlX) * slapPhase;
    const double ctrlY = idleCtrlY + (slapCtrlY - idleCtrlY) * slapPhase;

    constexpr int steps = 14;
    struct PtR { double x, y, nx, ny, r; };
    std::array<PtR, steps + 1> pts{};
    for (int i = 0; i <= steps; ++i) {
        const double t = (static_cast<double>(i) / steps) * 0.90;
        const double omt = 1.0 - t;
        const double x = omt * omt * rootX + 2.0 * omt * t * ctrlX + t * t * tipX;
        const double y = omt * omt * rootY + 2.0 * omt * t * ctrlY + t * t * tipY;
        const double tx = 2.0 * omt * (ctrlX - rootX) + 2.0 * t * (tipX - ctrlX);
        const double ty = 2.0 * omt * (ctrlY - rootY) + 2.0 * t * (tipY - ctrlY);
        const double len = std::max(0.001, std::hypot(tx, ty));
        const double nx = -ty / len;
        const double ny = tx / len;
        const double r = t < 0.14
                             ? 7.2 + (t / 0.14) * 2.8
                             : 10.0 * (1.0 - ((t - 0.14) / 0.86) * 0.56);
        pts[i] = {x, y, nx, ny, r};
    }

    const int startIdx = front ? steps * 42 / 100 : 0;
    const bool drawFluke = front ? true : slapPhase <= 0.12;
    const double tipAng = std::atan2(tipY - ctrlY, tipX - ctrlX) + wagAngle;

    cairo_save(cr);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);

    if (front && slapPhase > 0.25) {
        cairo_save(cr);
        cairo_set_source_rgba(cr, 20 / 255.0, 40 / 255.0, 88 / 255.0, 0.22);
        whaleEllipse(cr, tipX, tipY + 6.0, 22.0, 13.0);
        cairo_fill(cr);
        cairo_restore(cr);
    }

    cairo_pattern_t* stemGrad =
        cairo_pattern_create_linear(rootX, rootY, tipX, tipY);
    cairo_pattern_add_color_stop_rgba(stemGrad, 0.0, 24 / 255.0,
                                      34 / 255.0, 68 / 255.0, 0.92);
    cairo_pattern_add_color_stop_rgb(stemGrad, 0.18, 0x1d / 255.0,
                                     0x32 / 255.0, 0x69 / 255.0);
    cairo_pattern_add_color_stop_rgb(stemGrad, 0.55, 0x29 / 255.0,
                                     0x57 / 255.0, 0xa4 / 255.0);
    cairo_pattern_add_color_stop_rgb(stemGrad, 1.0, 0x52 / 255.0,
                                     0xb2 / 255.0, 0xeb / 255.0);
    cairo_set_source(cr, stemGrad);
    cairo_move_to(cr, pts[startIdx].x + pts[startIdx].nx * pts[startIdx].r,
                  pts[startIdx].y + pts[startIdx].ny * pts[startIdx].r);
    for (int i = startIdx + 1; i <= steps; ++i) {
        cairo_line_to(cr, pts[i].x + pts[i].nx * pts[i].r,
                      pts[i].y + pts[i].ny * pts[i].r);
    }
    for (int i = steps; i >= startIdx; --i) {
        cairo_line_to(cr, pts[i].x - pts[i].nx * pts[i].r,
                      pts[i].y - pts[i].ny * pts[i].r);
    }
    cairo_close_path(cr);
    cairo_fill(cr);
    cairo_pattern_destroy(stemGrad);

    const int edgeStart = std::max(1, startIdx);
    cairo_set_source_rgb(cr, 0x16 / 255.0, 0x20 / 255.0, 0x3d / 255.0);
    cairo_set_line_width(cr, 2.4);
    cairo_move_to(cr, pts[edgeStart].x + pts[edgeStart].nx * pts[edgeStart].r,
                  pts[edgeStart].y + pts[edgeStart].ny * pts[edgeStart].r);
    for (int i = edgeStart + 1; i <= steps; ++i) {
        cairo_line_to(cr, pts[i].x + pts[i].nx * pts[i].r,
                      pts[i].y + pts[i].ny * pts[i].r);
    }
    cairo_stroke(cr);
    cairo_move_to(cr, pts[edgeStart].x - pts[edgeStart].nx * pts[edgeStart].r,
                  pts[edgeStart].y - pts[edgeStart].ny * pts[edgeStart].r);
    for (int i = edgeStart + 1; i <= steps; ++i) {
        cairo_line_to(cr, pts[i].x - pts[i].nx * pts[i].r,
                      pts[i].y - pts[i].ny * pts[i].r);
    }
    cairo_stroke(cr);

    const int hlStart = std::max(2, startIdx);
    cairo_set_source_rgba(cr, 170 / 255.0, 232 / 255.0, 255 / 255.0, 0.48);
    cairo_set_line_width(cr, 3.0);
    cairo_move_to(cr, pts[hlStart].x + pts[hlStart].nx * (pts[hlStart].r * 0.35),
                  pts[hlStart].y + pts[hlStart].ny * (pts[hlStart].r * 0.35));
    for (int i = hlStart + 1; i <= steps; ++i) {
        cairo_line_to(cr, pts[i].x + pts[i].nx * (pts[i].r * 0.35),
                      pts[i].y + pts[i].ny * (pts[i].r * 0.35));
    }
    cairo_stroke(cr);

    if (!drawFluke) {
        cairo_restore(cr);
        return;
    }

    cairo_save(cr);
    cairo_translate(cr, tipX, tipY);
    cairo_rotate(cr, tipAng);
    const double sq = g_whale.tail.squash;
    const double scaleMult = 1.05 + slapPhase * 0.10;
    cairo_scale(cr, scaleMult * (1.0 + sq * 0.16),
                scaleMult * (1.0 - sq * 0.10));

    cairo_pattern_t* flukeGrad =
        cairo_pattern_create_radial(-6.0, 0.0, 2.0, 4.0, 0.0, 28.0);
    cairo_pattern_add_color_stop_rgb(flukeGrad, 0.0, 0x96 / 255.0,
                                     0xec / 255.0, 0xff / 255.0);
    cairo_pattern_add_color_stop_rgb(flukeGrad, 0.38, 0x4b / 255.0,
                                     0xa8 / 255.0, 0xe6 / 255.0);
    cairo_pattern_add_color_stop_rgb(flukeGrad, 0.78, 0x26 / 255.0,
                                     0x53 / 255.0, 0x9e / 255.0);
    cairo_pattern_add_color_stop_rgb(flukeGrad, 1.0, 0x18 / 255.0,
                                     0x2f / 255.0, 0x68 / 255.0);
    cairo_set_source(cr, flukeGrad);
    cairo_move_to(cr, -13.0, -4.0);
    cairo_curve_to(cr, -8.0, -19.0, 8.0, -30.0, 19.0, -23.0);
    cairo_curve_to(cr, 22.0, -14.0, 14.0, -4.0, 3.0, 0.0);
    cairo_curve_to(cr, 14.0, 4.0, 22.0, 14.0, 19.0, 23.0);
    cairo_curve_to(cr, 8.0, 30.0, -8.0, 19.0, -13.0, 4.0);
    cairo_close_path(cr);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(flukeGrad);
    cairo_set_source_rgb(cr, 0x15 / 255.0, 0x1f / 255.0, 0x3b / 255.0);
    cairo_set_line_width(cr, 2.4);
    cairo_stroke(cr);

    cairo_set_source_rgba(cr, 215 / 255.0, 248 / 255.0, 255 / 255.0, 0.65);
    cairo_set_line_width(cr, 1.6);
    cairo_move_to(cr, -8.0, -2.0);
    whaleQuadratic(cr, 2.0, -11.0, 13.0, -17.0);
    cairo_move_to(cr, -8.0, 2.0);
    whaleQuadratic(cr, 2.0, 11.0, 13.0, 17.0);
    cairo_move_to(cr, -6.0, -1.0);
    whaleQuadratic(cr, 1.0, -6.0, 8.0, -9.0);
    cairo_move_to(cr, -6.0, 1.0);
    whaleQuadratic(cr, 1.0, 6.0, 8.0, 9.0);
    cairo_stroke(cr);

    cairo_set_source_rgba(cr, 230 / 255.0, 252 / 255.0, 255 / 255.0, 0.55);
    cairo_save(cr);
    cairo_translate(cr, -4.0, -7.0);
    cairo_rotate(cr, -0.45);
    whaleEllipse(cr, 0.0, 0.0, 4.2, 2.2);
    cairo_fill(cr);
    cairo_restore(cr);

    cairo_restore(cr);
    cairo_restore(cr);
}

void drawWhaleArm(cairo_t* cr, double sx, double sy, double targetX,
                  double targetY, bool left, double squash, double maxLen) {
    const double dx = targetX - sx;
    const double dy = targetY - sy;
    const double rawLen = std::max(1.0, std::hypot(dx, dy));
    const double len = std::min(rawLen, maxLen);
    const double ux = dx / rawLen;
    const double uy = dy / rawLen;
    const double px = sx + ux * len;
    const double py = sy + uy * len;
    const double nx = -uy;
    const double ny = ux;
    const double ang = std::atan2(dy, dx);
    const double sgn = left ? -1.0 : 1.0;

    const double wristDist = std::max(14.0, len - 9.0);
    const double wx = sx + ux * wristDist;
    const double wy = sy + uy * wristDist;
    constexpr double rSh = 9.2;
    constexpr double rCuff = 12.0;
    const double midX = (sx + wx) * 0.5 + nx * (sgn * 2.5);
    const double midY = (sy + wy) * 0.5 + ny * (sgn * 2.5);

    cairo_save(cr);
    cairo_pattern_t* grad = cairo_pattern_create_linear(sx, sy, wx, wy);
    cairo_pattern_add_color_stop_rgb(grad, 0.0, 0x1f / 255.0,
                                     0x22 / 255.0, 0x3b / 255.0);
    cairo_pattern_add_color_stop_rgb(grad, 0.65, 0x27 / 255.0,
                                     0x2b / 255.0, 0x4b / 255.0);
    cairo_pattern_add_color_stop_rgb(grad, 1.0, 0x31 / 255.0,
                                     0x36 / 255.0, 0x5e / 255.0);
    cairo_set_source(cr, grad);
    cairo_move_to(cr, sx + nx * rSh, sy + ny * rSh);
    whaleQuadratic(cr, midX + nx * 11.0, midY + ny * 11.0,
                   wx + nx * rCuff, wy + ny * rCuff);
    cairo_line_to(cr, wx - nx * rCuff, wy - ny * rCuff);
    whaleQuadratic(cr, midX - nx * 11.0, midY - ny * 11.0,
                   sx - nx * rSh, sy - ny * rSh);
    cairo_close_path(cr);
    cairo_fill(cr);
    cairo_arc(cr, sx, sy, rSh, 0.0, 2.0 * kWhalePI);
    cairo_fill(cr);
    cairo_pattern_destroy(grad);

    cairo_set_source_rgb(cr, 0x18 / 255.0, 0x1a / 255.0, 0x2e / 255.0);
    cairo_set_line_width(cr, 2.4);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_move_to(cr, sx + nx * rSh, sy + ny * rSh);
    whaleQuadratic(cr, midX + nx * 11.0, midY + ny * 11.0,
                   wx + nx * rCuff, wy + ny * rCuff);
    cairo_move_to(cr, sx - nx * rSh, sy - ny * rSh);
    whaleQuadratic(cr, midX - nx * 11.0, midY - ny * 11.0,
                   wx - nx * rCuff, wy - ny * rCuff);
    cairo_stroke(cr);

    // Silver sailor cuff trim + tiny gold button.
    const double trimDist = std::max(8.0, wristDist - 5.5);
    cairo_save(cr);
    cairo_translate(cr, sx + ux * trimDist, sy + uy * trimDist);
    cairo_rotate(cr, ang + kWhalePI * 0.5);
    cairo_set_source_rgba(cr, 205 / 255.0, 212 / 255.0, 232 / 255.0, 0.85);
    cairo_set_line_width(cr, 1.6);
    cairo_move_to(cr, -rCuff + 2.0, 0.0);
    cairo_line_to(cr, rCuff - 2.0, 0.0);
    cairo_stroke(cr);
    cairo_set_source_rgb(cr, 0xe7 / 255.0, 0xc6 / 255.0, 0x7b / 255.0);
    cairo_arc(cr, 0.0, 0.0, 1.5, 0.0, 2.0 * kWhalePI);
    cairo_fill(cr);
    cairo_restore(cr);

    // Scalloped white ruffled lace cuff.
    cairo_save(cr);
    cairo_translate(cr, wx, wy);
    cairo_rotate(cr, ang + kWhalePI * 0.5);
    cairo_set_line_width(cr, 1.8);
    for (int i = -2; i <= 2; ++i) {
        cairo_new_path(cr);
        cairo_arc(cr, i * 4.4, 0.0, 4.7, 0.0, 2.0 * kWhalePI);
        cairo_set_source_rgb(cr, 0xf8 / 255.0, 0xf9 / 255.0, 0xfe / 255.0);
        cairo_fill_preserve(cr);
        cairo_set_source_rgb(cr, 0x25 / 255.0, 0x28 / 255.0, 0x44 / 255.0);
        cairo_stroke(cr);
    }
    cairo_set_source_rgb(cr, 0xf8 / 255.0, 0xf9 / 255.0, 0xfe / 255.0);
    whaleEllipse(cr, 0.0, -0.5, 10.2, 3.6);
    cairo_fill(cr);
    cairo_restore(cr);

    // Pure round chibi hand (zero thumb).
    cairo_save(cr);
    cairo_translate(cr, px, py);
    cairo_rotate(cr, ang);
    cairo_set_source_rgb(cr, 0xfd / 255.0, 0xe7 / 255.0, 0xdf / 255.0);
    whaleEllipse(cr, 0.0, 0.0, 8.4 * (1.0 + squash * 0.14),
                 8.2 * (1.0 - squash * 0.10));
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 0x3d / 255.0, 0x2c / 255.0, 0x35 / 255.0);
    cairo_set_line_width(cr, 2.0);
    cairo_stroke(cr);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.72);
    cairo_arc(cr, -2.2, -2.2, 2.3, 0.0, 2.0 * kWhalePI);
    cairo_fill(cr);
    cairo_restore(cr);
    cairo_restore(cr);
}

void drawWhaleDrop(cairo_t* cr, double x, double y, double alpha) {
    cairo_save(cr);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, alpha);
    cairo_move_to(cr, x, y - 5.2);
    cairo_curve_to(cr, x + 1.2, y - 2.2, x + 3.4, y - 0.4, x + 3.4, y + 1.6);
    cairo_arc(cr, x, y + 1.6, 3.4, 0.0, kWhalePI);
    cairo_curve_to(cr, x - 3.4, y - 0.4, x - 1.2, y - 2.2, x, y - 5.2);
    cairo_close_path(cr);
    cairo_pattern_t* grad =
        cairo_pattern_create_radial(x - 0.8, y, 0.2, x, y + 0.5, 4.0);
    cairo_pattern_add_color_stop_rgb(grad, 0.0, 0xbf / 255.0,
                                     0xee / 255.0, 0xff / 255.0);
    cairo_pattern_add_color_stop_rgb(grad, 1.0, 0x4b / 255.0,
                                     0xa8 / 255.0, 0xe6 / 255.0);
    cairo_set_source(cr, grad);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(grad);
    cairo_set_source_rgba(cr, 0x1d / 255.0, 0x32 / 255.0, 0x69 / 255.0,
                          alpha * 0.8);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    cairo_restore(cr);
}

void drawWhaleHeart(cairo_t* cr, double x, double y, double alpha) {
    cairo_save(cr);
    cairo_translate(cr, x, y);
    cairo_scale(cr, 0.68, 0.68);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, alpha);
    cairo_move_to(cr, 0.0, 6.0);
    cairo_curve_to(cr, -9.0, -1.0, -10.5, -7.0, -5.5, -8.5);
    cairo_curve_to(cr, -2.3, -9.4, -0.5, -7.4, 0.0, -5.0);
    cairo_curve_to(cr, 0.5, -7.4, 2.3, -9.4, 5.5, -8.5);
    cairo_curve_to(cr, 10.5, -7.0, 9.0, -1.0, 0.0, 6.0);
    cairo_close_path(cr);
    cairo_pattern_t* grad = cairo_pattern_create_linear(0.0, -9.0, 0.0, 6.0);
    cairo_pattern_add_color_stop_rgb(grad, 0.0, 0x9c / 255.0,
                                     0xe8 / 255.0, 0xff / 255.0);
    cairo_pattern_add_color_stop_rgb(grad, 1.0, 0x45 / 255.0,
                                     0x9d / 255.0, 0xe8 / 255.0);
    cairo_set_source(cr, grad);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(grad);
    cairo_set_source_rgba(cr, 0x1f / 255.0, 0x46 / 255.0, 0x96 / 255.0,
                          alpha * 0.9);
    cairo_set_line_width(cr, 1.5);
    cairo_stroke(cr);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, alpha * 0.7);
    whaleEllipse(cr, -4.0, -4.0, 2.0, 1.3);
    cairo_fill(cr);
    cairo_restore(cr);
}

void drawWhale(cairo_t* cr) {
    WhaleState& s = g_whale;
    if (!g_whaleSprites.ready) return;
    const WhaleGeom g = computeWhaleGeom(s);
    const WhalePoint tailRoot = whalePoint(s, g, 0.56, 0.785);
    const double tipX = tailRoot.x + s.tail.relX;
    const double tipY = tailRoot.y + s.tail.relY;

    // 1) Back half of the tail behind the body and keyboard.
    drawWhaleTail(cr, tailRoot.x, tailRoot.y, tipX, tipY, s.tail.phase,
                  s.tail.activeWag, kWhaleViewRight, false);

    // 2) Sprite + Live2D eyes + blush.
    drawWhaleBody(cr, s, g);

    // 3) Shared red-gold keyboard + mouse.
    CatRenderer::drawDesktopAccessories(cr, g_physics, g_settings,
                                        g_mimiKeyboard);

    // 4) Water ripples on the keyboard.
    for (const WhaleRipple& rp : s.ripples) {
        const double alpha = std::clamp(rp.life * 0.82, 0.0, 1.0);
        cairo_save(cr);
        cairo_set_source_rgba(cr, 0x67 / 255.0, 0xd8 / 255.0,
                              0xff / 255.0, alpha);
        cairo_set_line_width(cr, 2.4);
        whaleEllipse(cr, rp.x, rp.y, rp.r, rp.r * 0.55);
        cairo_stroke(cr);
        cairo_restore(cr);
    }

    // 5) Front half + fluke while slapping a key.
    if (s.tail.phase > 0.12) {
        drawWhaleTail(cr, tailRoot.x, tailRoot.y, tipX, tipY, s.tail.phase,
                      s.tail.activeWag, kWhaleViewRight, true);
    }

    // 6) Plump round chibi hands and navy maid sleeves.
    const WhalePoint shL = whalePoint(s, g, 0.39, 0.653);
    const WhalePoint shR = whalePoint(s, g, 0.61, 0.653);
    drawWhaleArm(cr, shL.x, shL.y, s.leftHand.x, s.leftHand.y, true,
                 s.leftHand.squash, 112.0);
    drawWhaleArm(cr, shR.x, shR.y, s.rightHand.x, s.rightHand.y, false,
                 s.rightHand.squash, 112.0);

    // 7) Water droplets & hearts.
    for (const WhaleParticle& p : s.particles) {
        const double alpha = std::clamp(p.life, 0.0, 1.0);
        if (p.kind == 1) {
            drawWhaleHeart(cr, p.x, p.y, alpha);
        } else {
            drawWhaleDrop(cr, p.x, p.y, alpha);
        }
    }
}

// ---------------------------------------------------------------------------
// Keyboard-free pure desktop pets "纯桌宠（无键盘）"
//
// Four original Qingwu mascots drawn procedurally with Cairo: no third-party
// sprites, no keyboard and no mouse. They share one gaze / blink / expression /
// typing-heat state machine, while each keeps its own silhouette and motion:
//   团雀·青团 (bird), 小熊猫·栗子 (red-panda), 柴犬·布丁 (shiba),
//   云兔·麻薯 (bunny).
// ---------------------------------------------------------------------------

constexpr double kPurePI = 3.14159265358979323846;
constexpr int kPurePetCount = 4;

struct PurePetDef {
    const char* id;
    const char* name;
};

constexpr PurePetDef kPurePetDefs[kPurePetCount] = {
    {"bird", "团雀·青团"},
    {"red-panda", "小熊猫·栗子"},
    {"shiba", "柴犬·布丁"},
    {"bunny", "云兔·麻薯"},
};

struct PureParticle {
    double x = 0.0;
    double y = 0.0;
    double vx = 0.0;
    double vy = 0.0;
    double life = 1.0;
    double size = 1.0;
    int kind = 0;  // 0 = heart, 1 = sparkle
};

struct PurePetState {
    double time = 0.0;
    std::vector<double> keyTimes;
    double typingHeat = 0.0;
    double blush = 0.0;
    int moodTier = 0;
    double moodChangedAt = -1000.0;
    double nextBlinkAt = 3.2;
    double blinkUntil = 0.0;
    double happyUntil = -1000.0;
    double shyUntil = -1000.0;
    double lastPetAt = -1000.0;
    double lastKeyAt = -1000.0;
    double lastActivityAt = 0.0;
    double pointerX = 120.0;
    double pointerY = 120.0;
    bool havePointer = false;
    double lastPointerMoveAt = -1000.0;
    double gazeX = 0.0;
    double gazeY = 0.0;
    double eyeClose = 0.0;
    double bounceY = 0.0;
    double bounceVel = 0.0;
    double tilt = 0.0;
    double tiltVel = 0.0;
    double tiltTarget = 0.0;
    double keyPulse = 0.0;
    double earPulse = 0.0;
    double tailPhase = 0.0;
    bool sleeping = false;
    bool nextTapLeft = true;
    std::vector<PureParticle> particles;
    uint32_t rng = 0x51a7c0deu;
};

PurePetState g_purePet;
int g_purePetIndex = -1;

double pureRand(PurePetState& s) {
    s.rng = s.rng * 1664525u + 1013904223u;
    return static_cast<double>((s.rng >> 8) & 0xFFFFFFu) / 16777216.0;
}

int purePetIndexForId(const char* id) {
    if (!id || !*id) return -1;
    for (int i = 0; i < kPurePetCount; ++i) {
        if (std::strcmp(kPurePetDefs[i].id, id) == 0) return i;
    }
    if (std::strcmp(id, "qingtuan") == 0 || std::strcmp(id, "tuanque") == 0 ||
        std::strcmp(id, "团雀") == 0 || std::strcmp(id, "青团") == 0) {
        return 0;
    }
    if (std::strcmp(id, "redpanda") == 0 || std::strcmp(id, "lizi") == 0 ||
        std::strcmp(id, "栗子") == 0) {
        return 1;
    }
    if (std::strcmp(id, "buding") == 0 || std::strcmp(id, "布丁") == 0) {
        return 2;
    }
    if (std::strcmp(id, "mashu") == 0 || std::strcmp(id, "麻薯") == 0) {
        return 3;
    }
    return -1;
}

void pureResetState(int index) {
    g_purePet = PurePetState();
    g_purePet.rng = 0x9e3779b9u ^
                    static_cast<uint32_t>((index + 1) * 2654435761u);
    g_purePet.nextBlinkAt = 2.6 + pureRand(g_purePet) * 3.0;
    g_purePet.lastActivityAt = 0.0;
}

int pureExpression(const PurePetState& s) {
    if (s.time < s.happyUntil || s.moodTier == 2) return 3;  // happy
    if (s.time < s.shyUntil || s.moodTier == 1) return 2;    // shy
    if (s.time < s.blinkUntil) return 1;                     // blink
    return 0;                                                // idle
}

void pureSpawnParticle(PurePetState& s, double x, double y, int kind,
                       bool spread) {
    PureParticle p;
    p.x = x + (pureRand(s) - 0.5) * (spread ? 46.0 : 28.0);
    p.y = y + (pureRand(s) - 0.5) * (spread ? 30.0 : 16.0);
    p.vx = (pureRand(s) - 0.5) * (kind == 0 ? 36.0 : 64.0);
    p.vy = kind == 0 ? (-42.0 - pureRand(s) * 34.0)
                     : (-26.0 - pureRand(s) * 44.0);
    p.life = 1.0;
    p.size = kind == 0 ? 0.82 + pureRand(s) * 0.45
                       : 0.72 + pureRand(s) * 0.55;
    p.kind = kind;
    s.particles.push_back(p);
    if (s.particles.size() > 56) {
        s.particles.erase(s.particles.begin(),
                          s.particles.begin() +
                              (s.particles.size() - 56));
    }
}

void pureWake(PurePetState& s, double bounce) {
    s.lastActivityAt = s.time;
    if (s.sleeping) {
        s.sleeping = false;
        s.bounceVel = std::min(s.bounceVel, bounce);
    }
}

void pureOnKey(PhysicalKey /*key*/) {
    PurePetState& s = g_purePet;
    const double now = s.time;
    pureWake(s, -38.0);
    s.lastKeyAt = now;
    s.nextTapLeft = !s.nextTapLeft;
    s.keyTimes.push_back(now);
    if (s.keyTimes.size() > 256) {
        s.keyTimes.erase(s.keyTimes.begin(),
                         s.keyTimes.begin() + (s.keyTimes.size() - 256));
    }
    s.keyPulse = std::min(1.5, s.keyPulse + 0.86);
    s.bounceVel = std::min(s.bounceVel, -52.0 - s.typingHeat * 22.0);
    s.tiltTarget = (s.nextTapLeft ? -1.0 : 1.0) * 0.065;
    s.earPulse = std::min(1.3, s.earPulse + 0.9);
    if (s.typingHeat > 0.5 && pureRand(s) < 0.28) {
        pureSpawnParticle(s, 120.0 + (pureRand(s) - 0.5) * 80.0,
                          118.0 + (pureRand(s) - 0.5) * 46.0, 1, true);
    }
}

void pureOnCommit() {
    PurePetState& s = g_purePet;
    pureWake(s, -70.0);
    s.happyUntil = s.time + 1.6;
    s.bounceVel = std::min(s.bounceVel, -150.0);
    s.keyPulse = std::min(1.6, s.keyPulse + 0.9);
    s.earPulse = std::min(1.4, s.earPulse + 1.0);
    for (int i = 0; i < 3; ++i) {
        pureSpawnParticle(s, 120.0, 116.0, 0, false);
    }
    if (pureRand(s) < 0.65) {
        pureSpawnParticle(s, 120.0, 108.0, 1, true);
    }
}

void pureOnPet() {
    PurePetState& s = g_purePet;
    pureWake(s, -40.0);
    s.keyPulse = std::min(1.2, s.keyPulse + 0.62);
    s.bounceVel = std::min(s.bounceVel, -66.0);
    s.earPulse = std::min(1.3, s.earPulse + 0.72);
    if (s.time - s.lastPetAt < 1.15) {
        // Repeated petting turns the shy reaction into a happy one.
        s.happyUntil = s.time + 1.5;
        s.shyUntil = std::min(s.shyUntil, s.time + 0.15);
        for (int i = 0; i < 2; ++i) {
            pureSpawnParticle(s, 120.0, 112.0, 0, false);
        }
    } else {
        s.happyUntil = std::min(s.happyUntil, s.time);
        s.shyUntil = s.time + 1.8;
        pureSpawnParticle(s, 120.0, 128.0, 0, false);
    }
    s.lastPetAt = s.time;
}

void pureOnPointer(double x, double y) {
    PurePetState& s = g_purePet;
    if (!s.havePointer) {
        s.havePointer = true;
        s.pointerX = x;
        s.pointerY = y;
        return;
    }
    const double dx = x - s.pointerX;
    const double dy = y - s.pointerY;
    s.pointerX = x;
    s.pointerY = y;
    if (std::hypot(dx, dy) > 0.75) {
        s.lastPointerMoveAt = s.time;
        pureWake(s, 0.0);
    }
}

void pureTick(double dt) {
    PurePetState& s = g_purePet;
    dt = std::clamp(dt, 0.0, 0.1);
    if (dt <= 0.0) return;
    s.time += dt;

    // Same calm 2.8s typing-speed window and hysteresis-locked mood as the
    // whale companion, so fast typing warms the cheeks of every pure pet.
    while (!s.keyTimes.empty() && s.time - s.keyTimes.front() > 2.8) {
        s.keyTimes.erase(s.keyTimes.begin());
    }
    const double typingCPS =
        static_cast<double>(s.keyTimes.size()) / 2.8;
    const double heatTarget =
        std::clamp((typingCPS - 2.4) / 5.4, 0.0, 1.0);
    if (heatTarget > s.typingHeat) {
        s.typingHeat +=
            (heatTarget - s.typingHeat) * (1.0 - std::exp(-2.2 * dt));
    } else {
        s.typingHeat +=
            (heatTarget - s.typingHeat) * (1.0 - std::exp(-0.65 * dt));
    }

    const double dwell = s.time - s.moodChangedAt;
    if (s.moodTier == 0) {
        if (s.typingHeat >= 0.40 && dwell >= 1.4) {
            s.moodTier = 1;
            s.moodChangedAt = s.time;
        }
    } else if (s.moodTier == 1) {
        if (s.typingHeat >= 0.78 && dwell >= 1.8) {
            s.moodTier = 2;
            s.moodChangedAt = s.time;
        } else if (s.typingHeat < 0.22 && dwell >= 2.2) {
            s.moodTier = 0;
            s.moodChangedAt = s.time;
        }
    } else if (s.moodTier == 2) {
        if (s.typingHeat < 0.55 && dwell >= 2.2) {
            s.moodTier = 1;
            s.moodChangedAt = s.time;
        }
    }

    const bool happyNow = s.time < s.happyUntil || s.moodTier == 2;
    const bool shyNow = s.time < s.shyUntil || s.moodTier == 1;

    // A long pause without Qingwu input or pointer motion makes the pet doze.
    if (!s.sleeping && s.time - s.lastActivityAt > 24.0 &&
        !happyNow && !shyNow && s.typingHeat < 0.08) {
        s.sleeping = true;
        s.blinkUntil = 0.0;
    }

    const double targetBlush = std::max({
        s.typingHeat * 0.92,
        happyNow ? 0.46 : 0.0,
        shyNow ? 0.58 : 0.0,
        s.moodTier == 2 ? 0.85 : 0.0,
    });
    s.blush += (targetBlush - s.blush) * (1.0 - std::exp(-3.2 * dt));

    if (!s.sleeping && s.time >= s.nextBlinkAt) {
        s.blinkUntil = s.time + 0.14;
        s.nextBlinkAt = s.time + 3.2 + pureRand(s) * 3.2;
    }
    const double eyeTarget =
        (s.sleeping || s.time < s.blinkUntil) ? 1.0 : 0.0;
    s.eyeClose += (eyeTarget - s.eyeClose) * (1.0 - std::exp(-30.0 * dt));

    // Gaze: follow the pointer unless happy (eyes closed) or shy (glance away).
    double gazeTx =
        std::clamp((s.pointerX - 120.0) / 72.0, -1.0, 1.0) * 3.3;
    double gazeTy =
        std::clamp((s.pointerY - 126.0) / 62.0, -1.0, 1.0) * 2.6;
    if (!s.havePointer) {
        gazeTx = 0.0;
        gazeTy = 0.0;
    }
    if (happyNow) {
        gazeTx *= 0.15;
        gazeTy *= 0.15;
    } else if (shyNow) {
        gazeTx = -2.0;
        gazeTy = 1.5;
    } else if (s.sleeping) {
        gazeTx = 0.0;
        gazeTy = 0.9;
    }
    const double gazeLerp = 1.0 - std::exp(-18.0 * dt);
    s.gazeX += (gazeTx - s.gazeX) * gazeLerp;
    s.gazeY += (gazeTy - s.gazeY) * gazeLerp;

    if (s.time - s.lastKeyAt > 0.22) {
        s.tiltTarget = happyNow ? std::sin(s.time * 8.5) * 0.055 : 0.0;
    } else if (happyNow) {
        s.tiltTarget = std::sin(s.time * 8.5) * 0.035;
    }

    // Small spring hop and lean; integrated in substeps for stability at the
    // slower idle frame rates.
    const int steps = std::max(1, static_cast<int>(std::ceil(dt * 240.0)));
    const double h = dt / steps;
    for (int i = 0; i < steps; ++i) {
        const double bounceAcc =
            -s.bounceY * 165.0 - s.bounceVel * 12.5;
        s.bounceVel += bounceAcc * h;
        s.bounceY += s.bounceVel * h;
        const double tiltAcc =
            (s.tiltTarget - s.tilt) * 170.0 - s.tiltVel * 15.0;
        s.tiltVel += tiltAcc * h;
        s.tilt += s.tiltVel * h;
    }

    s.keyPulse *= std::exp(-10.0 * dt);
    s.earPulse *= std::exp(-7.0 * dt);
    const double tailSpeed =
        2.3 + (happyNow ? 2.8 : 0.0) + s.typingHeat * 1.6 +
        (s.sleeping ? -1.3 : 0.0);
    s.tailPhase =
        std::fmod(s.tailPhase + dt * std::max(0.6, tailSpeed),
                  2.0 * kPurePI);

    for (std::size_t i = s.particles.size(); i-- > 0;) {
        PureParticle& p = s.particles[i];
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        p.vx *= std::exp(-0.5 * dt);
        p.vy += 10.0 * dt;
        p.life -= 0.9 * dt;
        if (p.life <= 0.0) s.particles.erase(s.particles.begin() + i);
    }
    if (happyNow && !s.sleeping &&
        pureRand(s) < 1.0 - std::exp(-2.4 * dt)) {
        pureSpawnParticle(s, 120.0, 108.0, 0, false);
    }
}

// --- Pure-pet Cairo drawing ------------------------------------------------

struct PurePose {
    int kind = 0;
    double time = 0.0;
    double gazeX = 0.0;
    double gazeY = 0.0;
    double eyeClose = 0.0;
    double bounceY = 0.0;
    double keyPulse = 0.0;
    double earPulse = 0.0;
    double tailPhase = 0.0;
    double blush = 0.0;
    double blushStrength = 0.0;
    int expr = 0;
    bool sleeping = false;
};

struct PurePt {
    double x = 0.0;
    double y = 0.0;
};

PurePt pureCubicPoint(double t, double x0, double y0, double x1, double y1,
                      double x2, double y2, double x3, double y3) {
    const double u = 1.0 - t;
    PurePt p;
    p.x = u * u * u * x0 + 3.0 * u * u * t * x1 +
          3.0 * u * t * t * x2 + t * t * t * x3;
    p.y = u * u * u * y0 + 3.0 * u * u * t * y1 +
          3.0 * u * t * t * y2 + t * t * t * y3;
    return p;
}

void pureEllipse(cairo_t* cr, double cx, double cy, double rx, double ry) {
    cairo_save(cr);
    cairo_translate(cr, cx, cy);
    cairo_scale(cr, rx, ry);
    cairo_arc(cr, 0.0, 0.0, 1.0, 0.0, 2.0 * kPurePI);
    cairo_restore(cr);
}

void pureSetHex(cairo_t* cr, uint32_t color, double alpha = 1.0) {
    cairo_set_source_rgba(cr, ((color >> 16) & 0xff) / 255.0,
                          ((color >> 8) & 0xff) / 255.0,
                          (color & 0xff) / 255.0, alpha);
}

void pureSetLinear(cairo_t* cr, double x0, double y0, double x1, double y1,
                   uint32_t c0, uint32_t c1, double a0 = 1.0,
                   double a1 = 1.0) {
    cairo_pattern_t* pat = cairo_pattern_create_linear(x0, y0, x1, y1);
    cairo_pattern_add_color_stop_rgba(
        pat, 0.0, ((c0 >> 16) & 0xff) / 255.0,
        ((c0 >> 8) & 0xff) / 255.0, (c0 & 0xff) / 255.0, a0);
    cairo_pattern_add_color_stop_rgba(
        pat, 1.0, ((c1 >> 16) & 0xff) / 255.0,
        ((c1 >> 8) & 0xff) / 255.0, (c1 & 0xff) / 255.0, a1);
    cairo_set_source(cr, pat);
    cairo_pattern_destroy(pat);
}

void pureStrokePath(cairo_t* cr, uint32_t outline, double width) {
    pureSetHex(cr, outline);
    cairo_set_line_width(cr, width);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_stroke(cr);
}

void pureBlushSpot(cairo_t* cr, double cx, double cy, double rx, double ry,
                   double strength) {
    if (strength <= 0.02) return;
    cairo_save(cr);
    cairo_translate(cr, cx, cy);
    cairo_scale(cr, 1.0, ry / rx);
    cairo_pattern_t* pat = cairo_pattern_create_radial(
        0.0, 0.0, rx * 0.15, 0.0, 0.0, rx);
    cairo_pattern_add_color_stop_rgba(
        pat, 0.0, 0xff / 255.0, 0x7f / 255.0, 0x8e / 255.0,
        std::clamp(strength, 0.0, 1.0) * 0.62);
    cairo_pattern_add_color_stop_rgba(
        pat, 0.65, 0xff / 255.0, 0x7f / 255.0, 0x8e / 255.0,
        std::clamp(strength, 0.0, 1.0) * 0.30);
    cairo_pattern_add_color_stop_rgba(pat, 1.0, 0xff / 255.0,
                                      0x7f / 255.0, 0x8e / 255.0, 0.0);
    cairo_set_source(cr, pat);
    cairo_arc(cr, 0.0, 0.0, rx, 0.0, 2.0 * kPurePI);
    cairo_fill(cr);
    cairo_pattern_destroy(pat);
    cairo_restore(cr);
    if (strength > 0.48) {
        pureSetHex(cr, 0xe85f79, std::clamp((strength - 0.45) * 1.1, 0.0, 0.7));
        cairo_set_line_width(cr, 1.5);
        cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        for (int i = -1; i <= 1; ++i) {
            const double ox = i * 4.5;
            cairo_move_to(cr, cx + ox - 2.0, cy + 3.5);
            cairo_line_to(cr, cx + ox + 2.0, cy - 3.5);
            cairo_stroke(cr);
        }
    }
}

void pureDrawCheek(cairo_t* cr, double cx, double cy, double rx, double ry,
                   double strength) {
    pureBlushSpot(cr, cx, cy, rx, ry, strength);
}

void pureDrawEye(cairo_t* cr, double cx, double cy, double rx, double ry,
                 const PurePose& p, uint32_t outline, uint32_t iris) {
    if (p.expr == 3) {
        // Happy closed arcs (^ ^).
        pureSetHex(cr, outline);
        cairo_set_line_width(cr, 2.9);
        cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        cairo_move_to(cr, cx - rx, cy + ry * 0.12);
        cairo_curve_to(cr, cx - rx * 0.62, cy - ry * 0.74,
                       cx + rx * 0.62, cy - ry * 0.74,
                       cx + rx, cy + ry * 0.12);
        cairo_stroke(cr);
        return;
    }
    const bool closed = p.sleeping || p.eyeClose > 0.68;
    if (closed) {
        pureSetHex(cr, outline);
        cairo_set_line_width(cr, 2.8);
        cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        const double depth = p.sleeping ? 0.5 : 0.4;
        cairo_move_to(cr, cx - rx, cy + 1.0);
        cairo_curve_to(cr, cx - rx * 0.45, cy + ry * depth,
                       cx + rx * 0.45, cy + ry * depth,
                       cx + rx, cy + 1.0);
        cairo_stroke(cr);
        return;
    }
    const double open = std::clamp(1.0 - p.eyeClose * 0.9, 0.1, 1.0);
    pureEllipse(cr, cx, cy, rx, ry * open);
    pureSetHex(cr, outline);
    cairo_fill(cr);
    const double ix = cx + p.gazeX * 0.62;
    const double iy = cy + p.gazeY * 0.52;
    pureEllipse(cr, ix, iy, rx * 0.70, ry * 0.76 * open);
    pureSetHex(cr, iris);
    cairo_fill(cr);
    pureEllipse(cr, ix + p.gazeX * 0.12, iy + p.gazeY * 0.12,
                rx * 0.34, ry * 0.40 * open);
    pureSetHex(cr, outline, 0.92);
    cairo_fill(cr);
    pureEllipse(cr, ix - rx * 0.26, iy - ry * 0.30 * open,
                rx * 0.27, ry * 0.23 * open);
    pureSetHex(cr, 0xffffff, 0.96);
    cairo_fill(cr);
    pureEllipse(cr, ix + rx * 0.28, iy + ry * 0.30 * open,
                rx * 0.12, ry * 0.11 * open);
    pureSetHex(cr, 0xffffff, 0.72);
    cairo_fill(cr);
}

void pureHeartPath(cairo_t* cr, double x, double y, double s) {
    cairo_move_to(cr, x, y + s * 0.46);
    cairo_curve_to(cr, x - s * 0.95, y - s * 0.18,
                   x - s * 0.58, y - s * 0.88,
                   x, y - s * 0.30);
    cairo_curve_to(cr, x + s * 0.58, y - s * 0.88,
                   x + s * 0.95, y - s * 0.18,
                   x, y + s * 0.46);
    cairo_close_path(cr);
}

void pureSparklePath(cairo_t* cr, double x, double y, double r) {
    cairo_move_to(cr, x, y - r);
    cairo_curve_to(cr, x + r * 0.14, y - r * 0.16,
                   x + r * 0.16, y - r * 0.14, x + r, y);
    cairo_curve_to(cr, x + r * 0.16, y + r * 0.14,
                   x + r * 0.14, y + r * 0.16, x, y + r);
    cairo_curve_to(cr, x - r * 0.14, y + r * 0.16,
                   x - r * 0.16, y + r * 0.14, x - r, y);
    cairo_curve_to(cr, x - r * 0.16, y - r * 0.14,
                   x - r * 0.14, y - r * 0.16, x, y - r);
    cairo_close_path(cr);
}

void pureDrawZ(cairo_t* cr, double x, double y, double s, double alpha) {
    pureSetHex(cr, 0x6c96ab, alpha);
    cairo_set_line_width(cr, 2.1);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_move_to(cr, x - s * 0.5, y - s * 0.5);
    cairo_line_to(cr, x + s * 0.5, y - s * 0.5);
    cairo_line_to(cr, x - s * 0.5, y + s * 0.5);
    cairo_line_to(cr, x + s * 0.5, y + s * 0.5);
    cairo_stroke(cr);
}

void pureHeadHighlight(cairo_t* cr, double cx, double cy, double rx,
                       double ry, double alpha = 0.16) {
    cairo_save(cr);
    cairo_translate(cr, cx, cy);
    cairo_rotate(cr, -0.55);
    cairo_scale(cr, 1.0, 0.42);
    cairo_arc(cr, 0.0, 0.0, rx, 0.0, 2.0 * kPurePI);
    cairo_restore(cr);
    pureSetHex(cr, 0xffffff, alpha);
    cairo_fill(cr);
}

// --- 团雀·青团 (bird) -------------------------------------------------------

void pureDrawBird(cairo_t* cr, const PurePose& p) {
    const uint32_t outline = 0x245c57;
    const bool happy = p.expr == 3;
    const bool shy = p.expr == 2;

    // Tail feathers behind the round body.
    cairo_save(cr);
    cairo_translate(cr, 154.0, 190.0);
    cairo_rotate(cr, std::sin(p.tailPhase) * (happy ? 0.16 : 0.075) +
                         p.keyPulse * 0.05);
    cairo_translate(cr, -154.0, -190.0);
    for (int i = 0; i < 3; ++i) {
        cairo_save(cr);
        cairo_translate(cr, 152.0, 192.0);
        cairo_rotate(cr, (i - 1) * 0.19 - 0.04);
        cairo_move_to(cr, 0.0, -9.0);
        cairo_curve_to(cr, 22.0, -10.0, 38.0, -4.0, 48.0, 2.0);
        cairo_curve_to(cr, 38.0, 8.0, 18.0, 10.0, 0.0, 7.0);
        cairo_close_path(cr);
        pureSetLinear(cr, 0.0, -10.0, 48.0, 8.0, 0x43a894, 0x2b776b);
        cairo_fill_preserve(cr);
        pureStrokePath(cr, outline, 2.4);
        cairo_restore(cr);
    }
    cairo_restore(cr);

    // Wings: little flippers that flutter on keys and cheer when happy.
    auto wing = [&](double side) {
        cairo_save(cr);
        cairo_translate(cr, 120.0 + side * 44.0, 154.0);
        const double flap =
            happy ? (0.24 + std::sin(p.time * 8.0 +
                                     (side > 0.0 ? 0.0 : 1.3)) * 0.30)
                  : (std::sin(p.time * 2.4 + (side > 0.0 ? 0.0 : 0.8)) *
                         0.045 +
                     p.earPulse * 0.18);
        cairo_rotate(cr, -flap);
        cairo_scale(cr, side, 1.0);
        cairo_move_to(cr, 0.0, -10.0);
        cairo_curve_to(cr, 17.0, -8.0, 31.0, 8.0, 30.0, 27.0);
        cairo_curve_to(cr, 19.0, 33.0, 5.0, 23.0, -3.0, 11.0);
        cairo_close_path(cr);
        pureSetLinear(cr, 0.0, -8.0, 20.0, 32.0, 0x49b9a2, 0x2e8f7e);
        cairo_fill_preserve(cr);
        pureStrokePath(cr, outline, 2.4);
        pureSetHex(cr, 0x1f7368, 0.42);
        cairo_set_line_width(cr, 1.4);
        cairo_move_to(cr, 7.0, 4.0);
        cairo_curve_to(cr, 14.0, 8.0, 18.0, 16.0, 18.0, 24.0);
        cairo_stroke(cr);
        cairo_restore(cr);
    };
    wing(-1.0);
    wing(1.0);

    // Little orange feet peeking out below the body.
    pureSetHex(cr, 0xf2a63b);
    cairo_set_line_width(cr, 3.0);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    for (int side = -1; side <= 1; side += 2) {
        const double bx = 120.0 + side * 14.0;
        for (int toe = -1; toe <= 1; ++toe) {
            cairo_move_to(cr, bx + toe * 3.0, 209.5);
            cairo_line_to(cr, bx + toe * 4.2, 217.0);
            cairo_stroke(cr);
        }
    }

    // Plump teal body.
    cairo_move_to(cr, 120.0, 94.0);
    cairo_curve_to(cr, 157.0, 94.0, 180.0, 124.0, 180.0, 158.0);
    cairo_curve_to(cr, 180.0, 190.0, 154.0, 212.0, 120.0, 212.0);
    cairo_curve_to(cr, 86.0, 212.0, 60.0, 190.0, 60.0, 158.0);
    cairo_curve_to(cr, 60.0, 124.0, 83.0, 94.0, 120.0, 94.0);
    cairo_close_path(cr);
    pureSetLinear(cr, 0.0, 96.0, 0.0, 212.0, 0x6ad6bc, 0x38a18d);
    cairo_fill_preserve(cr);
    pureStrokePath(cr, outline, 2.6);

    // Cream belly.
    pureEllipse(cr, 120.0, 180.0, 34.0, 27.0);
    pureSetLinear(cr, 0.0, 153.0, 0.0, 207.0, 0xfff8e8, 0xf3ddb9);
    cairo_fill(cr);

    // Head highlight.
    pureHeadHighlight(cr, 86.0, 113.0, 16.0, 10.0, 0.15);

    // Crest feathers on top.
    cairo_save(cr);
    cairo_translate(cr, 120.0, 97.0);
    cairo_rotate(cr, (std::sin(p.time * 2.3) * 0.045 + p.earPulse * 0.10) *
                         (shy ? -1.2 : 1.0));
    for (int i = 0; i < 3; ++i) {
        cairo_save(cr);
        cairo_rotate(cr, (i - 1) * 0.27 + (i == 1 ? 0.0 : -0.08));
        const double len = i == 1 ? 30.0 : 23.0;
        cairo_move_to(cr, 0.0, 4.0);
        cairo_curve_to(cr, -7.0, -8.0, -5.0, -len + 9.0, 0.0, -len);
        cairo_curve_to(cr, 5.0, -len + 9.0, 7.0, -8.0, 0.0, 4.0);
        cairo_close_path(cr);
        pureSetLinear(cr, 0.0, -len, 0.0, 4.0, 0x54c2aa, 0x2f8e7d);
        cairo_fill_preserve(cr);
        pureStrokePath(cr, outline, 2.2);
        pureEllipse(cr, 0.0, -len + 6.0, 3.1, 4.6);
        pureSetHex(cr, 0xf6c65c);
        cairo_fill(cr);
        cairo_restore(cr);
    }
    cairo_restore(cr);

    // Cheeks and eyes.
    pureDrawCheek(cr, 83.0, 151.0, 16.0, 9.5, p.blushStrength);
    pureDrawCheek(cr, 157.0, 151.0, 16.0, 9.5, p.blushStrength);
    pureDrawEye(cr, 98.0, 131.0, 9.6, 11.6, p, 0x223845, 0x2a99a0);
    pureDrawEye(cr, 142.0, 131.0, 9.6, 11.6, p, 0x223845, 0x2a99a0);

    // Beak: diamond-shaped gold beak; happy opens into a little singing mouth.
    if (happy) {
        pureEllipse(cr, 120.0, 156.0, 8.5, 7.0);
        pureSetHex(cr, 0x9b3f45);
        cairo_fill(cr);
        pureEllipse(cr, 120.0, 159.5, 4.6, 2.9);
        pureSetHex(cr, 0xf58b91);
        cairo_fill(cr);
    }
    cairo_move_to(cr, 120.0, 140.0);
    cairo_curve_to(cr, 127.0, 140.5, 135.0, 144.5, 137.0, 148.0);
    cairo_curve_to(cr, 131.0, 151.5, 125.0, 152.5, 120.0, 151.5);
    cairo_curve_to(cr, 115.0, 152.5, 109.0, 151.5, 103.0, 148.0);
    cairo_curve_to(cr, 105.0, 144.5, 113.0, 140.5, 120.0, 140.0);
    cairo_close_path(cr);
    pureSetLinear(cr, 0.0, 140.0, 0.0, 153.0, 0xffd475, 0xf0a53b);
    cairo_fill_preserve(cr);
    pureStrokePath(cr, 0x8a531c, 2.2);
    if (!happy) {
        cairo_move_to(cr, 108.5, 151.2);
        cairo_curve_to(cr, 113.0, 154.0, 117.0, 155.8, 120.0, 155.8);
        cairo_curve_to(cr, 123.0, 155.8, 127.0, 154.0, 131.5, 151.2);
        cairo_curve_to(cr, 126.0, 152.8, 114.0, 152.8, 108.5, 151.2);
        cairo_close_path(cr);
        pureSetHex(cr, 0xe6952f);
        cairo_fill_preserve(cr);
        pureStrokePath(cr, 0x8a531c, 1.9);
    }
}

// --- 小熊猫·栗子 (red panda) ------------------------------------------------

void pureDrawRedPanda(cairo_t* cr, const PurePose& p) {
    const uint32_t outline = 0x4a261c;
    const bool happy = p.expr == 3;
    const bool shy = p.expr == 2;

    // Fluffy ringed tail behind the body.
    const double sway = std::sin(p.tailPhase) * (happy ? 8.0 : 4.0);
    const double rootX = 144.0, rootY = 198.0;
    const double endX = 188.0 + sway * 0.7;
    const double endY = 134.0 + std::cos(p.tailPhase * 1.2) * 4.0 -
                        p.earPulse * 3.0;
    const double c1x = 190.0, c1y = 206.0;
    const double c2x = 214.0 + sway * 0.3, c2y = 168.0;
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i <= 48; ++i) {
            const double t = i / 48.0;
            const PurePt pt = pureCubicPoint(
                t, rootX, rootY, c1x, c1y, c2x, c2y, endX, endY);
            const double radius = 15.5 + (10.5 - 15.5) * t;
            pureEllipse(cr, pt.x, pt.y, radius + (pass == 0 ? 2.5 : 0.0),
                        radius + (pass == 0 ? 2.5 : 0.0));
            if (pass == 0) {
                pureSetHex(cr, outline);
            } else {
                const int band = static_cast<int>(t * 6.2);
                pureSetHex(cr, band % 2 == 0 ? 0xd96c3e : 0xf7e3c4);
            }
            cairo_fill(cr);
        }
    }

    // Sitting round body.
    pureEllipse(cr, 120.0, 187.0, 38.0, 30.0);
    pureSetLinear(cr, 0.0, 157.0, 0.0, 217.0, 0xd76a3d, 0xb84c29);
    cairo_fill_preserve(cr);
    pureStrokePath(cr, outline, 2.6);
    pureEllipse(cr, 120.0, 188.0, 22.0, 19.0);
    pureSetHex(cr, 0xf8e7cc);
    cairo_fill(cr);

    // Dark paws and feet.
    for (int side = -1; side <= 1; side += 2) {
        cairo_save(cr);
        cairo_translate(cr, 120.0 + side * 32.0, 191.0);
        cairo_rotate(cr, side * 0.45);
        pureEllipse(cr, 0.0, 0.0, 8.5, 12.0);
        cairo_restore(cr);
        pureSetHex(cr, 0x5a3020);
        cairo_fill_preserve(cr);
        pureStrokePath(cr, outline, 2.2);
        pureEllipse(cr, 120.0 + side * 18.0, 211.0, 11.0, 7.0);
        pureSetHex(cr, 0x5a3020);
        cairo_fill_preserve(cr);
        pureStrokePath(cr, outline, 2.2);
        pureEllipse(cr, 120.0 + side * 18.0, 212.0, 5.0, 2.6);
        pureSetHex(cr, 0xf8e7cc, 0.85);
        cairo_fill(cr);
    }

    // Ears behind the head.
    for (int side = -1; side <= 1; side += 2) {
        cairo_save(cr);
        cairo_translate(cr, 120.0 + side * 35.0, 98.0);
        cairo_rotate(cr, side * (shy ? 0.16 : 0.02));
        cairo_scale(cr, side, 1.0 + p.earPulse * 0.05);
        cairo_translate(cr, 0.0, -p.earPulse * 2.0);
        cairo_move_to(cr, -19.0, 15.0);
        cairo_curve_to(cr, -22.0, -5.0, -6.0, -30.0, 5.0, -28.0);
        cairo_curve_to(cr, 16.0, -25.0, 24.0, -5.0, 20.0, 15.0);
        cairo_close_path(cr);
        pureSetLinear(cr, 0.0, -28.0, 0.0, 15.0, 0xdb7040, 0xb64c29);
        cairo_fill_preserve(cr);
        pureStrokePath(cr, outline, 2.5);
        cairo_move_to(cr, -10.0, 8.0);
        cairo_curve_to(cr, -10.0, -6.0, -2.0, -18.0, 4.0, -17.0);
        cairo_curve_to(cr, 11.0, -14.0, 14.0, -3.0, 12.0, 9.0);
        cairo_close_path(cr);
        pureSetHex(cr, 0xf9e3c8);
        cairo_fill(cr);
        cairo_restore(cr);
    }

    // Head.
    pureEllipse(cr, 120.0, 131.0, 50.0, 43.0);
    pureSetLinear(cr, 0.0, 90.0, 0.0, 174.0, 0xe27b4a, 0xc85a32);
    cairo_fill_preserve(cr);
    pureStrokePath(cr, outline, 2.6);

    // Cream cheeks, muzzle and eyebrow spots.
    pureEllipse(cr, 88.0, 149.0, 22.0, 17.0);
    pureSetHex(cr, 0xfff0d8);
    cairo_fill(cr);
    pureEllipse(cr, 152.0, 149.0, 22.0, 17.0);
    pureSetHex(cr, 0xfff0d8);
    cairo_fill(cr);
    pureEllipse(cr, 120.0, 154.0, 21.0, 13.5);
    pureSetHex(cr, 0xfff4e0);
    cairo_fill(cr);
    pureEllipse(cr, 98.0, 105.0, 6.5, 4.0);
    pureSetHex(cr, 0xfff0d8);
    cairo_fill(cr);
    pureEllipse(cr, 142.0, 105.0, 6.5, 4.0);
    pureSetHex(cr, 0xfff0d8);
    cairo_fill(cr);
    pureHeadHighlight(cr, 85.0, 113.0, 16.0, 10.0, 0.14);

    // Cheeks and eyes.
    pureDrawCheek(cr, 84.0, 151.0, 15.0, 9.0, p.blushStrength);
    pureDrawCheek(cr, 156.0, 151.0, 15.0, 9.0, p.blushStrength);
    pureDrawEye(cr, 99.0, 128.0, 9.2, 10.8, p, 0x34201a, 0xc9833f);
    pureDrawEye(cr, 141.0, 128.0, 9.2, 10.8, p, 0x34201a, 0xc9833f);

    // Nose and mouth.
    pureEllipse(cr, 120.0, 146.0, 5.6, 4.2);
    pureSetHex(cr, 0x3b2118);
    cairo_fill(cr);
    pureSetHex(cr, outline);
    cairo_set_line_width(cr, 2.0);
    if (happy) {
        pureEllipse(cr, 120.0, 157.0, 8.5, 6.4);
        pureSetHex(cr, 0x7d2f35);
        cairo_fill(cr);
        pureEllipse(cr, 120.0, 160.0, 4.8, 2.8);
        pureSetHex(cr, 0xf58b91);
        cairo_fill(cr);
    } else {
        cairo_move_to(cr, 120.0, 149.5);
        cairo_line_to(cr, 120.0, 153.0);
        cairo_move_to(cr, 120.0, 153.0);
        cairo_curve_to(cr, 115.5, 158.0, 110.5, 156.8, 108.5, 153.8);
        cairo_move_to(cr, 120.0, 153.0);
        cairo_curve_to(cr, 124.5, 158.0, 129.5, 156.8, 131.5, 153.8);
        cairo_stroke(cr);
    }
}

// --- 柴犬·布丁 (shiba) ------------------------------------------------------

void pureDrawShiba(cairo_t* cr, const PurePose& p) {
    const uint32_t outline = 0x5a3a26;
    const bool happy = p.expr == 3;
    const bool shy = p.expr == 2;

    // Curled fluffy tail behind the body.
    const double sway = std::sin(p.tailPhase) * (happy ? 6.0 : 3.0);
    const double rootX = 148.0, rootY = 196.0;
    const double endX = 180.0 + sway * 0.7;
    const double endY = 146.0 + std::cos(p.tailPhase * 1.1) * 3.0 -
                        p.earPulse * 2.0;
    const double c1x = 194.0, c1y = 204.0;
    const double c2x = 210.0 + sway * 0.3, c2y = 166.0;
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i <= 42; ++i) {
            const double t = i / 42.0;
            const PurePt pt = pureCubicPoint(
                t, rootX, rootY, c1x, c1y, c2x, c2y, endX, endY);
            const double radius = 13.5 + (9.8 - 13.5) * t;
            pureEllipse(cr, pt.x, pt.y, radius + (pass == 0 ? 2.4 : 0.0),
                        radius + (pass == 0 ? 2.4 : 0.0));
            if (pass == 0) {
                pureSetHex(cr, outline);
            } else {
                pureSetHex(cr, t > 0.74 ? 0xfff2dc : 0xeeab5f);
            }
            cairo_fill(cr);
        }
    }

    // Sitting body.
    pureEllipse(cr, 120.0, 186.0, 38.0, 31.0);
    pureSetLinear(cr, 0.0, 155.0, 0.0, 217.0, 0xf2b66c, 0xe09a4e);
    cairo_fill_preserve(cr);
    pureStrokePath(cr, outline, 2.6);
    pureEllipse(cr, 120.0, 179.0, 24.0, 25.0);
    pureSetLinear(cr, 0.0, 154.0, 0.0, 204.0, 0xfff7e8, 0xf8e7cc);
    cairo_fill(cr);

    // Front paws.
    for (int side = -1; side <= 1; side += 2) {
        pureEllipse(cr, 120.0 + side * 19.0, 201.0, 10.5, 13.0);
        pureSetLinear(cr, 0.0, 188.0, 0.0, 214.0, 0xeeab5f, 0xdc9145);
        cairo_fill_preserve(cr);
        pureStrokePath(cr, outline, 2.3);
        pureEllipse(cr, 120.0 + side * 19.0, 209.0, 10.0, 7.2);
        pureSetHex(cr, 0xfff2dc);
        cairo_fill_preserve(cr);
        pureStrokePath(cr, outline, 2.1);
        pureSetHex(cr, 0xd8b891, 0.8);
        cairo_set_line_width(cr, 1.3);
        for (int toe = -1; toe <= 1; ++toe) {
            cairo_move_to(cr, 120.0 + side * 19.0 + toe * 3.2, 208.0);
            cairo_line_to(cr, 120.0 + side * 19.0 + toe * 3.2, 212.0);
            cairo_stroke(cr);
        }
    }

    // Pointy shiba ears behind the head.
    for (int side = -1; side <= 1; side += 2) {
        cairo_save(cr);
        cairo_translate(cr, 120.0 + side * 36.0, 100.0);
        cairo_rotate(cr, side * (shy ? 0.18 : 0.01));
        cairo_scale(cr, side, (happy ? 1.05 : 1.0) + p.earPulse * 0.05);
        cairo_translate(cr, 0.0, -p.earPulse * 2.5);
        cairo_move_to(cr, -20.0, 18.0);
        cairo_curve_to(cr, -21.0, -2.0, -11.0, -29.0, 2.0, -30.0);
        cairo_curve_to(cr, 13.0, -30.0, 23.0, -10.0, 22.0, 14.0);
        cairo_close_path(cr);
        pureSetLinear(cr, 0.0, -30.0, 0.0, 18.0, 0xf4bd75, 0xdf994b);
        cairo_fill_preserve(cr);
        pureStrokePath(cr, outline, 2.5);
        cairo_move_to(cr, -10.0, 11.0);
        cairo_curve_to(cr, -11.0, -4.0, -4.0, -18.0, 2.0, -20.0);
        cairo_curve_to(cr, 8.0, -18.0, 13.0, -5.0, 12.0, 9.0);
        cairo_close_path(cr);
        pureSetHex(cr, 0xffe8cf);
        cairo_fill(cr);
        cairo_restore(cr);
    }

    // Head.
    pureEllipse(cr, 120.0, 131.0, 49.0, 41.0);
    pureSetLinear(cr, 0.0, 91.0, 0.0, 172.0, 0xf5c17c, 0xe4a04f);
    cairo_fill_preserve(cr);
    pureStrokePath(cr, outline, 2.6);

    // Cream cheeks, muzzle and eyebrow dots.
    pureEllipse(cr, 88.0, 149.0, 22.0, 17.0);
    pureSetHex(cr, 0xfff3e0);
    cairo_fill(cr);
    pureEllipse(cr, 152.0, 149.0, 22.0, 17.0);
    pureSetHex(cr, 0xfff3e0);
    cairo_fill(cr);
    pureEllipse(cr, 120.0, 154.0, 21.0, 14.0);
    pureSetHex(cr, 0xfff6e8);
    cairo_fill(cr);
    pureEllipse(cr, 100.0, 110.0, 6.0, 3.7);
    pureSetHex(cr, 0xfff3e0);
    cairo_fill(cr);
    pureEllipse(cr, 140.0, 110.0, 6.0, 3.7);
    pureSetHex(cr, 0xfff3e0);
    cairo_fill(cr);
    pureHeadHighlight(cr, 85.0, 113.0, 16.0, 10.0, 0.14);

    // Cheeks and eyes.
    pureDrawCheek(cr, 83.0, 152.0, 15.0, 9.0, p.blushStrength);
    pureDrawCheek(cr, 157.0, 152.0, 15.0, 9.0, p.blushStrength);
    pureDrawEye(cr, 100.0, 130.0, 8.8, 10.2, p, 0x35221b, 0x8d5a34);
    pureDrawEye(cr, 140.0, 130.0, 8.8, 10.2, p, 0x35221b, 0x8d5a34);

    // Nose and mouth.
    pureEllipse(cr, 120.0, 146.0, 6.4, 4.5);
    pureSetHex(cr, 0x34201a);
    cairo_fill(cr);
    pureEllipse(cr, 118.4, 144.6, 2.0, 1.2);
    pureSetHex(cr, 0xffffff, 0.55);
    cairo_fill(cr);
    if (happy) {
        pureEllipse(cr, 120.0, 157.0, 9.0, 6.8);
        pureSetHex(cr, 0x7d3036);
        cairo_fill(cr);
        pureEllipse(cr, 120.0, 160.5, 5.2, 3.2);
        pureSetHex(cr, 0xf58b91);
        cairo_fill(cr);
        pureSetHex(cr, outline);
        cairo_set_line_width(cr, 1.8);
        cairo_move_to(cr, 120.0, 149.5);
        cairo_line_to(cr, 120.0, 152.5);
        cairo_stroke(cr);
    } else {
        pureSetHex(cr, outline);
        cairo_set_line_width(cr, 2.0);
        cairo_move_to(cr, 120.0, 149.5);
        cairo_line_to(cr, 120.0, 153.0);
        cairo_move_to(cr, 120.0, 153.0);
        cairo_curve_to(cr, 115.5, 158.0, 110.5, 156.8, 108.5, 153.8);
        cairo_move_to(cr, 120.0, 153.0);
        cairo_curve_to(cr, 124.5, 158.0, 129.5, 156.8, 131.5, 153.8);
        cairo_stroke(cr);
    }
}

// --- 云兔·麻薯 (lop bunny) ---------------------------------------------------

void pureDrawBunny(cairo_t* cr, const PurePose& p) {
    const uint32_t outline = 0x7a6264;
    const bool happy = p.expr == 3;
    const bool shy = p.expr == 2;

    // Fluffy cotton tail behind the body.
    cairo_save(cr);
    cairo_translate(cr, 162.0 + std::sin(p.tailPhase) * (happy ? 2.5 : 1.2),
                    197.0);
    const double tailR[4] = {13.0, 9.0, 8.0, 7.0};
    const double tailX[4] = {4.0, 12.0, 6.0, -3.0};
    const double tailY[4] = {0.0, -6.0, -9.0, -7.0};
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i < 4; ++i) {
            pureEllipse(cr, tailX[i], tailY[i],
                        tailR[i] + (pass == 0 ? 2.4 : 0.0),
                        tailR[i] + (pass == 0 ? 2.4 : 0.0));
            pureSetHex(cr, pass == 0 ? outline : 0xfffaf4);
            cairo_fill(cr);
        }
    }
    cairo_restore(cr);

    // Sitting body.
    pureEllipse(cr, 120.0, 186.0, 38.0, 31.0);
    pureSetLinear(cr, 0.0, 155.0, 0.0, 217.0, 0xfffaf4, 0xf0e5e0);
    cairo_fill_preserve(cr);
    pureStrokePath(cr, outline, 2.6);

    // Little feet and side paws.
    for (int side = -1; side <= 1; side += 2) {
        cairo_save(cr);
        cairo_translate(cr, 120.0 + side * 31.0, 189.0);
        cairo_rotate(cr, side * 0.45);
        pureEllipse(cr, 0.0, 0.0, 8.0, 12.5);
        cairo_restore(cr);
        pureSetHex(cr, 0xfffaf4);
        cairo_fill_preserve(cr);
        pureStrokePath(cr, outline, 2.2);
        pureEllipse(cr, 120.0 + side * 18.0, 210.0, 11.0, 7.2);
        pureSetHex(cr, 0xfffaf4);
        cairo_fill_preserve(cr);
        pureStrokePath(cr, outline, 2.2);
        pureEllipse(cr, 120.0 + side * 18.0, 211.0, 5.2, 2.6);
        pureSetHex(cr, 0xf7c6d2, 0.85);
        cairo_fill(cr);
    }

    // Long lop ears hanging down both sides of the head.
    for (int side = -1; side <= 1; side += 2) {
        cairo_save(cr);
        cairo_translate(cr, 120.0 + side * 34.0, 104.0);
        double sway = std::sin(p.time * 2.1 +
                               (side > 0 ? 0.6 : 0.0)) * 0.04 +
                      p.earPulse * 0.10;
        if (happy) sway += side * 0.10;
        if (shy) sway += side * 0.05;
        cairo_rotate(cr, side * sway);
        cairo_scale(cr, side, 1.0);
        cairo_move_to(cr, -11.0, 2.0);
        cairo_curve_to(cr, 12.0, 6.0, 23.0, 42.0, 21.0, 76.0);
        cairo_curve_to(cr, 19.0, 96.0, 2.0, 103.0, -8.0, 91.0);
        cairo_curve_to(cr, -19.0, 77.0, -21.0, 34.0, -11.0, 2.0);
        cairo_close_path(cr);
        pureSetLinear(cr, 0.0, 2.0, 0.0, 100.0, 0xfffaf4, 0xeedfd9);
        cairo_fill_preserve(cr);
        pureStrokePath(cr, outline, 2.5);
        cairo_move_to(cr, -2.0, 13.0);
        cairo_curve_to(cr, 8.0, 19.0, 14.0, 46.0, 12.0, 72.0);
        cairo_curve_to(cr, 11.0, 84.0, 2.0, 88.0, -3.0, 78.0);
        cairo_curve_to(cr, -9.0, 62.0, -10.0, 31.0, -2.0, 13.0);
        cairo_close_path(cr);
        pureSetLinear(cr, 0.0, 13.0, 0.0, 88.0, 0xf9cbd6, 0xf4aebe);
        cairo_fill(cr);
        cairo_restore(cr);
    }

    // Head.
    pureEllipse(cr, 120.0, 131.0, 50.0, 42.0);
    pureSetLinear(cr, 0.0, 91.0, 0.0, 173.0, 0xfffcf8, 0xf2e7e2);
    cairo_fill_preserve(cr);
    pureStrokePath(cr, outline, 2.6);

    // Fluffy top tuft.
    for (int i = -1; i <= 1; ++i) {
        cairo_save(cr);
        cairo_translate(cr, 120.0 + i * 8.0, 91.0 - (i == 0 ? 4.0 : 0.0));
        cairo_rotate(cr, i * 0.35);
        pureEllipse(cr, 0.0, 0.0, 5.2, 7.6 + (i == 0 ? 1.4 : 0.0));
        cairo_restore(cr);
        pureSetHex(cr, 0xfffaf4);
        cairo_fill_preserve(cr);
        pureStrokePath(cr, outline, 2.1);
    }
    pureHeadHighlight(cr, 84.0, 114.0, 16.0, 10.0, 0.2);

    // Mint bow clipped to the right ear base.
    cairo_save(cr);
    cairo_translate(cr, 160.0, 110.0);
    cairo_rotate(cr, 0.28);
    pureEllipse(cr, -7.0, 0.0, 7.5, 5.2);
    cairo_save(cr);
    cairo_scale(cr, 1.0, 1.0);
    cairo_restore(cr);
    pureSetHex(cr, 0x9fd9cf);
    cairo_fill_preserve(cr);
    pureStrokePath(cr, 0x4f8f86, 1.8);
    pureEllipse(cr, 7.0, 0.0, 7.5, 5.2);
    pureSetHex(cr, 0x9fd9cf);
    cairo_fill_preserve(cr);
    pureStrokePath(cr, 0x4f8f86, 1.8);
    pureEllipse(cr, 0.0, 0.0, 3.2, 3.2);
    pureSetHex(cr, 0x7ec4b9);
    cairo_fill_preserve(cr);
    pureStrokePath(cr, 0x4f8f86, 1.6);
    cairo_restore(cr);

    // Whisker dots, cheeks and eyes.
    pureSetHex(cr, 0xd9bfc3, 0.9);
    const double whiskers[4][2] = {
        {88.0, 146.0}, {92.0, 151.0}, {152.0, 146.0}, {148.0, 151.0}};
    for (const auto& w : whiskers) {
        pureEllipse(cr, w[0], w[1], 1.35, 1.35);
        cairo_fill(cr);
    }
    pureDrawCheek(cr, 82.0, 151.0, 16.0, 9.5, p.blushStrength);
    pureDrawCheek(cr, 158.0, 151.0, 16.0, 9.5, p.blushStrength);
    pureDrawEye(cr, 99.0, 131.0, 9.2, 11.0, p, 0x4d3538, 0xb2707c);
    pureDrawEye(cr, 141.0, 131.0, 9.2, 11.0, p, 0x4d3538, 0xb2707c);

    // Pink nose and tiny mouth.
    cairo_move_to(cr, 120.0, 140.5);
    cairo_curve_to(cr, 122.8, 141.0, 124.8, 142.8, 124.5, 144.2);
    cairo_curve_to(cr, 123.8, 146.2, 121.0, 146.8, 120.0, 146.8);
    cairo_curve_to(cr, 119.0, 146.8, 116.2, 146.2, 115.5, 144.2);
    cairo_curve_to(cr, 115.2, 142.8, 117.2, 141.0, 120.0, 140.5);
    cairo_close_path(cr);
    pureSetHex(cr, 0xf08ca0);
    cairo_fill_preserve(cr);
    pureStrokePath(cr, 0xc97082, 1.6);
    if (happy) {
        pureEllipse(cr, 120.0, 155.0, 7.8, 5.8);
        pureSetHex(cr, 0x8a3c46);
        cairo_fill(cr);
        pureEllipse(cr, 120.0, 157.8, 4.4, 2.6);
        pureSetHex(cr, 0xf7a0ac);
        cairo_fill(cr);
    } else {
        pureSetHex(cr, 0x7a6264);
        cairo_set_line_width(cr, 1.9);
        cairo_move_to(cr, 120.0, 147.0);
        cairo_line_to(cr, 120.0, 150.5);
        cairo_move_to(cr, 120.0, 150.5);
        cairo_curve_to(cr, 116.0, 155.0, 111.5, 154.0, 109.8, 151.4);
        cairo_move_to(cr, 120.0, 150.5);
        cairo_curve_to(cr, 124.0, 155.0, 128.5, 154.0, 130.2, 151.4);
        cairo_stroke(cr);
    }
}

void drawPurePet(cairo_t* cr, int kind) {
    if (kind < 0 || kind >= kPurePetCount) return;
    PurePetState& s = g_purePet;
    PurePose p;
    p.kind = kind;
    p.time = s.time;
    p.gazeX = s.gazeX;
    p.gazeY = s.gazeY;
    p.eyeClose = s.eyeClose;
    p.bounceY = s.bounceY;
    p.keyPulse = std::max(0.0, s.keyPulse);
    p.earPulse = std::max(0.0, s.earPulse);
    p.tailPhase = s.tailPhase;
    p.blush = s.blush;
    p.expr = pureExpression(s);
    p.sleeping = s.sleeping;
    p.blushStrength = std::clamp(
        s.blush * 0.95 + (p.expr == 2 ? 0.34 : 0.0) +
            (p.expr == 3 ? 0.24 : 0.0),
        0.0, 1.0);

    cairo_save(cr);
    cairo_translate(cr, ViewX, ViewY);

    // Soft ground shadow.
    const double lift = std::clamp(-p.bounceY / 18.0, 0.0, 1.0);
    pureEllipse(cr, 120.0, 219.0, 50.0 * (1.0 - lift * 0.14),
                7.6 * (1.0 - lift * 0.14));
    pureSetHex(cr, 0x3a2c2a, 0.13 * (1.0 - lift * 0.45));
    cairo_fill(cr);

    // Body transform: breathing, hop, squash, lean around the ground contact.
    const double breath =
        (s.sleeping ? std::sin(s.time * 1.5) * 1.8
                    : std::sin(s.time * 2.7) * 1.25) +
        (s.sleeping ? 1.5 : 0.0);
    const double squash = std::clamp(p.keyPulse, 0.0, 1.6);
    const double scaleX = 1.0 + squash * 0.032;
    const double scaleY = 1.0 - squash * 0.048;
    cairo_save(cr);
    cairo_translate(cr, 120.0, 212.0 + p.bounceY + breath);
    cairo_rotate(cr, s.tilt);
    cairo_scale(cr, scaleX, scaleY);
    cairo_translate(cr, -120.0, -212.0);

    switch (kind) {
        case 0: pureDrawBird(cr, p); break;
        case 1: pureDrawRedPanda(cr, p); break;
        case 2: pureDrawShiba(cr, p); break;
        default: pureDrawBunny(cr, p); break;
    }
    cairo_restore(cr);

    // Hearts and sparkles.
    for (const PureParticle& pt : s.particles) {
        const double alpha = std::clamp(pt.life, 0.0, 1.0);
        const double pop =
            0.72 + 0.28 * std::min(1.0, (1.0 - pt.life) * 7.0);
        if (pt.kind == 0) {
            cairo_save(cr);
            cairo_translate(cr, pt.x, pt.y);
            cairo_rotate(cr, std::sin(pt.life * 8.0 + pt.x) * 0.18);
            pureHeartPath(cr, 0.0, 0.0, 9.5 * pt.size * pop);
            pureSetHex(cr, 0xff7f9d, alpha * 0.92);
            cairo_fill(cr);
            pureEllipse(cr, -2.2 * pt.size, -2.4 * pt.size,
                        1.4 * pt.size, 1.1 * pt.size);
            pureSetHex(cr, 0xffffff, alpha * 0.65);
            cairo_fill(cr);
            cairo_restore(cr);
        } else {
            cairo_save(cr);
            cairo_translate(cr, pt.x, pt.y);
            cairo_rotate(cr, pt.life * 2.4);
            pureSparklePath(cr, 0.0, 0.0, 8.0 * pt.size * pop);
            pureSetHex(cr, 0xffd66b, alpha * 0.95);
            cairo_fill(cr);
            pureEllipse(cr, 0.0, 0.0, 1.8 * pt.size, 1.8 * pt.size);
            pureSetHex(cr, 0xffffff, alpha * 0.8);
            cairo_fill(cr);
            cairo_restore(cr);
        }
    }

    // Sleepy Zs when dozing after a long pause.
    if (s.sleeping) {
        for (int i = 0; i < 3; ++i) {
            const double t = std::fmod(s.time * 0.22 + i / 3.0, 1.0);
            const double alpha = std::sin(t * kPurePI) * 0.78;
            pureDrawZ(cr, 158.0 + t * 18.0 + i * 2.0,
                      106.0 - t * 32.0 - i * 3.0,
                      7.0 + t * 4.0 + i * 1.3, alpha);
        }
    }

    cairo_restore(cr);
}

}  // namespace

extern "C" {

int qingwu_cat_view_width() { return (int)ViewW; }
int qingwu_cat_view_height() { return (int)ViewH; }

void qingwu_cat_init() { initOnce(); }

// Switch to the native whale-girl companion. Returns 1 when its sprites were
// found and the render kind is active, 0 on failure (current look untouched).
int qingwu_pet_set_whale(void) {
    initOnce();
    ensureMimiSkin();
    if (!ensureWhaleSprites()) return 0;
    const bool changed = g_pet_kind != 2 || g_extraReady;
    g_extraReady = false;
    g_extraName.clear();
    g_purePetIndex = -1;
    if (g_pet_kind != 2) resetWhaleState();
    g_pet_kind = 2;
    g_settings.eyeTheme = EyeColorTheme::IceCyan;
    if (changed) g_physics.triggerPluginBounce();
    return 1;
}

// Switch to one of the keyboard-free pure pets (bird / red-panda / shiba /
// bunny, plus a few friendly aliases). Returns 1 on success, 0 on an unknown
// id while keeping the current look untouched.
int qingwu_pet_set_pure_pet(const char* id) {
    initOnce();
    ensureMimiSkin();
    const int index = purePetIndexForId(id);
    if (index < 0) return 0;
    const bool changed = g_pet_kind != 3 || g_extraReady ||
                         g_purePetIndex != index;
    if (g_pet_kind == 3 && g_purePetIndex == index && !g_extraReady) {
        return 1;
    }
    g_extraReady = false;
    g_extraName.clear();
    pureResetState(index);
    g_purePetIndex = index;
    g_pet_kind = 3;
    g_settings.eyeTheme = EyeColorTheme::IceCyan;
    if (changed) g_physics.triggerPluginBounce();
    return 1;
}

void qingwu_pet_set_kind(int kind) {
    initOnce();
    if (kind == 2) {
        qingwu_pet_set_whale();
        return;
    }
    if (kind == 3 && g_purePetIndex >= 0 && g_purePetIndex < kPurePetCount) {
        qingwu_pet_set_pure_pet(kPurePetDefs[g_purePetIndex].id);
        return;
    }
    ensureMimiSkin();
    const int wanted = kind ? 1 : 0;
    const bool changed = g_extraReady || wanted != g_pet_kind;
    g_extraReady = false;
    g_extraName.clear();
    g_purePetIndex = -1;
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
    g_purePetIndex = -1;
    g_pet_kind = 1;
    g_settings.eyeTheme = EyeColorTheme::IceCyan;
    g_physics.triggerPluginBounce();
    return 1;
}

// Display name of the active non-classic skin, or "" for the classic black cat.
const char* qingwu_pet_get_skin_name() {
    initOnce();
    if (g_extraReady) return g_extraName.c_str();
    if (g_pet_kind == 2 && ensureWhaleSprites()) return "鲸鱼娘·大肥鱼";
    if (g_pet_kind == 3 && g_purePetIndex >= 0 &&
        g_purePetIndex < kPurePetCount) {
        return kPurePetDefs[g_purePetIndex].name;
    }
    ensureMimiSkin();
    if (g_pet_kind == 1) return g_mimiSkin.name.c_str();
    return "";
}

// Active keyboard-free pure pet id ("bird" / "red-panda" / "shiba" / "bunny"),
// or "" when another look is active. Exposed for qingwu-pet's tests.
const char* qingwu_pet_get_pure_pet() {
    initOnce();
    if (g_pet_kind != 3 || g_purePetIndex < 0 ||
        g_purePetIndex >= kPurePetCount) {
        return "";
    }
    return kPurePetDefs[g_purePetIndex].id;
}

// Current expression: 0 idle, 1 blink, 2 shy, 3 happy, -1 for non-native
// looks (cats / community skins). Shared by the whale and pure pets.
int qingwu_pet_get_expression() {
    initOnce();
    if (g_pet_kind == 2 && g_whaleSprites.ready) {
        return whaleExpression(g_whale);
    }
    if (g_pet_kind == 3 && g_purePetIndex >= 0 &&
        g_purePetIndex < kPurePetCount) {
        return pureExpression(g_purePet);
    }
    return -1;
}

// Debug/test metrics for the whale companion; returns 1 when active.
int qingwu_pet_whale_metrics(double* blush, double* tailPhase, int* ripples) {
    initOnce();
    if (g_pet_kind != 2 || !g_whaleSprites.ready) return 0;
    if (blush) *blush = g_whale.blush;
    if (tailPhase) *tailPhase = g_whale.tail.phase;
    if (ripples) *ripples = (int)g_whale.ripples.size();
    return 1;
}

// Debug/test metrics for pure pets; returns 1 when a pure pet is active.
int qingwu_pet_pure_metrics(double* blush, double* bounce, int* particles) {
    initOnce();
    if (g_pet_kind != 3 || g_purePetIndex < 0 ||
        g_purePetIndex >= kPurePetCount) {
        return 0;
    }
    if (blush) *blush = g_purePet.blush;
    if (bounce) *bounce = g_purePet.keyPulse;
    if (particles) *particles = (int)g_purePet.particles.size();
    return 1;
}

void qingwu_cat_tick(double dt) {
    initOnce();
    const double now = nowSeconds();
    if (g_activeKey != PhysicalKey::None && now >= g_releaseAt) releaseKey();
    const double clamped = std::clamp(dt, 0.0, 1.0 / 15.0);
    if (g_pet_kind == 2) {
        whaleTick(clamped);
    } else if (g_pet_kind == 3 && g_purePetIndex >= 0 &&
               g_purePetIndex < kPurePetCount) {
        pureTick(clamped);
    }
    g_physics.step((float)clamped, 0.0f, 0.0f,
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
    if (g_pet_kind == 2) {
        whaleOnKey(key);
    } else if (g_pet_kind == 3 && g_purePetIndex >= 0 &&
               g_purePetIndex < kPurePetCount) {
        pureOnKey(key);
    }
    g_releaseAt = now + 0.10;
}

void qingwu_cat_commit() {
    initOnce();
    g_physics.triggerPluginBounce();
    if (g_pet_kind == 2) {
        whaleOnCommit();
    } else if (g_pet_kind == 3 && g_purePetIndex >= 0 &&
               g_purePetIndex < kPurePetCount) {
        pureOnCommit();
    }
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
    if (g_pet_kind == 2) {
        whaleOnPet();
    } else if (g_pet_kind == 3 && g_purePetIndex >= 0 &&
               g_purePetIndex < kPurePetCount) {
        pureOnPet();
    }
}

void qingwu_cat_pointer(double x, double y, double dt) {
    initOnce();
    if (g_pet_kind == 2) {
        whaleOnPointer(x, y, dt);
    } else if (g_pet_kind == 3 && g_purePetIndex >= 0 &&
               g_purePetIndex < kPurePetCount) {
        pureOnPointer(x, y);
    }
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
    if (g_pet_kind == 2 && g_whaleSprites.ready) {
        drawWhale(cr);
    } else if (g_pet_kind == 3 && g_purePetIndex >= 0 &&
               g_purePetIndex < kPurePetCount) {
        drawPurePet(cr, g_purePetIndex);
    } else if (g_extraReady) {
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
