#include "veterancy_bar.h"

// YRpp uses an unqualified 'byte' type but does not define it itself.
using byte = unsigned char;

#include <YRPP.h>

#include <MinHook.h>

#include <LuaAPI/logger.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <unordered_map>

extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

namespace LuaAPI {
namespace VeterancyBar {

namespace {

// TechnoClass::DrawHealthBar (gamemd.exe 1.001). The engine calls this
// virtual function for every visible techno and passes the screen position
// and clip rectangle. Drawing after the original call puts the veterancy bar
// under the unit's health bar. The bar is stacked above the vanilla health
// bar so it cannot cross the unit sprite at shallow isometric angles.
constexpr uintptr_t kDrawHealthBarAddr = 0x6F5190;

using DrawHealthBarFn = void(__fastcall*)(TechnoClass*, void*, Point2D*,
                                          RectangleStruct*);
DrawHealthBarFn g_original = nullptr;

bool g_enabled = true;
// 0 = all, 1 = own, 2 = selected (default), 3 = own or selected.
int g_mode = 2;

// XP popups ("+33 XP" over the unit). Own units only; independent of the
// bar's selected-only visibility.
bool g_xpPopups = true;
std::unordered_map<unsigned int, float> g_lastVet;
struct XpPopup {
    int amount = 0;
    unsigned int startFrame = 0;
};
std::unordered_map<unsigned int, XpPopup> g_popups;

bool IntersectRect(RectangleStruct* out, const RectangleStruct& a,
                   const RectangleStruct& b) {
    const int x1 = (std::max)(a.X, b.X);
    const int y1 = (std::max)(a.Y, b.Y);
    const int x2 = (std::min)(a.X + a.Width, b.X + b.Width);
    const int y2 = (std::min)(a.Y + a.Height, b.Y + b.Height);
    if (x2 <= x1 || y2 <= y1) return false;
    out->X = x1;
    out->Y = y1;
    out->Width = x2 - x1;
    out->Height = y2 - y1;
    return true;
}

// DSurface::FillRect consumes a raw 16-bit 5-6-5 value in the low word, the
// same convention as the bounty overlay's DrawRect call.
COLORREF Rgb565(COLORREF color) {
    const unsigned r = (GetRValue(color) >> 3) & 0x1Fu;
    const unsigned g = (GetGValue(color) >> 2) & 0x3Fu;
    const unsigned b = (GetBValue(color) >> 3) & 0x1Fu;
    return static_cast<COLORREF>((r << 11) | (g << 5) | b);
}

// Types that never show a veterancy bar: harvesters, scripted transport
// planes, engineers, and the neutral tech buildings the player cannot
// promote. Buildings are rejected separately by AbstractType, but the IDs
// are kept here as an explicit safety net for mods that change their class.
bool IsExcludedType(const char* id) {
    if (!id || !*id) return true;
    static const char* const kExcluded[] = {
        "CMIN", "CMON",                 // Chrono Miner
        "PDPLANE", "CARGOPLANE",        // cargo / transport plane
        "ENGINEER", "SENGINEER", "YENGINEER",
        "OILDERRECK", "CAOILD",         // tech oil derrick
        "CAAIRP", "GAAIRC",             // tech airport / airforce HQ
    };
    for (const char* excluded : kExcluded) {
        if (_stricmp(id, excluded) == 0) return true;
    }
    return false;
}

bool ShouldDraw(TechnoClass* pThis) {
    if (g_mode == 0) return true;

    bool selected = false;
    bool own = false;
    __try {
        selected = pThis->IsSelected;
        own = (HouseClass::CurrentPlayer != nullptr &&
               pThis->Owner == HouseClass::CurrentPlayer);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }

    switch (g_mode) {
    case 1: return own;
    case 2: return selected;
    case 3: return own || selected;
    default: return true;
    }
}

unsigned int CurrentFrameSafe() {
    unsigned int frame = 0;
    __try {
        frame = static_cast<unsigned int>(Unsorted::CurrentFrame);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        frame = 0;
    }
    return frame;
}

void DrawXpPopupText(DSurface* pSurface, const wchar_t* text, int x, int y,
                     const RectangleStruct& clip) {
    if (!pSurface || !text) return;
    if (x < clip.X || y < clip.Y ||
        x + 80 > clip.X + clip.Width ||
        y + 18 > clip.Y + clip.Height) {
        return;
    }
    const COLORREF black = RGB(0, 0, 0);
    pSurface->DrawText(text, x - 1, y, black);
    pSurface->DrawText(text, x + 1, y, black);
    pSurface->DrawText(text, x, y - 1, black);
    pSurface->DrawText(text, x, y + 1, black);
    pSurface->DrawText(text, x, y, RGB(255, 215, 0));
}

// Tracks the engine's Veterancy float and shows a short "+N XP" label when it
// grows. 100 XP = one full rank (the same scale as the bar), so the number is
// independent of the victim/killer cost mix.
void TrackXpAndDrawPopup(TechnoClass* pThis, const Point2D& location,
                         const RectangleStruct& bounds) {
    (void)bounds;
    if (!g_xpPopups || !pThis) return;

    float v = 0.0f;
    unsigned int unitId = 0;
    bool own = false;
    bool ok = false;
    __try {
        v = pThis->Veterancy.Veterancy;
        unitId = pThis->UniqueID;
        own = (HouseClass::CurrentPlayer != nullptr &&
               pThis->Owner == HouseClass::CurrentPlayer);
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    if (!ok || !own) return;

    const unsigned int now = CurrentFrameSafe();
    auto last = g_lastVet.find(unitId);
    if (last == g_lastVet.end()) {
        // First sighting (including a save with a pre-promoted unit): remember
        // the value but do not fire a popup.
        g_lastVet.emplace(unitId, v);
    } else {
        const float old = last->second;
        if (v > old + 0.0001f) {
            int xp = static_cast<int>((v - old) * 100.0f + 0.5f);
            if (xp < 1) xp = 1; // never show "+0 XP" for a real gain
            if (xp > 0) {
                XpPopup& popup = g_popups[unitId];
                popup.amount += xp;
                popup.startFrame = now;
            }
            last->second = v;
        } else if (v < old) {
            last->second = v; // rank reset / SetRookie, no popup
        }
    }

    auto popup = g_popups.find(unitId);
    if (popup == g_popups.end()) return;

    const unsigned int age = now - popup->second.startFrame;
    if (age > 90) {
        g_popups.erase(popup);
        return;
    }

    wchar_t text[32];
    swprintf(text, 32, L"+%d XP", popup->second.amount);
    const int x = location.X - 24;
    const int y = location.Y - 52 - static_cast<int>(age / 10);

    __try {
        // Use the tactical view for the text, not the health bar's per-object
        // clip: the label sits well above the unit and would otherwise be
        // rejected by the smaller clip rect.
        const RectangleStruct clip = DSurface::ViewBounds;
        DSurface* pSurface = DSurface::Composite;
        if (!pSurface) pSurface = DSurface::Primary;
        DrawXpPopupText(pSurface, text, x, y, clip);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        // Cosmetic only.
    }
}

// Draw after the original health bar. Everything engine-touching is inside
// __try: this is a cosmetic overlay and must never take the game down.
void DrawVeterancyBar(TechnoClass* pThis, const Point2D& location,
                      const RectangleStruct& bounds) {
    if (!g_enabled || !pThis) return;
    if (!ShouldDraw(pThis)) return;

    float v = 0.0f;
    bool isInfantry = false;
    bool ok = false;
    __try {
        v = pThis->Veterancy.Veterancy;
        const AbstractType type = pThis->WhatAmI();
        const char* typeId = pThis->get_ID();
        // Buildings use their own DrawHealthBar override; if a building ever
        // reaches this hook, its anchor/geometry differs and the bar would be
        // misplaced. Units/infantry/aircraft are the intended targets.
        if (type != AbstractType::Building && !IsExcludedType(typeId)) {
            isInfantry = (type == AbstractType::Infantry);
            ok = true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    if (!ok) return;

    if (v < 0.0f) v = 0.0f;

    // Two-stage bar: the engine float is cumulative (0..2), but the bar
    // resets at each rank. First full bar = veteran, second = elite.
    int rank = 0;
    if (v >= 2.0f) rank = 2;
    else if (v >= 1.0f) rank = 1;

    float frac = (rank == 2) ? 1.0f : (v - static_cast<float>(rank));
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;

    // Keep the empty track visible for the selected unit: the scale itself is
    // the affordance, even before the first XP point.
    // (Previously a rookie at 0 XP drew nothing at all.)

    const int barW = isInfantry ? 16 : 34;
    const int barH = 2;
    int x = location.X - barW / 2;
    // Below the unit, clear of the vanilla health bar above it. Only the
    // selected unit draws this bar (default mode 2), so a single marker is
    // visible at a time.
    int y = location.Y + (isInfantry ? 21 : 22);

    // 1 px dark frame around the fill, matching the vanilla health-bar look.
    RectangleStruct bg{ x - 1, y - 1, barW + 2, barH + 2 };

    const int fillW = static_cast<int>(frac * static_cast<float>(barW) + 0.5f);
    RectangleStruct fill{ x, y, fillW, barH };

    const COLORREF color = (rank == 0) ? RGB(0, 170, 255)
                          : (rank == 1) ? RGB(190, 80, 255)
                                        : RGB(255, 200, 0);

    __try {
        const RectangleStruct clip = bounds;
        RectangleStruct visible;
        if (!IntersectRect(&visible, bg, clip)) return;

        DSurface* pSurface = DSurface::Composite;
        if (!pSurface) pSurface = DSurface::Primary;
        if (!pSurface) return;

        pSurface->FillRect(&visible, Rgb565(RGB(0, 0, 0)));

        // Empty track: visible even when frac == 0, so the scale does not
        // disappear on a fresh rookie.
        RectangleStruct track{ x, y, barW, barH };
        RectangleStruct trackVisible;
        if (IntersectRect(&trackVisible, track, clip))
            pSurface->FillRect(&trackVisible, Rgb565(RGB(34, 40, 48)));

        if (fillW > 0) {
            RectangleStruct fillVisible;
            if (IntersectRect(&fillVisible, fill, clip))
                pSurface->FillRect(&fillVisible, Rgb565(color));
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        // Cosmetic only.
    }
}

void __fastcall Hooked_DrawHealthBar(TechnoClass* pThis, void* /*edx*/,
                                     Point2D* pLocation,
                                     RectangleStruct* pBounds) {
    // Copy the inputs before the original call: the engine is free to modify
    // them while drawing the health bar/pips.
    Point2D location{};
    RectangleStruct bounds{};
    const bool haveLocation = (pLocation != nullptr);
    const bool haveBounds = (pBounds != nullptr);
    if (haveLocation) location = *pLocation;
    if (haveBounds) bounds = *pBounds;

    if (g_original) g_original(pThis, nullptr, pLocation, pBounds);

    if (haveLocation) {
        if (!haveBounds) {
            __try {
                bounds = DSurface::ViewBounds;
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                return;
            }
        }
        TrackXpAndDrawPopup(pThis, location, bounds);
        DrawVeterancyBar(pThis, location, bounds);
    }
}

int VB_SetEnabled(lua_State* L) {
    SetEnabled(lua_toboolean(L, 1) != 0);
    lua_pushboolean(L, IsEnabled() ? 1 : 0);
    return 1;
}

int VB_GetEnabled(lua_State* L) {
    lua_pushboolean(L, IsEnabled() ? 1 : 0);
    return 1;
}

int VB_SetMode(lua_State* L) {
    const lua_Integer mode = luaL_checkinteger(L, 1);
    if (mode < 0 || mode > 3) {
        lua_pushboolean(L, 0);
        return 1;
    }
    SetMode(static_cast<int>(mode));
    lua_pushboolean(L, 1);
    return 1;
}

int VB_GetMode(lua_State* L) {
    lua_pushinteger(L, GetMode());
    return 1;
}

int VB_SetXpPopups(lua_State* L) {
    SetXpPopups(lua_toboolean(L, 1) != 0);
    lua_pushboolean(L, IsXpPopupsEnabled() ? 1 : 0);
    return 1;
}

int VB_GetXpPopups(lua_State* L) {
    lua_pushboolean(L, IsXpPopupsEnabled() ? 1 : 0);
    return 1;
}

} // namespace

bool Install() {
    if (g_original) return true;

    MH_STATUS st = MH_CreateHook(
        reinterpret_cast<LPVOID>(kDrawHealthBarAddr),
        reinterpret_cast<LPVOID>(&Hooked_DrawHealthBar),
        reinterpret_cast<LPVOID*>(&g_original));
    if (st != MH_OK) {
        LUA_LOG_WARN("[VeterancyBar] MH_CreateHook(0x{:X}) -> {} ({})",
                     kDrawHealthBarAddr, MH_StatusToString(st),
                     static_cast<int>(st));
        return false;
    }

    st = MH_EnableHook(reinterpret_cast<LPVOID>(kDrawHealthBarAddr));
    if (st != MH_OK) {
        LUA_LOG_WARN("[VeterancyBar] MH_EnableHook(0x{:X}) -> {} ({})",
                     kDrawHealthBarAddr, MH_StatusToString(st),
                     static_cast<int>(st));
        return false;
    }

    LUA_LOG_INFO("[VeterancyBar] DrawHealthBar hook installed @ 0x{:X}",
                 kDrawHealthBarAddr);
    return true;
}

void SetEnabled(bool enabled) {
    g_enabled = enabled;
    LUA_LOG_INFO("[VeterancyBar] enabled={}", enabled ? 1 : 0);
}

void SetMode(int mode) {
    if (mode < 0) mode = 0;
    if (mode > 3) mode = 3;
    g_mode = mode;
    LUA_LOG_INFO("[VeterancyBar] mode={} (0=all,1=own,2=selected,3=own|selected)",
                 mode);
}

bool IsEnabled() { return g_enabled; }
int GetMode() { return g_mode; }

void SetXpPopups(bool enabled) {
    g_xpPopups = enabled;
    LUA_LOG_INFO("[VeterancyBar] xp-popups={}", enabled ? 1 : 0);
}

bool IsXpPopupsEnabled() { return g_xpPopups; }

void ClearAll() {
    g_lastVet.clear();
    g_popups.clear();
}

void RegisterBindings(lua_State* L) {
    lua_getglobal(L, "Engine");
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        lua_newtable(L);
    }

    lua_pushcfunction(L, VB_SetEnabled);
    lua_setfield(L, -2, "SetVeterancyBar");

    lua_pushcfunction(L, VB_GetEnabled);
    lua_setfield(L, -2, "GetVeterancyBar");

    lua_pushcfunction(L, VB_SetMode);
    lua_setfield(L, -2, "SetVeterancyBarMode");

    lua_pushcfunction(L, VB_GetMode);
    lua_setfield(L, -2, "GetVeterancyBarMode");

    lua_pushcfunction(L, VB_SetXpPopups);
    lua_setfield(L, -2, "SetVeterancyXpPopups");

    lua_pushcfunction(L, VB_GetXpPopups);
    lua_setfield(L, -2, "GetVeterancyXpPopups");

    lua_setglobal(L, "Engine");
}

} // namespace VeterancyBar
} // namespace LuaAPI
