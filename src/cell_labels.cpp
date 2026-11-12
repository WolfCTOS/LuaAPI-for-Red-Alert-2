#include "cell_labels.h"

// YRpp uses an unqualified 'byte' type but does not define it itself.
using byte = unsigned char;

#include <YRPP.h>

#include <MinHook.h>

#include <LuaAPI/logger.hpp>

#include <algorithm>
#include <cwchar>
#include <string>
#include <unordered_map>

extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

namespace LuaAPI {
namespace CellLabels {

namespace {

// CellClass::DrawOverlay (gamemd.exe 1.001, YRpp 0x47F6A0). The engine calls
// this non-virtual method for every overlay cell it draws and passes the
// overlay's screen position plus a clip rectangle. Drawing after the original
// call puts the label on top of the overlay image.
constexpr uintptr_t kDrawOverlayAddr = 0x47F6A0;

using DrawOverlayFn = void(__fastcall*)(CellClass*, void*, const Point2D*,
                                        const RectangleStruct*);
DrawOverlayFn g_original = nullptr;

struct Label {
    std::wstring text;
    COLORREF color = RGB(255, 255, 255);
    int dy = -30; // pixels above the engine-provided overlay anchor
};

// Keyed by the CellClass pointer: cells are stable for the lifetime of a map
// and the map is reset (ClearAll) between sessions.
std::unordered_map<CellClass*, Label> g_labels;

// One-shot diagnostics: tell us whether the hook fires, whether a label finds
// its cell, and whether the text reaches a surface. Cheap (each fires once per
// process) and invaluable when a draw hook silently does nothing.
bool g_loggedHookCall = false;
bool g_loggedHookWithLabels = false;
bool g_loggedMatch = false;
bool g_loggedNotCrate = false;
bool g_loggedClipped = false;
bool g_loggedNoSurface = false;
bool g_loggedDraw = false;

std::wstring Utf8ToWide(const char* s) {
    if (!s || !*s) return std::wstring();
    const int n = ::MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    if (n <= 1) return std::wstring();
    std::wstring out(static_cast<size_t>(n), L'\0');
    const int written =
        ::MultiByteToWideChar(CP_UTF8, 0, s, -1, out.data(), n);
    if (written <= 0) return std::wstring();
    out.resize(static_cast<size_t>(written - 1)); // drop the terminator
    return out;
}

// DSurface::FillRect consumes a raw 16-bit 5-6-5 value in the low word, the
// same convention as the veterancy bar's FillRect call.
COLORREF Rgb565(COLORREF color) {
    const unsigned r = (GetRValue(color) >> 3) & 0x1Fu;
    const unsigned g = (GetGValue(color) >> 2) & 0x3Fu;
    const unsigned b = (GetBValue(color) >> 3) & 0x1Fu;
    return static_cast<COLORREF>((r << 11) | (g << 5) | b);
}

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

// Kept free of C++ objects with destructors: this runs inside __try.
bool IsCrateCell(CellClass* pCell) {
    bool crate = false;
    __try {
        const int idx = pCell->OverlayTypeIndex;
        if (idx >= 0 && idx < OverlayTypeClass::Array.Count) {
            OverlayTypeClass* pType = OverlayTypeClass::Array.GetItem(idx);
            crate = (pType != nullptr && pType->Crate);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        crate = false;
    }
    return crate;
}

void DrawLabelOnSurface(const std::wstring& text, COLORREF color, int x,
                        int y) {
    __try {
        const RectangleStruct clip = DSurface::ViewBounds;
        const int w = static_cast<int>(text.size()) * 6 + 2;
        const int h = 12;
        RectangleStruct box{ x - 1, y - 1, w + 2, h + 2 };
        RectangleStruct visible;
        if (!IntersectRect(&visible, box, clip)) {
            if (!g_loggedClipped) {
                g_loggedClipped = true;
                LUA_LOG_WARN(
                    "[CellLabels] label clipped: box=({},{},{},{}) clip=({},{},{},{})",
                    box.X, box.Y, box.Width, box.Height, clip.X, clip.Y,
                    clip.Width, clip.Height);
            }
            return;
        }

        DSurface* pSurface = DSurface::Composite;
        if (!pSurface) pSurface = DSurface::Primary;
        if (!pSurface) {
            if (!g_loggedNoSurface) {
                g_loggedNoSurface = true;
                LUA_LOG_WARN("[CellLabels] no DSurface (Composite/Primary)");
            }
            return;
        }

        if (!g_loggedDraw) {
            g_loggedDraw = true;
            LUA_LOG_INFO(
                "[CellLabels] first label draw: text={} chars at ({},{}), surface={}",
                text.size(), x, y,
                pSurface == DSurface::Composite ? "Composite" : "Primary");
        }

        // Dark plate behind the digits: improves readability over bright
        // terrain and doubles as a draw probe (a visible box with no text
        // would point at a font problem rather than a hook problem).
        RectangleStruct plateVisible;
        if (IntersectRect(&plateVisible, box, clip))
            pSurface->FillRect(&plateVisible, Rgb565(RGB(0, 0, 0)));

        const wchar_t* pText = text.c_str();
        const COLORREF black = RGB(0, 0, 0);
        pSurface->DrawText(pText, x - 1, y, black);
        pSurface->DrawText(pText, x + 1, y, black);
        pSurface->DrawText(pText, x, y - 1, black);
        pSurface->DrawText(pText, x, y + 1, black);
        pSurface->DrawText(pText, x, y, color);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        // Cosmetic only: never take the renderer down.
    }
}

void DrawLabel(CellClass* pCell, const Point2D& location) {
    if (g_labels.empty() || !pCell) return;

    auto it = g_labels.find(pCell);
    if (it == g_labels.end()) return;

    if (!g_loggedMatch) {
        g_loggedMatch = true;
        LUA_LOG_INFO("[CellLabels] label matched its cell (overlay idx={})",
                     pCell->OverlayTypeIndex);
    }

    // If a label ever goes stale (crate replaced by ore, map edit), let it
    // disappear instead of floating over a non-crate overlay.
    if (!IsCrateCell(pCell)) {
        if (!g_loggedNotCrate) {
            g_loggedNotCrate = true;
            LUA_LOG_WARN(
                "[CellLabels] label cell is no longer a crate (overlay idx={})",
                pCell->OverlayTypeIndex);
        }
        return;
    }

    const Label& label = it->second;
    const int len = static_cast<int>(label.text.size());
    // Both DrawOverlay call sites in gamemd.exe pass the tile's left edge in
    // X: Location.X = cellCentreX - 30 (half of CellWidthInPixels). Add it
    // back so the label is centred over the tile, not over its left edge.
    const int x = location.X + 30 - len * 3;
    const int y = location.Y + label.dy;

    DrawLabelOnSurface(label.text, label.color, x, y);
}

void __fastcall Hooked_DrawOverlay(CellClass* pThis, void* /*edx*/,
                                   const Point2D* pLocation,
                                   const RectangleStruct* pBounds) {
    Point2D location{};
    const bool haveLocation = (pLocation != nullptr);
    if (haveLocation) location = *pLocation;

    if (!g_loggedHookCall) {
        g_loggedHookCall = true;
        LUA_LOG_INFO(
            "[CellLabels] first DrawOverlay call: labels={}, haveLocation={}",
            g_labels.size(), haveLocation);
    }

    if (!g_loggedHookWithLabels && !g_labels.empty()) {
        g_loggedHookWithLabels = true;
        LUA_LOG_INFO("[CellLabels] DrawOverlay fires while {} label(s) exist",
                     g_labels.size());
    }

    if (g_original) g_original(pThis, nullptr, pLocation, pBounds);

    if (haveLocation) DrawLabel(pThis, location);
}

// Kept free of C++ objects with destructors: this runs inside __try.
CellClass* TryGetCell(int x, int y) {
    CellClass* cell = nullptr;
    __try {
        CellStruct cs{ static_cast<short>(x), static_cast<short>(y) };
        cell = MapClass::Instance.TryGetCellAt(cs);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        cell = nullptr;
    }
    return cell;
}

int CL_SetCellLabel(lua_State* L) {
    const int x = static_cast<int>(luaL_checkinteger(L, 1));
    const int y = static_cast<int>(luaL_checkinteger(L, 2));
    const char* text = luaL_checkstring(L, 3);

    COLORREF color = RGB(255, 255, 255);
    if (lua_isnumber(L, 4))
        color = static_cast<COLORREF>(lua_tointeger(L, 4));

    int dy = -30;
    if (lua_isnumber(L, 5))
        dy = static_cast<int>(lua_tointeger(L, 5));

    CellClass* cell = TryGetCell(x, y);
    if (!cell) {
        lua_pushboolean(L, 0);
        return 1;
    }

    std::wstring wide = Utf8ToWide(text);
    if (wide.empty()) {
        g_labels.erase(cell);
    } else {
        Label label;
        label.text = std::move(wide);
        label.color = color;
        label.dy = dy;
        g_labels[cell] = std::move(label);
    }
    lua_pushboolean(L, 1);
    return 1;
}

int CL_ClearCellLabel(lua_State* L) {
    const int x = static_cast<int>(luaL_checkinteger(L, 1));
    const int y = static_cast<int>(luaL_checkinteger(L, 2));

    CellClass* cell = TryGetCell(x, y);
    if (!cell) {
        lua_pushboolean(L, 0);
        return 1;
    }
    g_labels.erase(cell);
    lua_pushboolean(L, 1);
    return 1;
}

int CL_ClearCellLabels(lua_State* L) {
    g_labels.clear();
    lua_pushinteger(L, 0);
    return 1;
}

int CL_GetCellLabelCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(g_labels.size()));
    return 1;
}

} // namespace

bool Install() {
    if (g_original) return true;

    MH_STATUS st = MH_CreateHook(
        reinterpret_cast<LPVOID>(kDrawOverlayAddr),
        reinterpret_cast<LPVOID>(&Hooked_DrawOverlay),
        reinterpret_cast<LPVOID*>(&g_original));
    if (st != MH_OK) {
        LUA_LOG_WARN("[CellLabels] MH_CreateHook(0x{:X}) -> {} ({})",
                     kDrawOverlayAddr, MH_StatusToString(st),
                     static_cast<int>(st));
        return false;
    }

    st = MH_EnableHook(reinterpret_cast<LPVOID>(kDrawOverlayAddr));
    if (st != MH_OK) {
        LUA_LOG_WARN("[CellLabels] MH_EnableHook(0x{:X}) -> {} ({})",
                     kDrawOverlayAddr, MH_StatusToString(st),
                     static_cast<int>(st));
        return false;
    }

    LUA_LOG_INFO("[CellLabels] DrawOverlay hook installed @ 0x{:X}",
                 kDrawOverlayAddr);
    return true;
}

void ClearAll() {
    g_labels.clear();
}

void RegisterBindings(lua_State* L) {
    lua_getglobal(L, "Engine");
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        lua_newtable(L);
    }

    lua_pushcfunction(L, CL_SetCellLabel);
    lua_setfield(L, -2, "SetCellLabel");

    lua_pushcfunction(L, CL_ClearCellLabel);
    lua_setfield(L, -2, "ClearCellLabel");

    lua_pushcfunction(L, CL_ClearCellLabels);
    lua_setfield(L, -2, "ClearCellLabels");

    lua_pushcfunction(L, CL_GetCellLabelCount);
    lua_setfield(L, -2, "GetCellLabelCount");

    lua_setglobal(L, "Engine");
}

} // namespace CellLabels
} // namespace LuaAPI
