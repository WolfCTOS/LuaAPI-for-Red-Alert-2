#include <LuaAPI/lua_engine.hpp>
#include <LuaAPI/crash_reporter.hpp>
#include <LuaAPI/logger.hpp>
#include <LuaAPI/bindings_house.hpp>
#include <LuaAPI/bindings_techno.hpp>
#include <LuaAPI/bindings_production.hpp>

#include <MinHook.h>

#include "hook_profiler.h"
#include "weapon_override.h"
#include "barrel_pitch.h"
#include "harvester_return.h"
#include "veterancy_bar.h"
#include "veterancy_xp.h"
#include "cell_labels.h"
#include "dynamic_fow_poc.h"
#include "fog_gap_probe.h"

extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}

#include <vector>

// YRpp game classes
#include <YRPP.h>

#include <string>
#include <cstring>
#include <cstdio>

namespace LuaAPI {


bool IsInGameMatch();
void ResetSession();

namespace {

// Unsorted::MainLoop - the executable per-frame loop entry point
// (gamemd.exe 1.001). 0x685650 turned out to be non-executable data
// (MH_ERROR_NOT_EXECUTABLE), so we hook the documented loop address.
constexpr uintptr_t kScenarioUpdateAddr = 0x0055D360;

typedef void(__cdecl* MainLoop_t)();
MainLoop_t g_originalMainLoop = nullptr;

// StringTable::LoadString (YRpp-documented @ 0x734E60): every CSF label lookup
// in the UI passes through here, including the main-menu "GUI:Version" label.
constexpr uintptr_t kLoadStringAddr = 0x00734E60;

bool g_loggedFirstFire = false;

std::wstring g_moduleDir;
bool g_scriptReady = false;
lua_State* g_L = nullptr;

// Pre-damage callback references, cleared on session reset to prevent
// cross-session leaks when restarting maps or missions.
std::vector<int> g_preDamageCallbackRefs;

// Scenario start callback references, fired once on the first game frame
// after a new map/mission loads. Cleared on session reset.
std::vector<int> g_scenarioStartCallbackRefs;

// Unit destruction callback references, fired when units are eliminated.
// Arguments: (victim_techno_ptr, killer_techno_ptr) — passed as nil in this
// minimal implementation; full integration queries the engine death pipeline.
std::vector<int> g_unitDestroyedCallbackRefs;

std::string Narrow(const std::wstring& wide) {
    if (wide.empty())
        return {};

    int size = WideCharToMultiByte(
        CP_UTF8,
        0,
        wide.c_str(),
        static_cast<int>(wide.size()),
        nullptr,
        0,
        nullptr,
        nullptr);

    std::string narrow(static_cast<size_t>(size), '\0');

    WideCharToMultiByte(
        CP_UTF8,
        0,
        wide.c_str(),
        static_cast<int>(wide.size()),
        narrow.data(),
        size,
        nullptr,
        nullptr);

    return narrow;
}

// StringTable watermark: intercept "GUI:Version" and append our version tag,
// replicating the Ares/Phobos main-menu version injection.
typedef const wchar_t* (__fastcall* LoadString_t)(
    const char* pLabel,
    char* pOutExtraData,
    const char* pSourceFile,
    int nLine);

LoadString_t g_originalLoadString = nullptr;

std::wstring g_versionBuffer;

// ---------------------------------------------------------------------------
// Сигнатурная проверка байтовой сигнатуры пролога функции — ТОЛЬКО ЛОГГЕР.
// С Milestone 11 / Gate 11.1 проверка больше НЕ блокирует установку хука:
// при несовпадении живых байт с ожидаемыми (другая/CnCNet-сборка) пишем
// LUA_LOG_WARN с hex живых байт, но MH_CreateHook всё равно вызывается.
// Деград (пропуск хука) происходит исключительно когда сам MH_CreateHook
// возвращает ошибку.
// ---------------------------------------------------------------------------
std::string BytesToHex(const uint8_t* bytes, size_t n) {
    std::string out;

    for (size_t i = 0; i < n; ++i) {
        char b[4];
        snprintf(b, sizeof(b), "%02X", bytes[i]);
        out += b;

        if (i + 1 < n)
            out += ' ';
    }

    return out;
}

bool LogByteSignature(
    uintptr_t addr,
    const uint8_t expected[8],
    const char* name)
{
    uint8_t actual[8] = {0};
    SIZE_T read = 0;

    if (!ReadProcessMemory(
            GetCurrentProcess(),
            reinterpret_cast<LPCVOID>(addr),
            actual,
            sizeof(actual),
            &read) ||
        read != sizeof(actual)) {

        LUA_LOG_WARN(
            "Signature read FAILED for {} @ 0x{:08X}, read={} (continuing anyway)",
            name,
            addr,
            read);

        return false;
    }

    if (memcmp(actual, expected, sizeof(actual)) != 0) {
        LUA_LOG_WARN(
            "Signature MISMATCH for {} @ 0x{:08X}: expected=[{}] live=[{}] "
            "(non-blocking, hooking anyway)",
            name,
            addr,
            BytesToHex(expected, 8),
            BytesToHex(actual, 8));

        return false;
    }

    LUA_LOG_INFO(
        "Signature OK for {} @ 0x{:08X}: [{}]",
        name,
        addr,
        BytesToHex(actual, 8));

    return true;
}

// __fastcall: pLabel arrives in ECX, pOutExtraData in EDX (YRpp declaration).
const wchar_t* __fastcall Hooked_LoadString(
    const char* pLabel,
    char* pOutExtraData,
    const char* pSourceFile,
    int nLine)
{
    if (pLabel && _stricmp(pLabel, "GUI:Version") == 0) {
        const wchar_t* original =
            g_originalLoadString
                ? g_originalLoadString(
                      pLabel,
                      pOutExtraData,
                      pSourceFile,
                      nLine)
                : L"";

        g_versionBuffer =
            std::wstring(original ? original : L"") +
            L" | LuaAPI v0.3.0";

        return g_versionBuffer.c_str();
    }

    return g_originalLoadString
        ? g_originalLoadString(
              pLabel,
              pOutExtraData,
              pSourceFile,
              nLine)
        : L"";
}

void __cdecl Hooked_MainLoop()
{
    // Crash-reporter UEF gets replaced after init (spawner/ddraw/engine) -
    // re-assert every iteration so the next fatal fault is logged with
    // address + module + recent call notes. Chain-preserving, negligible.
    LuaAPI::CrashReporter::Reassert();

    // 1. Profile frame start
    HookProfilerBeginFrame();

    // 1. Always call original game loop first.
    if (g_originalMainLoop) {
        g_originalMainLoop();
    }

    if (!g_loggedFirstFire) {
        g_loggedFirstFire = true;
        LUA_LOG_INFO("MainLoop hook fired! (first execution)");
    }

    // Gate 1.3 — per-match session hygiene. The Lua VM is per-PROCESS by
    // construction (lazy init below); without a reset, g_houseCache and all
    // mod state leak across matches in one process. The MainLoop detour is
    // the only lifecycle observation point available (no scenario-load hook
    // exists), so track the two reliable transitions here:
    //   match -> menu (IsInGameMatch true -> false), or
    //   scenario swap (ScenarioClass::Instance pointer change while in-match,
    //   e.g. a campaign mission change with no menu gap in between).
    // A backwards frame counter alone (savegame load within one scenario)
    // does NOT reset native state; mods cover that with frame-backwards
    // guards. ResetSession touches no live engine objects (registry clears
    // + lua_close; type-field restores are SEH-guarded), so firing it here
    // — after the original loop ran — is safe during teardown.
    static bool s_wasInMatch = false;
    static ScenarioClass* s_lastScenario = nullptr;

    const bool inMatch = IsInGameMatch();
    ScenarioClass* const scen = ScenarioClass::Instance;

    if (g_L && s_wasInMatch && !inMatch) {
        LUA_LOG_INFO("Match ended (return to menu): resetting Lua session");
        ResetSession();
    } else if (g_L && inMatch && s_lastScenario && scen != s_lastScenario) {
        LUA_LOG_INFO("Scenario changed mid-session: resetting Lua session");
        ResetSession();
    }

    s_wasInMatch = inMatch;
    s_lastScenario = scen;

    // 2. Profile frame end (before Lua dispatch)
    HookProfilerEndFrame();

    // 2. Dispatch Lua frame tick strictly during active gameplay.
    // Milestone 11 / Multiplayer determinism step 1: logic-frame gating.
    // MainLoop может исполняться несколько раз на один логический кадр
    // (у клиентов разный FPS). Вся ЛОГИКА (Lua Update)
    // выполняется ОДИН раз на логический кадр — только когда Unsorted::CurrentFrame
    // изменился с прошлого вызова. Иначе состояние (кулдауны, цели)
    // разошлось бы между клиентами и привело к десинхрону. Побочный плюс:
    // пер-кадровый спам лога снижается до одной записи на логический кадр.
    static unsigned int g_lastFrame = 0;

    unsigned int curFrame = Unsorted::CurrentFrame;

    // Frame counter restarted (new match/scenario): the previous match's frame
    // numbers are meaningless — resync instead of comparing against them, or
    // one frame of the new match is wrongly skipped as a "duplicate".
    if (curFrame < g_lastFrame) {
        g_lastFrame = curFrame;
    }

    if (curFrame == g_lastFrame) {
        return;
    }

    g_lastFrame = curFrame;

    try {
        if (IsInGameMatch()) {
            OnGameFrame();
        }
    } catch (...) {
        // Exception shielding.
    }
}

int LuaPrint(lua_State* L) {
    int n = lua_gettop(L);
    std::string out;

    for (int i = 1; i <= n; ++i) {
        if (i > 1)
            out += '\t';

        size_t len = 0;
        const char* s = luaL_tolstring(L, i, &len);

        out.append(s, len);
        lua_pop(L, 1);
    }

    LUA_LOG_INFO("[script] {}", out);
    return 0;
}

// Глобальный флаг: выключает экранный вывод HUD-сообщений и их звук, но
// запись в файл лога продолжается. Переключается клавишей ` (VK 0xC0).
static bool g_hudMuted = false;

int Engine_PrintMessage(lua_State* L) {
    const char* msg = luaL_checkstring(L, 1);

    if (!msg || !*msg)
        return 0;

    int wlen = MultiByteToWideChar(
        CP_UTF8,
        0,
        msg,
        -1,
        nullptr,
        0);

    if (wlen <= 0)
        return luaL_error(
            L,
            "PrintMessage: invalid UTF-8 string");

    std::wstring wide(
        static_cast<size_t>(wlen),
        L'\0');

    MultiByteToWideChar(
        CP_UTF8,
        0,
        msg,
        -1,
        &wide[0],
        wlen);

    // Мьют (клавиша `) : экран + звук пропускаем, файл-лог пишем всегда.
    if (!g_hudMuted)
        MessageListClass::Instance.PrintMessage(wide.c_str());

    LUA_LOG_INFO("[HUD] {}", msg);

    return 0;
}

// Edge-triggered опрос клавиши ` (VK 0xC0): переключает g_hudMuted.
// В файл лога пишется всегда; на экране — только если лог остался включён.
void PollHudMuteToggle() {
    static bool prev = false;

    bool down =
        (GetAsyncKeyState(0xC0) & 0x8000) != 0;

    bool edge = down && !prev;
    prev = down;

    if (!edge)
        return;

    g_hudMuted = !g_hudMuted;

    LUA_LOG_INFO(
        "[HUD] HUD output {}",
        g_hudMuted ? "muted" : "unmuted");

    if (!g_hudMuted) {
        MessageListClass::Instance.PrintMessage(
            L"HUD output unmuted");
    }
}

// Engine.SetHudMuted(bool) -> nil
// Engine.WarheadExists(id) -> boolean
//
// Mirrors Engine.WeaponExists for WarheadTypeClass. Added because
// Techno_TakeDamage takes a warhead NAME and resolves it through a SILENT
// fallback chain (named -> TerrorBombWH -> DemobombWH -> Rules->C4Warhead).
// A mod that names a warhead which does not exist in the loaded rules gets
// TerrorBombWH, which carries InfDeath=4 (Flames) -- so a radiation effect
// silently renders as infantry ON FIRE, with nothing in the mod's own output
// to say the name was wrong. The only other signal is the INFO line
// Techno_TakeDamage emits, which requires reading C++ logs to notice.
//
// With this, a mod can verify the name BEFORE using it and log which one
// actually resolved. Read-only lookup, SEH-wrapped, same shape as
// Engine.WeaponExists.
int Engine_WarheadExists(lua_State* L) {
    const char* id = luaL_checkstring(L, 1);

    if (!id || !*id) {
        lua_pushboolean(L, 0);
        return 1;
    }

    bool exists = false;

    __try {
        exists = WarheadTypeClass::Find(id) != nullptr;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        exists = false;
    }

    lua_pushboolean(L, exists ? 1 : 0);
    return 1;
}

// ---------------------------------------------------------------------------
// Engine.ListOverlayTypes() -> string
//
// Read-only census of OverlayTypeClass::Array: "index=Name|img=0|1" per line.
// Added to answer one question with evidence instead of a guess: the stock
// rules define overlays declaratively (gifts, crates, cliff edges, Tiberium),
// and a cell's OverlayTypeIndex is "what overlay lies on this cell". If any of
// them is a green toxic pool, then a Desolator-style ground effect is a plain
// index write with no allocation, no lifetime and no engine object to own.
//
// Deliberately READ-ONLY. It enumerates and reports; it does not place
// anything. Writing a cell overlay is a separate decision that should be made
// once this has shown what is actually available in the loaded rules.
//
// Deliberately POD-ONLY inside __try (C2712: a frame with __try may not hold
// objects with destructors, so no std::string here).
static int FillOverlayList(char* buf, int cap) {
    int used = 0;
    __try {
        const int n = OverlayTypeClass::Array.Count;
        for (int i = 0; i < n && i < 4096; ++i) {
            OverlayTypeClass* pType = OverlayTypeClass::Array.GetItem(i);
            if (!pType)
                continue;
            const char* id = pType->get_ID();
            // ImageLoaded is the honest "will this draw anything" flag. A type
            // can exist in the rules and have no raster, in which case indexing
            // a cell with it would be a silent no-op -- exactly the class of bug
            // this census exists to prevent.
            const int w = snprintf(buf + used, cap - used, "%d=%s|img=%d|ai=%d\n",
                                   i, id ? id : "?",
                                   pType->ImageLoaded ? 1 : 0,
                                   pType->ArrayIndex);
            if (w <= 0 || w >= cap - used)
                break;
            used += w;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        used = 0;
    }
    return used;
}

int Engine_ListOverlayTypes(lua_State* L) {
    static char buf[16384];
    const int n = FillOverlayList(buf, static_cast<int>(sizeof(buf)));
    if (n <= 0) {
        lua_pushstring(L, "");
        return 1;
    }
    lua_pushlstring(L, buf, n);
    return 1;
}

int Engine_SetHudMuted(lua_State* L) {
    g_hudMuted = lua_toboolean(L, 1) != 0;

    LUA_LOG_INFO(
        "[HUD] HUD output {}",
        g_hudMuted ? "muted" : "unmuted");

    return 0;
}

// Engine.IsHudMuted() -> bool
int Engine_IsHudMuted(lua_State* L) {
    lua_pushboolean(
        L,
        g_hudMuted ? 1 : 0);

    return 1;
}

// HUD-текст дебаг-консоли (глобал). Обновляется каждый логический кадр в
// OnGameFrame; пуст, когда режим ввода выключен. Объявлен до первого
// использования (Engine_GetDebugHudText / DrawDebugHud).
std::string g_debugHudText;

// Game.GetDebugHudText() -> string
// Lua-доступ к тексту HUD-индикатора дебаг-консоли (fallback, если прямой HUD-
// механизм не даёт видимого результата в данной сборке/ранере).
int Engine_GetDebugHudText(lua_State* L) {
    lua_pushlstring(
        L,
        g_debugHudText.c_str(),
        g_debugHudText.size());

    return 1;
}

// Lua-side persistent HUD line (mod scoreboards etc). Drawn by DrawDebugHud
// under the debug-console indicator; empty string hides it. Engine writes
// happen on the game thread only (this cfunction runs there), so the string
// swap is a plain assignment - no locking needed. Client-local display only:
// never enters the simulation, MP-safe by construction.
std::string g_modHudText;

// Game.SetModHudText(text) -> nil  (empty string clears the line)
int Engine_SetModHudText(lua_State* L) {
    size_t len = 0;
    const char* msg = luaL_optlstring(L, 1, "", &len);

    g_modHudText.assign(msg ? msg : "", msg ? len : 0);

    if (g_modHudText.size() > 120)
        g_modHudText.resize(120); // keep the corner line one row

    return 0;
}

// Game.GetModHudText() -> string (symmetric read-back, diagnostics)
int Engine_GetModHudText(lua_State* L) {
    lua_pushlstring(
        L,
        g_modHudText.c_str(),
        g_modHudText.size());

    return 1;
}

// Engine.WeaponExists(id) -> bool
// Проверяет существование оружия в rules: WeaponTypeClass::Find(id) != null.
// SEH-обёртка; возвращает false при ошибке или если id пуст.
int Engine_WeaponExists(lua_State* L) {
    const char* id = luaL_checkstring(L, 1);

    if (!id || !*id) {
        lua_pushboolean(L, 0);
        return 1;
    }

    bool exists = false;

    __try {
        exists =
            WeaponTypeClass::Find(id) != nullptr;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        exists = false;
    }

    lua_pushboolean(
        L,
        exists ? 1 : 0);

    return 1;
}

lua_State* CreateEngine() {
    lua_State* L = luaL_newstate();

    if (!L) {
        LUA_LOG_ERROR("luaL_newstate failed");
        return nullptr;
    }

    luaL_openlibs(L);
    lua_register(L, "print", LuaPrint);

    lua_newtable(L);

    lua_pushliteral(L, "0.3.0");
    lua_setfield(L, -2, "version");

    lua_pushcfunction(L, Engine_PrintMessage);
    lua_setfield(L, -2, "PrintMessage");

    lua_pushcfunction(L, Engine_WeaponExists);
    lua_setfield(L, -2, "WeaponExists");

    lua_pushcfunction(L, Engine_WarheadExists);
    lua_setfield(L, -2, "WarheadExists");

    lua_pushcfunction(L, Engine_ListOverlayTypes);
    lua_setfield(L, -2, "ListOverlayTypes");

    lua_pushcfunction(L, Engine_SetHudMuted);
    lua_setfield(L, -2, "SetHudMuted");

    lua_pushcfunction(L, Engine_IsHudMuted);
    lua_setfield(L, -2, "IsHudMuted");



    lua_setglobal(L, "Engine");

    // Global "Game" table: Game.GetDebugHudText() / SetModHudText / GetModHudText
    lua_newtable(L);

    lua_pushcfunction(L, Engine_GetDebugHudText);
    lua_setfield(L, -2, "GetDebugHudText");
    lua_pushcfunction(L, Engine_SetModHudText);
    lua_setfield(L, -2, "SetModHudText");
    lua_pushcfunction(L, Engine_GetModHudText);
    lua_setfield(L, -2, "GetModHudText");

    lua_setglobal(L, "Game");

    RegisterHouseBindings(L);
    RegisterTechnoBindings(L);
    RegisterProductionBindings(L);

    WeaponOverride::RegisterBindings(L);

    BarrelPitch::RegisterBindings(L);

    VeterancyBar::RegisterBindings(L);

    CellLabels::RegisterBindings(L);

    VeterancyXp::RegisterBindings(L);

    // TEMPORARY diagnostic PoC bridge: lets a Lua mod steer the existing
    // pixel-source override via DynamicFow.SetCell(x, y, true). Never writes
    // engine shroud state. Remove with dynamic_fow_poc.cpp.
    DynamicFowPoc::RegisterDynamicFowBindings(L);

    return L;
}

void RunInitScript(lua_State* L) {
    std::wstring scriptPath =
        g_moduleDir + L"\\scripts\\init.lua";

    // Make require() find modules next to init.lua (forward slashes for Lua).
    std::wstring scriptsDir =
        g_moduleDir + L"\\scripts";

    std::string pkgExpr =
        "package.path = '" +
        Narrow(scriptsDir) +
        "/?.lua;' .. package.path";

    for (auto& c : pkgExpr) {
        if (c == '\\')
            c = '/';
    }

    if (luaL_dostring(L, pkgExpr.c_str()) != LUA_OK) {
        LUA_LOG_ERROR("Failed to extend package.path");
        lua_pop(L, 1);
    }

    DWORD attrs =
        GetFileAttributesW(scriptPath.c_str());

    if (attrs == INVALID_FILE_ATTRIBUTES ||
        (attrs & FILE_ATTRIBUTE_DIRECTORY)) {

        LUA_LOG_WARN(
            "Script not found: {}",
            Narrow(scriptPath));

        return;
    }

    if (luaL_dofile(
            L,
            Narrow(scriptPath).c_str()) != LUA_OK) {

        const char* err =
            lua_tostring(L, -1);

        LUA_LOG_ERROR(
            "Script error: {}",
            err ? err : "unknown error");

        lua_pop(L, 1);
        return;
    }

    g_scriptReady = true;

    LUA_LOG_INFO(
        "Lua engine initialized on game thread, script executed");
}

// ---------------------------------------------------------------------------
// Слой ввода для дебаг-консоли (dev-команды ИИ). Всё выполняется в OnGameFrame
// (логический кадр). Удержание клавиши НЕ спамит: используется детект перехода
// "в прошлом кадре не нажата -> сейчас нажата" с хранением предыдущего состояния.
// ---------------------------------------------------------------------------
constexpr int kDebugCmdMax = 256;

struct DebugInputState {
    bool mode = false;
    std::string buffer;
};

DebugInputState g_debugInput;

// Узкая строка -> широкая (для TextPrint / DrawText), SEH-не требуется.
static std::wstring ToWide(const std::string& s) {
    if (s.empty())
        return L"";

    int wlen =
        MultiByteToWideChar(
            CP_UTF8,
            0,
            s.c_str(),
            -1,
            nullptr,
            0);

    if (wlen <= 0)
        return L"";

    std::wstring w(
        static_cast<size_t>(wlen),
        L'\0');

    MultiByteToWideChar(
        CP_UTF8,
        0,
        s.c_str(),
        -1,
        &w[0],
        wlen);

    if (!w.empty())
        w.pop_back();

    return w;
}

// Rисует уже подготовленную широкую HUD-строку. Вынесена в отдельную функцию
// БЕЗ C++-объектов, чтобы SEH __try не конфликтовал с unwinding (C2712).
static void DrawHudText(const wchar_t* wtext) {
    __try {
        DSurface* pSurface = DSurface::Primary;

        if (pSurface)
            pSurface->DrawText(
                wtext,
                12,
                42,
                0xFFFF00);
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        // Not fatal for a debug indicator; silently skip.
    }
}

// Модовая HUD-строка (счётчики модов). Тот же SEH-паттерн: leaf-функция без
// C++-объектов, иначе C2712. Координаты/цвет фиксированы: вторая строка под
// дебаг-индикатором, зелёная.
static void DrawModHudText(const wchar_t* wtext) {
    __try {
        DSurface* pSurface = DSurface::Primary;

        if (pSurface)
            pSurface->DrawText(
                wtext,
                12,
                62,
                0x00FF00);
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        // Not fatal for a scoreboard; silently skip.
    }
}

// Рисует g_debugHudText на видимом кадре каждый логический кадр
// (TextPrint-механизм через DSurface::DrawText).
static void DrawDebugHud() {
    // Модовая строка HUD (счётчики модов) под дебаг-индикатором.
    if (!g_modHudText.empty()) {
        std::wstring wmod = ToWide(g_modHudText);
        if (!wmod.empty())
            DrawModHudText(wmod.c_str());
    }

    if (g_debugHudText.empty())
        return;

    std::wstring wtext =
        ToWide(g_debugHudText);

    if (wtext.empty())
        return;

    DrawHudText(wtext.c_str());
}

// Детект перехода "отпущена -> нажата" для клавиши, с хранением prev-состояния.
static bool KeyEdge(
    int vk,
    bool* prevPtr)
{
    bool down =
        (GetAsyncKeyState(vk) & 0x8000) != 0;

    bool edge =
        down && !*prevPtr;

    *prevPtr = down;

    return edge;
}

static bool IsDebugPrintable(int vk) {
    return
        (vk >= 'A' && vk <= 'Z') ||
        (vk >= '0' && vk <= '9') ||
        vk == VK_SPACE;
}

// Передача команды в Lua: глобальная OnDebugCommand(text), обёрнутая в pcall.
static void CallDebugCommand(
    lua_State* L,
    const std::string& cmd)
{
    if (!L || cmd.empty())
        return;

    lua_getglobal(
        L,
        "OnDebugCommand");

    if (!lua_isfunction(L, -1)) {
        lua_pop(L, 1);
        return;
    }

    lua_pushlstring(
        L,
        cmd.data(),
        cmd.size());

    if (lua_pcall(L, 1, 0, 0) != LUA_OK) {
        const char* err =
            lua_tostring(L, -1);

        LUA_LOG_ERROR(
            "[DebugCmd] OnDebugCommand error: {}",
            err ? err : "unknown error");

        lua_pop(L, 1);
    }
}

static void ClearDebugInput() {
    g_debugInput.mode = false;
    g_debugInput.buffer.clear();
    g_debugHudText.clear();
}

static void ProcessDebugInput(lua_State* L) {
    static bool backPrev = false;
    static bool enterPrev = false;
    static bool charPrev[256] = {};

    // 1) VK_BACK: переключение режима; при включении буфер очищается.
    if (KeyEdge(VK_BACK, &backPrev)) {
        g_debugInput.mode =
            !g_debugInput.mode;

        if (g_debugInput.mode) {
            g_debugInput.buffer.clear();
            LUA_LOG_INFO(
                "[DebugCmd] input mode ENABLED");
        } else {
            LUA_LOG_INFO(
                "[DebugCmd] input mode DISABLED");
        }
    }

    if (g_debugInput.mode) {
        // 3) Печатные A-Z, 0-9 и пробел.
        for (int vk = '0'; vk <= '9'; ++vk) {
            if (KeyEdge(vk, &charPrev[vk]) &&
                g_debugInput.buffer.size() < kDebugCmdMax) {

                g_debugInput.buffer +=
                    static_cast<char>(vk);
            }
        }

        for (int vk = 'A'; vk <= 'Z'; ++vk) {
            if (KeyEdge(vk, &charPrev[vk]) &&
                g_debugInput.buffer.size() < kDebugCmdMax) {

                g_debugInput.buffer +=
                    static_cast<char>(vk);
            }
        }

        if (KeyEdge(
                VK_SPACE,
                &charPrev[VK_SPACE]) &&
            g_debugInput.buffer.size() < kDebugCmdMax) {

            g_debugInput.buffer += ' ';
        }

        // 4) VK_RETURN: передать буфер в Lua и очистить.
        if (KeyEdge(
                VK_RETURN,
                &enterPrev)) {

            if (!g_debugInput.buffer.empty()) {
                LUA_LOG_INFO(
                    "[DebugCmd] -> OnDebugCommand('{}')",
                    g_debugInput.buffer);

                CallDebugCommand(
                    L,
                    g_debugInput.buffer);

                g_debugInput.buffer.clear();
            } else {
                LUA_LOG_INFO(
                    "[DebugCmd] empty buffer, ignored");
            }
        }
    } else {
        // Режим выключен: обновляем prev для Enter, чтобы при включении
        // зажатый Enter не дал ложный edge, и обнуляем prev печатных клавиш.
        enterPrev =
            (GetAsyncKeyState(VK_RETURN) & 0x8000) != 0;

        std::memset(
            charPrev,
            0,
            sizeof(charPrev));
    }
}

} // namespace

std::wstring GetModuleDirectory(HMODULE hModule) {
    std::wstring path(
        MAX_PATH,
        L'\0');

    DWORD len = 0;

    while (true) {
        len =
            GetModuleFileNameW(
                hModule,
                path.data(),
                static_cast<DWORD>(path.size()));

        if (len == 0)
            return L"";

        if (len < path.size() - 1 &&
            GetLastError() != ERROR_INSUFFICIENT_BUFFER) {

            break;
        }

        path.resize(
            path.size() * 2);
    }

    path.resize(len);

    size_t slash =
        path.find_last_of(L"\\/");

    return slash == std::wstring::npos
        ? path
        : path.substr(0, slash);
}

void InitPaths(HMODULE hModule) {
    g_moduleDir =
        GetModuleDirectory(hModule);
}

void InstallGameHook() {
    {
        wchar_t cwd[1024]{};
        GetCurrentDirectoryW(1024, cwd);
        std::string cwdA, modA;
        for (const wchar_t* p = cwd; p && *p; ++p) cwdA.push_back(static_cast<char>(*p));
        for (wchar_t c : g_moduleDir) modA.push_back(static_cast<char>(c));
        LUA_LOG_INFO("[Startup] cwd={} moduleDir={}", cwdA, modA);
    }

    if (MH_Initialize() != MH_OK) {
        LUA_LOG_ERROR("MH_Initialize failed");
        return;
    }

    // Ванильная пролог-байтовая сигнатура (первые 8 байт) целевых функций.
    // Значения залогированы из текущей рабочей ванильной сборки gamemd.exe.
    // С Gate 11.1 проверка — логгер, НЕ блокер: при несовпадении живых байт
    // пишем WARN с hex, но всё равно вызываем MH_CreateHook. Деград (пропуск
    // хука) наступает только если сам MH_CreateHook вернёт ошибку.
    static const uint8_t kMainLoopSig[8] = {
        0xA0, 0xA0, 0xE9, 0xA8,
        0x00, 0x81, 0xEC, 0xB4
    };

    static const uint8_t kLoadStringSig[8] = {
        0x53, 0x56, 0x8B, 0xF2,
        0x8B, 0xD9, 0x85, 0xF6
    };

    // --- MainLoop (0x0055D360) ---
    LogByteSignature(
        kScenarioUpdateAddr,
        kMainLoopSig,
        "MainLoop");

    {
        // Force PAGE_EXECUTE_READWRITE BEFORE MH_CreateHook.
        DWORD oldProtect = 0;

        if (!VirtualProtect(
                reinterpret_cast<LPVOID>(kScenarioUpdateAddr),
                64,
                PAGE_EXECUTE_READWRITE,
                &oldProtect)) {

            LUA_LOG_WARN(
                "VirtualProtect(MainLoop) failed (error {})",
                GetLastError());
        }

        MH_STATUS status =
            MH_CreateHook(
                reinterpret_cast<LPVOID>(kScenarioUpdateAddr),
                reinterpret_cast<LPVOID>(&Hooked_MainLoop),
                reinterpret_cast<LPVOID*>(&g_originalMainLoop));

        LUA_LOG_INFO(
            "MH_CreateHook(MainLoop @ {:#x}) -> {} ({})",
            kScenarioUpdateAddr,
            MH_StatusToString(status),
            static_cast<int>(status));

        if (status != MH_OK) {
            LUA_LOG_WARN(
                "Skipping MainLoop hook installation (degraded): "
                "MH_CreateHook returned {}",
                static_cast<int>(status));
        } else {
            MH_STATUS enableStatus =
                MH_EnableHook(
                    reinterpret_cast<LPVOID>(kScenarioUpdateAddr));

            LUA_LOG_INFO(
                "MH_EnableHook(MainLoop) -> {} ({})",
                MH_StatusToString(enableStatus),
                static_cast<int>(enableStatus));
        }
    }

    // --- StringTable::LoadString (0x00734E60) ---
    LogByteSignature(
        kLoadStringAddr,
        kLoadStringSig,
        "LoadString");

    {
        DWORD oldProtect = 0;

        if (!VirtualProtect(
                reinterpret_cast<LPVOID>(kLoadStringAddr),
                64,
                PAGE_EXECUTE_READWRITE,
                &oldProtect)) {

            LUA_LOG_WARN(
                "VirtualProtect(LoadString) failed (error {})",
                GetLastError());
        }

        MH_STATUS status =
            MH_CreateHook(
                reinterpret_cast<LPVOID>(kLoadStringAddr),
                reinterpret_cast<LPVOID>(&Hooked_LoadString),
                reinterpret_cast<LPVOID*>(&g_originalLoadString));

        LUA_LOG_INFO(
            "MH_CreateHook(StringTable::LoadString @ {:#x}) -> {} ({})",
            kLoadStringAddr,
            MH_StatusToString(status),
            static_cast<int>(status));

        if (status != MH_OK) {
            LUA_LOG_WARN(
                "Skipping LoadString hook installation (degraded): "
                "MH_CreateHook returned {}",
                static_cast<int>(status));
        } else {
            MH_STATUS enableStatus =
                MH_EnableHook(
                    reinterpret_cast<LPVOID>(kLoadStringAddr));

            LUA_LOG_INFO(
                "MH_EnableHook(StringTable::LoadString) -> {} ({})",
                MH_StatusToString(enableStatus),
                static_cast<int>(enableStatus));
        }
    }

    // Crash reporter first: any later death logs fault address + module +
    // recent engine-contact notes to LuaAPI.crash.log (chains UEF).
    LuaAPI::CrashReporter::Init();

    // TechnoClass::GetPrimaryWeapon (weapon override) hook
    LuaAPI::WeaponOverride::Install();

    // UnitClass::DrawAsVXL (M16 path B: barrel pitch probe, draw-only)
    LuaAPI::BarrelPitch::Install();

    // TechnoClass::DrawHealthBar (per-unit veterancy progress bar, draw-only)
    LuaAPI::VeterancyBar::Install();

    // CellClass::DrawOverlay (per-cell labels, e.g. crate countdown, draw-only)
    LuaAPI::CellLabels::Install();

    // Participation XP: BuildingClass/FootClass::ReceiveDamage wrappers
    LuaAPI::VeterancyXp::Install();

    // TEMPORARY diagnostic PoC: DrawFog cell capture + frame-index substitution
    // at the shape-frame resolver. Opt-in since 2026-09-29 (crash bisection):
    // Install() attaches hooks only with LUAAPI_DFOW_HOOKS=1, otherwise it
    // logs a skip and returns false. Remove together with dynamic_fow_poc.cpp.
    LuaAPI::DynamicFowPoc::Install();

    // RUNTIME DIAGNOSTIC PROBE (read-only): Gap create/destroy entry hooks plus
    // a polling cell inspector. Creates no hooks unless LUAAPI_FOG_GAP_PROBE=1.
    LuaAPI::FogGapProbe::Install();

    // Harvester forced-return enforcement (best-effort): keeps a harvester on a
    // commanded ore field when the engine retargets Mission_Harvest.
    LuaAPI::HarvesterReturn::Install();
}

// True only while an actual match is running. Prevents OnTick, HUD messages
// and world queries from executing in the main menu / session setup screens,
// which would otherwise freeze menu input.
bool IsInGameMatch() {
    // Must have an active Scenario instance.
    if (!ScenarioClass::Instance)
        return false;

    // Must have an active local player house assigned.
    if (!HouseClass::CurrentPlayer)
        return false;

    // The scenario must have actually started ticking.
    if (Unsorted::CurrentFrame <= 0)
        return false;

    return true;
}

void OnGameFrame() {
    // Do nothing outside an active battle - keeps the main menu responsive.
    if (!IsInGameMatch())
        return;

    LuaAPI::ProcessDisabledObjects(
        Unsorted::CurrentFrame);

    LuaAPI::HarvesterReturn::EnforceFrame(
        Unsorted::CurrentFrame);

    // M16 Gate 1: one-shot diagnostic HVA frame-count scan (first logic frame,
    // i.e. after rules/voxels are loaded). Reset when the frame counter restarts,
    // so each new match rescans and the log always matches the session.
    static unsigned int s_hvaScanDoneFrame = 0;
    if (s_hvaScanDoneFrame == 0 || Unsorted::CurrentFrame < s_hvaScanDoneFrame) {
        if (Unsorted::CurrentFrame > 0) {
            LuaAPI::LogTurretHvaFrameCounts();
            LuaAPI::LogGarrisonProbe();
            s_hvaScanDoneFrame = Unsorted::CurrentFrame;
        }
    }

    // Fire pre-damage callbacks registered by mods (OnPreDamage).
    if (g_L && g_scriptReady) {
        int nrefs =
            static_cast<int>(
                g_preDamageCallbackRefs.size());

        for (int i = 0; i < nrefs; ++i) {
            int ref =
                g_preDamageCallbackRefs[i];

            luaL_unref(
                g_L,
                LUA_REGISTRYINDEX,
                ref);
        }

        g_preDamageCallbackRefs.clear();

        lua_getglobal(
            g_L,
            "OnPreDamage");

        if (lua_isfunction(g_L, -1)) {
            int ref =
                luaL_ref(
                    g_L,
                    LUA_REGISTRYINDEX);

            g_preDamageCallbackRefs.push_back(ref);
        }

        lua_pop(g_L, 1);
    }

    // === Gate 7.1: Scenario Start Hook ===
    // Fire OnScenarioStart once on the first frame after a new map/mission loads.
    if (g_L &&
        g_scriptReady &&
        Unsorted::CurrentFrame == 1) {

        int nrefs =
            static_cast<int>(
                g_scenarioStartCallbackRefs.size());

        for (int i = 0; i < nrefs; ++i) {
            int ref =
                g_scenarioStartCallbackRefs[i];

            luaL_unref(
                g_L,
                LUA_REGISTRYINDEX,
                ref);
        }

        g_scenarioStartCallbackRefs.clear();

        lua_getglobal(
            g_L,
            "OnScenarioStart");

        if (lua_isfunction(g_L, -1)) {
            int ref =
                luaL_ref(
                    g_L,
                    LUA_REGISTRYINDEX);

            g_scenarioStartCallbackRefs.push_back(ref);

            lua_pushinteger(
                g_L,
                1);

            if (lua_pcall(
                    g_L,
                    1,
                    0,
                    0) != LUA_OK) {

                const char* err =
                    lua_tostring(
                        g_L,
                        -1);

                LUA_LOG_ERROR(
                    "OnScenarioStart error: {}",
                    err ? err : "unknown error");
            }
        }

        lua_pop(g_L, 1);
    }

    // === Gate 7.2: Unit Destruction Hook ===
    // Fire OnUnitDestroyed when units are eliminated during the frame.
    if (g_L &&
        g_scriptReady &&
        IsInGameMatch()) {

        if (Unsorted::CurrentFrame > 0) {
            int nrefs =
                static_cast<int>(
                    g_unitDestroyedCallbackRefs.size());

            if (nrefs > 0) {
                for (int i = 0; i < nrefs; ++i) {
                    int ref =
                        g_unitDestroyedCallbackRefs[i];

                    luaL_unref(
                        g_L,
                        LUA_REGISTRYINDEX,
                        ref);
                }

                g_unitDestroyedCallbackRefs.clear();

                lua_getglobal(
                    g_L,
                    "OnUnitDestroyed");

                if (lua_isfunction(g_L, -1)) {
                    int ref =
                        luaL_ref(
                            g_L,
                            LUA_REGISTRYINDEX);

                    g_unitDestroyedCallbackRefs.push_back(ref);

                    // Placeholder implementation.
                    lua_pushnil(g_L);
                    lua_pushnil(g_L);

                    if (lua_pcall(
                            g_L,
                            2,
                            0,
                            0) != LUA_OK) {

                        const char* err =
                            lua_tostring(
                                g_L,
                                -1);

                        LUA_LOG_ERROR(
                            "OnUnitDestroyed error: {}",
                            err ? err : "unknown error");
                    }
                }

                lua_pop(g_L, 1);
            }
        }
    }

    // Lazily bring up the Lua engine on the main game thread.
    // Re-initializable by design (Gate 1.3): after a ResetSession
    // (g_L == nullptr) the next in-match frame rebuilds the VM and re-runs
    // init.lua, so every match starts from a fresh Lua state. (A
    // std::call_once guard stood here before Gate 1.3; once consumed it
    // could never re-fire after a reset, which would have left Lua
    // permanently dead for the rest of the process.)
    if (!g_L) {
        if (!g_moduleDir.empty()) {
            g_L = CreateEngine();

            if (g_L)
                RunInitScript(g_L);
        }
    }

    if (!g_L || !g_scriptReady)
        return;

    // Переключатель HUD-лога на клавишу ` (VK 0xC0).
    if (!g_debugInput.mode)
        PollHudMuteToggle();

    // Дебаг-консоль (dev-команды ИИ).
    ProcessDebugInput(g_L);

    // HUD-индикатор дебаг-консоли.
    if (g_debugInput.mode) {
        g_debugHudText =
            "DEBUG MODE: [" +
            g_debugInput.buffer +
            "] | ENTER=send BACKSPACE=toggle";
    } else {
        g_debugHudText.clear();
    }

    DrawDebugHud();

    lua_getglobal(
        g_L,
        "OnTick");

    if (!lua_isfunction(g_L, -1)) {
        lua_pop(g_L, 1);
        return;
    }

    lua_pushinteger(
        g_L,
        Unsorted::CurrentFrame);

    if (lua_pcall(
            g_L,
            1,
            0,
            0) != LUA_OK) {

        const char* err =
            lua_tostring(
                g_L,
                -1);

        LUA_LOG_ERROR(
            "OnTick error: {}",
            err ? err : "unknown error");

        lua_pop(g_L, 1);
    }
}

void ResetSession() {
    // 1. Clear all pre-damage callback references from the previous session.
    for (int ref : g_preDamageCallbackRefs) {
        luaL_unref(
            g_L,
            LUA_REGISTRYINDEX,
            ref);
    }

    g_preDamageCallbackRefs.clear();

    // Gate 1.3: scenario-start / unit-destroyed refs are the same
    // cross-session leak class — drop them here as well.
    for (int ref : g_scenarioStartCallbackRefs) {
        luaL_unref(
            g_L,
            LUA_REGISTRYINDEX,
            ref);
    }

    g_scenarioStartCallbackRefs.clear();

    for (int ref : g_unitDestroyedCallbackRefs) {
        luaL_unref(
            g_L,
            LUA_REGISTRYINDEX,
            ref);
    }

    g_unitDestroyedCallbackRefs.clear();

    // Clear per-session weapon overrides.
    LuaAPI::WeaponOverride::ClearAll();

    // Clear per-unit barrel pitch overrides (M16 path B).
    LuaAPI::BarrelPitch::ClearAll();

    // Clear per-session veterancy XP tracking/popups.
    LuaAPI::VeterancyBar::ClearAll();
    LuaAPI::VeterancyXp::ClearAll();

    // Drop cell labels: their keys are CellClass* from the previous map.
    LuaAPI::CellLabels::ClearAll();

    // Clear forced harvester return targets (per-session).
    LuaAPI::HarvesterReturn::ClearAll();

    // TEMPORARY diagnostic PoC: a new match starts with vanilla frames and no
    // captured cell, so nothing carries over from the previous session.
    LuaAPI::DynamicFowPoc::Disable();

    // Gate 1.3: drop timed-disable entries (raw TechnoClass* + stale expiry
    // frames from the previous match) and key edge-detect state. Neither
    // touches the engine — pure native-container clears.
    LuaAPI::ClearDisabledObjects();
    LuaAPI::ClearKeyPrevState();

    // 1b. Сброс состояния дебаг-консоли.
    ClearDebugInput();

    // 2. Reset the Lua VM state for a new match.
    if (g_L) {
        LuaAPI::ClearHouseCache(g_L);

        lua_close(g_L);
        g_L = nullptr;
    }

    g_scriptReady = false;

    g_preDamageCallbackRefs.clear();

    LUA_LOG_INFO(
        "Lua session reset: callbacks cleared, VM state reset");
}

} // namespace LuaAPI