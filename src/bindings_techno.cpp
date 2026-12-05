#include <LuaAPI/bindings_techno.hpp>
#include <LuaAPI/bindings_house.hpp>
#include <LuaAPI/crash_reporter.hpp>
#include <LuaAPI/logger.hpp>
#include "harvester_return.h"

extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

// YRpp uses an unqualified 'byte' type but does not define it itself.
using byte = unsigned char;

// YRpp game classes
#include <YRPP.h>

#include <cmath>
#include <string>
#include <vector>

namespace LuaAPI {

// Defined below; pushes a "LuaAPI.Techno" userdata wrapping pTechno.
void PushTechno(lua_State* L, void* pTechno);

namespace {

constexpr const char* kMetaName = "LuaAPI.Techno";


// SEH-only liveness probe (POD locals only — C2712 safe). A stale userdata
// can wrap a freed TechnoClass: WhatAmI() is a virtual call and Health a raw
// field read, both of which fault on a dangling pointer. Any fault means
// "invalid", never a crash (final smoke 2026-12-06: Stop on a just-killed
// tank AV'd at 0xC0000005 in exactly this path).
bool ProbeTechno(TechnoClass* pTechno, int* whatOut, int* healthOut) {
    bool alive = false;
    int health = 0;
    __try {
        if (whatOut)
            *whatOut = static_cast<int>(pTechno->WhatAmI());
        health = pTechno->Health;
        alive = health > 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        alive = false;
    }
    if (healthOut)
        *healthOut = health;
    return alive;
}

bool IsValid(TechnoClass* pTechno) {
    return pTechno != nullptr && ProbeTechno(pTechno, nullptr, nullptr);
}

// --- Pointer validator --------------------------------------------------------
// Safely validates a TechnoClass pointer by checking:
//   - nullptr
//   - RTTI type via WhatAmI()
//   - Life flags: IsAlive (Health > 0)
//
// Returns true if valid. On invalid: logs warning to LuaAPI.log and
// the caller should return nil / "Invalid techno pointer" to Lua.
bool ValidateTechno(TechnoClass* pTechno) {
    if (!pTechno) {
        LUA_LOG_WARN("ValidateTechno: null pointer detected");
        return false;
    }

    // RTTI + life check via the SEH probe: a stale userdata may wrap a freed
    // object, where WhatAmI()/Health would fault. Fault == invalid.
    int whatInt = -1;
    int health = 0;
    const bool alive = ProbeTechno(pTechno, &whatInt, &health);
    const auto what = static_cast<AbstractType>(whatInt);
    if (what != AbstractType::Building &&
        what != AbstractType::Unit &&
        what != AbstractType::Infantry &&
        what != AbstractType::Aircraft) {
        LUA_LOG_WARN("ValidateTechno: invalid RTTI type {} for techno ptr", whatInt);
        return false;
    }

    // Life check: object must be alive (Health > 0 and not in limbo).
    if (!alive) {
        LUA_LOG_DEBUG("ValidateTechno: techno object is not alive (Health={})", health);
        return false;
    }

    return true;
}

TechnoClass* CheckTechno(lua_State* L, int idx) {
    void* ud = luaL_checkudata(L, idx, kMetaName);
    auto* pTechno = *static_cast<TechnoClass**>(ud);
    if (!pTechno) {
        luaL_error(L, "techno object is no longer valid");
        return nullptr;
    }
    return pTechno;
}

// --- instance methods ------------------------------------------------------

// obj:GetTypeName() -> string
int Techno_GetTypeName(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno))
        return 0;
    lua_pushstring(L, pTechno->GetType()->get_ID());
    return 1;
}

// obj:GetHealth() -> int
int Techno_GetHealth(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno))
        return 0;
    lua_pushinteger(L, pTechno->Health);
    return 1;
}

// obj:GetMaxHealth() -> int
int Techno_GetMaxHealth(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno))
        return 0;
    lua_pushinteger(L, pTechno->GetType()->Strength);
    return 1;
}

// obj:GetVeterancy() -> string ("rookie" | "veteran" | "elite")
// Читает TechnoClass::Veterancy (VeterancyStruct). SEH-защищённый доступ.
// Безопасен для Building/Unit/Infantry/Aircraft.
int Techno_GetVeterancy(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) { lua_pushliteral(L, "rookie"); return 1; }

    __try {
        auto& v = pTechno->Veterancy;
        if (v.IsElite())   lua_pushliteral(L, "elite");
        else if (v.IsVeteran()) lua_pushliteral(L, "veteran");
        else               lua_pushliteral(L, "rookie");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        lua_pushliteral(L, "rookie");
    }
    return 1;
}

// obj:GetAmmo() -> int
// Читает TechnoClass::Ammo. SEH-защищённый доступ; безопасен для всех техно.
int Techno_GetAmmo(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) { lua_pushinteger(L, 0); return 1; }

    int ammo = 0;
    __try {
        ammo = pTechno->Ammo;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ammo = 0;
    }
    lua_pushinteger(L, ammo);
    return 1;
}

// --- M16 Gate 1: runtime turret HVA frame control --------------------------




// obj:GetCost() -> int
// Стоимость постройки юнита (TechnoTypeClass::Cost), напр. Rhino (HTNK) = 700.
// SEH-обёртка + ValidateTechno; при ошибке 0.
int Techno_GetCost(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) { lua_pushinteger(L, 0); return 1; }

    int cost = 0;
    __try {
        auto* pType = static_cast<TechnoTypeClass*>(pTechno->GetType());
        if (pType)
            cost = pType->Cost;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        cost = 0;
    }
    lua_pushinteger(L, cost);
    return 1;
}

// obj:GetOwner() -> house | nil
int Techno_GetOwner(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno))
        return 0;
    return PushHouse(L, pTechno->Owner);
}

// obj:GetPosition() -> table {x, y, z} in map cells
int Techno_GetPosition(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno))
        return 0;

    CoordStruct coords = pTechno->GetCoords();

    lua_createtable(L, 0, 3);
    lua_pushinteger(L, coords.X / 256);
    lua_setfield(L, -2, "x");
    lua_pushinteger(L, coords.Y / 256);
    lua_setfield(L, -2, "y");
    lua_pushinteger(L, coords.Z / 256);
    lua_setfield(L, -2, "z");
    return 1;
}

// obj:IsAlive() -> bool
int Techno_IsAlive(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno))
        return 0;
    lua_pushboolean(L, IsValid(pTechno) && !pTechno->InLimbo ? 1 : 0);
    return 1;
}

// obj:GetId() -> unsigned int (engine-wide unique object ID)
int Techno_GetId(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno))
        return 0;
    lua_pushinteger(L, static_cast<lua_Integer>(pTechno->UniqueID));
    return 1;
}

// obj:GetKind() -> string ("building" | "unit" | "infantry" | "aircraft" | "other")
int Techno_GetKind(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno))
        return 0;

    switch (pTechno->WhatAmI()) {
    case AbstractType::Building:  lua_pushliteral(L, "building");  break;
    case AbstractType::Unit:      lua_pushliteral(L, "unit");      break;
    case AbstractType::Infantry:  lua_pushliteral(L, "infantry");  break;
    case AbstractType::Aircraft:  lua_pushliteral(L, "aircraft");  break;
    default:                      lua_pushliteral(L, "other");     break;
    }
    return 1;
}

// obj:GetDistanceTo(other_obj) -> number (in map cells)
int Techno_GetDistanceTo(lua_State* L) {
    auto* pSelf = CheckTechno(L, 1);
    if (!ValidateTechno(pSelf))
        return 0;

    void* ud = luaL_testudata(L, 2, kMetaName);
    if (!ud)
        return luaL_argerror(L, 2, "expected a techno object");

    auto* pOther = *static_cast<TechnoClass**>(ud);
    if (!ValidateTechno(pOther)) {
        lua_pushnil(L);
        return 1;
    }

    CoordStruct a = pSelf->GetCoords();
    CoordStruct b = pOther->GetCoords();

    double dx = static_cast<double>(a.X - b.X) / 256.0;
    double dy = static_cast<double>(a.Y - b.Y) / 256.0;
    lua_pushnumber(L, std::sqrt(dx * dx + dy * dy));
    return 1;
}

// --- navigation (FootClass only: units / infantry / aircraft) ---------------

// Returns FootClass* if the techno is a mobile unit, else nullptr.
FootClass* AsFoot(TechnoClass* pTechno) {
    switch (pTechno->WhatAmI()) {
    case AbstractType::Unit:
    case AbstractType::Infantry:
    case AbstractType::Aircraft:
        return static_cast<FootClass*>(pTechno);
    default:
        return nullptr;
    }
}

// obj:GetBaseSpeed() -> int (TechnoTypeClass::Speed — «сырая» базовая скорость
// из INI Speed=, одинакова для юнитов и пехоты). Нужна как знаменатель для
// расчёта доли выравнивания скорости. SEH + ValidateTechno; при ошибке 0.
int Techno_GetBaseSpeed(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) { lua_pushinteger(L, 0); return 1; }

    int speed = 0;
    __try {
        auto* pType = static_cast<TechnoTypeClass*>(pTechno->GetType());
        if (pType)
            speed = pType->Speed;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        speed = 0;
    }
    lua_pushinteger(L, speed);
    return 1;
}

// obj:GetSight() -> int (TechnoTypeClass::Sight — базовый радиус обзора из INI
// Sight=, в клетках; для наземных равен финальному радиусу See — см.
// docs/research/SHROUD_RCA.md §2.4: radius = Sight при Z ~= 0).
// SEH + ValidateTechno; при ошибке 0.
int Techno_GetSight(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) { lua_pushinteger(L, 0); return 1; }

    int sight = 0;
    __try {
        auto* pType = static_cast<TechnoTypeClass*>(pTechno->GetType());
        if (pType)
            sight = pType->Sight;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        sight = 0;
    }
    lua_pushinteger(L, sight);
    return 1;
}

// obj:GetSpeedFactor() -> double
// Текущий FootClass::SpeedMultiplier (доля полной скорости). Читаем её ДО
// clamp'а, чтобы потом корректно вернуть юниту исходную скорость (напр.
// ветеранский бонус). Не Foot -> 1.0.
int Techno_GetSpeedFactor(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) { lua_pushnumber(L, 1.0); return 1; }

    FootClass* pFoot = AsFoot(pTechno);
    if (!pFoot) { lua_pushnumber(L, 1.0); return 1; }

    double f = 1.0;
    __try {
        f = pFoot->SpeedMultiplier;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        f = 1.0;
    }
    lua_pushnumber(L, f);
    return 1;
}

// obj:Scatter([opt_x, opt_y]) - flee from current position (or towards a cell).
int Techno_Scatter(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno))
        return 0;

    FootClass* pFoot = AsFoot(pTechno);
    if (!pFoot)
        return 0;

    CoordStruct crd = pTechno->GetCoords();
    if (lua_gettop(L) >= 3 && lua_isnumber(L, 2) && lua_isnumber(L, 3)) {
        int cx = static_cast<int>(lua_tointeger(L, 2));
        int cy = static_cast<int>(lua_tointeger(L, 3));
        crd.X = cx * 256 + 128;
        crd.Y = cy * 256 + 128;
    }

    pFoot->Scatter(crd, true, false);
    return 0;
}

// obj:MoveTo(cellX, cellY) -> bool success
int Techno_MoveTo(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) {
        lua_pushboolean(L, 0);
        return 1;
    }

    FootClass* pFoot = AsFoot(pTechno);
    if (!pFoot) {
        lua_pushboolean(L, 0);
        return 1;
    }

    int cellX = static_cast<int>(luaL_checkinteger(L, 2));
    int cellY = static_cast<int>(luaL_checkinteger(L, 3));
    CellStruct cell{ static_cast<short>(cellX), static_cast<short>(cellY) };

    CellClass* pCell = MapClass::Instance.TryGetCellAt(cell);
    if (!pCell) {
        lua_pushboolean(L, 0);
        return 1;
    }

    // Engine-team pattern: point the nav destination at the cell, then queue Move.
    pFoot->Destination = pCell;
    pFoot->QueueMission(Mission::Move, true);

    LUA_LOG_DEBUG("[Nav] {} moving to ({},{})", pTechno->GetType()->get_ID(), cellX, cellY);
    lua_pushboolean(L, 1);
    return 1;
}

// obj:ChronoWarpTo(cellX, cellY) -> bool
// Native chrono jump through FootClass::ChronoWarpTo - the same virtual the
// engine uses for chrono units. Only FootClass-derived objects with a
// teleporting type (Chrono Miner, Chrono Commando, ...) can jump; everything
// else (buildings, off-map cells) returns false.
// (Ported from feature/yrpp-bindings, 2026-12-05.)
int Techno_ChronoWarpTo(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) {
        lua_pushboolean(L, 0);
        return 1;
    }

    FootClass* pFoot = AsFoot(pTechno);
    if (!pFoot) {
        lua_pushboolean(L, 0);
        return 1;
    }

    int cellX = static_cast<int>(luaL_checkinteger(L, 2));
    int cellY = static_cast<int>(luaL_checkinteger(L, 3));
    CellStruct cell{ static_cast<short>(cellX), static_cast<short>(cellY) };

    CellClass* pCell = MapClass::Instance.TryGetCellAt(cell);
    if (!pCell) {
        lua_pushboolean(L, 0);
        return 1;
    }

    bool ok = false;
    __try {
        CoordStruct dest = CellClass::Cell2Coord(cell, pCell->Level);
        ok = pFoot->ChronoWarpTo(dest);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }

    LUA_LOG_INFO("[Nav] {} chrono warp to ({},{}) -> {}",
                 pTechno->GetType()->get_ID(), cellX, cellY, ok);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

// obj:GetHarvestLocation() -> {x, y} | nil
// Читает текущий пункт назначения харвестера (FootClass::Destination).
// Если это CellClass — возвращает клетку в {x, y} (в клетках карты), иначе nil.
// SEH-обёртка: объект-назначение может быть освобождён движком в любой момент.
int Techno_GetHarvestLocation(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno))
        return 0;

    FootClass* pFoot = AsFoot(pTechno);
    if (!pFoot) {
        lua_pushnil(L);
        return 1;
    }

    CoordStruct coords{};
    bool got = false;
    __try {
        AbstractClass* pDest = pFoot->Destination;
        if (pDest && pDest->WhatAmI() == AbstractType::Cell) {
            coords = static_cast<CellClass*>(pDest)->GetCoords();
            got = true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        got = false;
    }

    if (!got) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 2);
    lua_pushinteger(L, coords.X / 256);
    lua_setfield(L, -2, "x");
    lua_pushinteger(L, coords.Y / 256);
    lua_setfield(L, -2, "y");
    return 1;
}

// obj:HarvestAt(cellX, cellY) -> bool
// То же, что MoveTo, но ставит миссию Mission::Harvest: харвестер идёт и
// добывает в указанной клетке. Возвращает true, если клетка разрешима и
// команда принята.
int Techno_HarvestAt(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) {
        lua_pushboolean(L, 0);
        return 1;
    }

    FootClass* pFoot = AsFoot(pTechno);
    if (!pFoot) {
        lua_pushboolean(L, 0);
        return 1;
    }

    int cellX = static_cast<int>(luaL_checkinteger(L, 2));
    int cellY = static_cast<int>(luaL_checkinteger(L, 3));
    CellStruct cell{ static_cast<short>(cellX), static_cast<short>(cellY) };

    CellClass* pCell = MapClass::Instance.TryGetCellAt(cell);
    if (!pCell) {
        lua_pushboolean(L, 0);
        return 1;
    }

    bool ok = false;
    __try {
        pFoot->Destination = pCell;
        pFoot->QueueMission(Mission::Harvest, true);
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }

    LUA_LOG_INFO("[Nav] {} ordered to harvest at ({},{})", pTechno->GetType()->get_ID(), cellX, cellY);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

// obj:ForceHarvestAt(cellX, cellY) -> bool
// Like HarvestAt, but also sets ArchiveTarget (harvester's remembered ore field)
// and registers native forced-return enforcement (hook + per-frame) to resist
// engine retargeting. Best-effort.
// (Ported from feature/yrpp-bindings, 2026-12-05; enforcement in
// src/harvester_return.cpp.)
int Techno_ForceHarvestAt(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) {
        lua_pushboolean(L, 0);
        return 1;
    }

    FootClass* pFoot = AsFoot(pTechno);
    if (!pFoot) {
        lua_pushboolean(L, 0);
        return 1;
    }

    int cellX = static_cast<int>(luaL_checkinteger(L, 2));
    int cellY = static_cast<int>(luaL_checkinteger(L, 3));
    CellStruct cell{ static_cast<short>(cellX), static_cast<short>(cellY) };

    CellClass* pCell = MapClass::Instance.TryGetCellAt(cell);
    if (!pCell) {
        lua_pushboolean(L, 0);
        return 1;
    }

    bool ok = false;
    __try {
        pTechno->SetArchiveTarget(pCell);
        pFoot->Destination = pCell;
        pFoot->QueueMission(Mission::Harvest, true);
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }

    if (ok) {
        unsigned int frame = 0;
        __try { frame = Unsorted::CurrentFrame; } __except (EXCEPTION_EXECUTE_HANDLER) { frame = 0; }
        LuaAPI::HarvesterReturn::SetForce(pTechno->UniqueID, cellX, cellY, frame);
    }

    LUA_LOG_INFO("[Nav] {} force-harvest at ({},{})", pTechno->GetType()->get_ID(), cellX, cellY);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

// obj:Hunt() - enter aggressive auto-target mode.
int Techno_Hunt(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno))
        return 0;

    FootClass* pFoot = AsFoot(pTechno);
    if (!pFoot)
        return 0;

    pFoot->QueueMission(Mission::Hunt, true);
    return 0;
}

// obj:GetMission() -> string | number
// Читает текущую миссию через нативное поле TechnoClass::CurrentMission.
// Возвращает строковое имя ("Guard", "Move", "Attack", "Stop", ...) через
// MissionControlClass::FindName, либо числовой код Mission, если имя недоступно.
int Techno_GetMission(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) { lua_pushnil(L); return 1; }

    Mission m = Mission::None;
    const char* name = nullptr;
    __try {
        m = pTechno->CurrentMission;
        name = MissionControlClass::FindName(m);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        m = Mission::None;
        name = nullptr;
    }

    if (name) {
        lua_pushstring(L, name);
    } else {
        lua_pushinteger(L, static_cast<int>(m));
    }
    return 1;
}

// obj:Attack(target) -> bool
// Нативный приказ атаки на конкретную цель: TechnoClass::SetTarget +
// QueueMission(Mission::Attack). НЕ использует хук ActiveClickWith.
// Возвращает true, если цель валидна и команда принята.
int Techno_Attack(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) { lua_pushboolean(L, 0); return 1; }

    FootClass* pFoot = AsFoot(pTechno);
    if (!pFoot) { lua_pushboolean(L, 0); return 1; }

    void* ud = luaL_testudata(L, 2, kMetaName);
    TechnoClass* pTarget = ud ? *static_cast<TechnoClass**>(ud) : nullptr;
    if (!pTarget || !ValidateTechno(pTarget)) { lua_pushboolean(L, 0); return 1; }

    __try {
        pFoot->SetTarget(pTarget);
        pFoot->QueueMission(Mission::Attack, true);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        lua_pushboolean(L, 0);
        return 1;
    }

    LUA_LOG_DEBUG("[Nav] {} ordered to attack {}", pTechno->GetType()->get_ID(),
                  pTarget->GetType()->get_ID());
    lua_pushboolean(L, 1);
    return 1;
}

// obj:Stop() -> bool
// Нативная остановка: сбрасывает цель и пункт назначения, затем ставит миссию
// Mission::Stop через нативный QueueMission. Возвращает true для мобильного юнита.
int Techno_Stop(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) { lua_pushboolean(L, 0); return 1; }

    FootClass* pFoot = AsFoot(pTechno);
    if (!pFoot) { lua_pushboolean(L, 0); return 1; }

    __try {
        pFoot->SetTarget(nullptr);
        pFoot->Destination = nullptr;
        pFoot->QueueMission(Mission::Stop, true);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        lua_pushboolean(L, 0);
        return 1;
    }

    LUA_LOG_DEBUG("[Nav] {} stopped", pTechno->GetType()->get_ID());
    lua_pushboolean(L, 1);
    return 1;
}

// obj:Unload() -> bool
// Queues the native Unload mission (vanilla deploy path for simple deployers
// such as SCHP: Mission_Unload drives Deploy()/Undeploy()).
// Same safe pattern as Techno_Stop: FootClass validation + SEH.
int Techno_Unload(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) { lua_pushboolean(L, 0); return 1; }

    FootClass* pFoot = AsFoot(pTechno);
    if (!pFoot) { lua_pushboolean(L, 0); return 1; }

    __try {
        pFoot->QueueMission(Mission::Unload, true);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        lua_pushboolean(L, 0);
        return 1;
    }

    LUA_LOG_DEBUG("[Nav] {} ordered to Unload", pTechno->GetType()->get_ID());
    lua_pushboolean(L, 1);
    return 1;
}

// obj:IsIdle() -> bool (Guard / Stop / Sleep missions)
int Techno_IsIdle(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) {
        lua_pushboolean(L, 0);
        return 1;
    }

    FootClass* pFoot = AsFoot(pTechno);
    if (!pFoot) {
        lua_pushboolean(L, 0);
        return 1;
    }

    Mission m = pFoot->CurrentMission;
    lua_pushboolean(L, (m == Mission::Guard || m == Mission::Stop || m == Mission::Sleep) ? 1 : 0);
    return 1;
}

// obj:IsAttacking() -> bool (CurrentMission == Mission::Attack)
int Techno_IsAttacking(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) {
        lua_pushboolean(L, 0);
        return 1;
    }

    FootClass* pFoot = AsFoot(pTechno);
    if (!pFoot) {
        lua_pushboolean(L, 0);
        return 1;
    }

    Mission m = pFoot->CurrentMission;
    lua_pushboolean(L, (m == Mission::Attack) ? 1 : 0);
    return 1;
}

// obj:IsOnFloor() -> bool
// Returns true if the object is on the ground (landed).
// For aircraft: true when landed on helipad/airfield; false when airborne.
int Techno_IsOnFloor(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) {
        lua_pushboolean(L, 0);
        return 1;
    }

    bool onFloor = false;
    __try {
        onFloor = pTechno->IsOnFloor();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        onFloor = false;
    }
    lua_pushboolean(L, onFloor ? 1 : 0);
    return 1;
}

// obj:IsInAir() -> bool
// Returns true if the object is airborne.
// For aircraft: true when flying; false when landed.
int Techno_IsInAir(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) {
        lua_pushboolean(L, 0);
        return 1;
    }

    bool inAir = false;
    __try {
        inAir = pTechno->IsInAir();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        inAir = false;
    }
    lua_pushboolean(L, inAir ? 1 : 0);
    return 1;
}

// obj:IsLanding() -> bool
// Returns true if the aircraft is currently in landing descent.
// Only meaningful for AircraftClass with FlyLocomotionClass.
int Techno_IsLanding(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) {
        lua_pushboolean(L, 0);
        return 1;
    }

    if (pTechno->WhatAmI() != AbstractType::Aircraft) {
        lua_pushboolean(L, 0);
        return 1;
    }

    bool isLanding = false;
    __try {
        auto* pAircraft = static_cast<AircraftClass*>(pTechno);
        if (pAircraft->Locomotor) {
            auto* pFlyLoco = locomotion_cast<FlyLocomotionClass*>(pAircraft->Locomotor);
            if (pFlyLoco) {
                isLanding = pFlyLoco->IsLanding;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        isLanding = false;
    }
    lua_pushboolean(L, isLanding ? 1 : 0);
    return 1;
}

// obj:Return() -> bool
// Orders aircraft to return to nearest airfield/helipad and land (Mission::Return).
// Only works for AircraftClass.
int Techno_Return(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) {
        lua_pushboolean(L, 0);
        return 1;
    }

    if (pTechno->WhatAmI() != AbstractType::Aircraft) {
        lua_pushboolean(L, 0);
        return 1;
    }

    FootClass* pFoot = AsFoot(pTechno);
    if (!pFoot) {
        lua_pushboolean(L, 0);
        return 1;
    }

    bool ok = false;
    __try {
        pFoot->SetTarget(nullptr);
        pFoot->Destination = nullptr;
        pFoot->QueueMission(Mission::Return, true);
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }

    LUA_LOG_DEBUG("[Nav] {} ordered to Return (land)", pTechno->GetType()->get_ID());
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

// obj:Deploy() -> bool
// Orders a deployable unit (e.g., Siege Chopper) to deploy into its ground mode.
// Calls native UnitClass::Deploy().
int Techno_Deploy(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) {
        lua_pushboolean(L, 0);
        return 1;
    }

    if (pTechno->WhatAmI() != AbstractType::Unit) {
        lua_pushboolean(L, 0);
        return 1;
    }

    auto* pUnit = static_cast<UnitClass*>(pTechno);
    bool ok = false;
    __try {
        pUnit->Deploy();
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }

    LUA_LOG_DEBUG("[Deploy] {} Deploy() called, ok={}", pTechno->GetType()->get_ID(), ok);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

// obj:TryToDeploy() -> bool
// Diagnostic: calls native UnitClass::TryToDeploy() and returns its boolean result.
// Does not call Deploy() or CanDeployNow().
int Techno_TryToDeploy(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) {
        lua_pushboolean(L, 0);
        return 1;
    }

    if (pTechno->WhatAmI() != AbstractType::Unit) {
        lua_pushboolean(L, 0);
        return 1;
    }

    auto* pUnit = static_cast<UnitClass*>(pTechno);
    bool ok = false;
    __try {
        ok = pUnit->TryToDeploy();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }

    LUA_LOG_DEBUG("[Deploy] {} TryToDeploy() called, ok={}", pTechno->GetType()->get_ID(), ok);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

// obj:Undeploy() -> bool
// Orders a deployed unit to undeploy into its mobile/air mode.
// Calls native UnitClass::Undeploy().
int Techno_Undeploy(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) {
        lua_pushboolean(L, 0);
        return 1;
    }

    if (pTechno->WhatAmI() != AbstractType::Unit) {
        lua_pushboolean(L, 0);
        return 1;
    }

    auto* pUnit = static_cast<UnitClass*>(pTechno);
    bool ok = false;
    __try {
        pUnit->Undeploy();
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }

    LUA_LOG_DEBUG("[Deploy] {} Undeploy() called, ok={}", pTechno->GetType()->get_ID(), ok);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

// obj:CanDeployNow() -> bool
// Checks if the unit can currently deploy at its location.
// Calls native FootClass::CanDeployNow().
int Techno_CanDeployNow(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) {
        lua_pushboolean(L, 0);
        return 1;
    }

    FootClass* pFoot = AsFoot(pTechno);
    if (!pFoot) {
        lua_pushboolean(L, 0);
        return 1;
    }

    bool canDeploy = false;
    __try {
        canDeploy = pFoot->CanDeployNow();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        canDeploy = false;
    }
    lua_pushboolean(L, canDeploy ? 1 : 0);
    return 1;
}

// obj:IsDeployed() -> bool
// Returns true if the unit is currently in its deployed state.
int Techno_IsDeployed(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) {
        lua_pushboolean(L, 0);
        return 1;
    }

    if (pTechno->WhatAmI() != AbstractType::Unit) {
        lua_pushboolean(L, 0);
        return 1;
    }

    auto* pUnit = static_cast<UnitClass*>(pTechno);
    bool deployed = false;
    __try {
        deployed = pUnit->Deployed;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        deployed = false;
    }
    lua_pushboolean(L, deployed ? 1 : 0);
    return 1;
}

// obj:IsDeploying() -> bool
// Returns true if the unit is currently in the process of deploying.
int Techno_IsDeploying(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) {
        lua_pushboolean(L, 0);
        return 1;
    }

    if (pTechno->WhatAmI() != AbstractType::Unit) {
        lua_pushboolean(L, 0);
        return 1;
    }

    auto* pUnit = static_cast<UnitClass*>(pTechno);
    bool deploying = false;
    __try {
        deploying = pUnit->Deploying;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        deploying = false;
    }
    lua_pushboolean(L, deploying ? 1 : 0);
    return 1;
}

// obj:IsUndeploying() -> bool
// Returns true if the unit is currently in the process of undeploying.
int Techno_IsUndeploying(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) {
        lua_pushboolean(L, 0);
        return 1;
    }

    if (pTechno->WhatAmI() != AbstractType::Unit) {
        lua_pushboolean(L, 0);
        return 1;
    }

    auto* pUnit = static_cast<UnitClass*>(pTechno);
    bool undeploying = false;
    __try {
        undeploying = pUnit->Undeploying;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        undeploying = false;
    }
    lua_pushboolean(L, undeploying ? 1 : 0);
    return 1;
}

// obj:GetTarget() -> techno | nil
// Тихая валидация (без LUA_LOG_WARN, чтобы не спамить лог): возвращает текущую
// цель юнита как TechnoClass, если это живое техно (Building/Unit/Infantry/Aircraft).
int Techno_GetTarget(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) { lua_pushnil(L); return 1; }

    AbstractClass* pTarget = pTechno->Target;
    if (!pTarget) { lua_pushnil(L); return 1; }

    auto what = pTarget->WhatAmI();
    if (what != AbstractType::Building && what != AbstractType::Unit &&
        what != AbstractType::Infantry && what != AbstractType::Aircraft) {
        lua_pushnil(L); return 1;
    }

    auto* pTargetTechno = static_cast<TechnoClass*>(pTarget);
    if (pTargetTechno->Health <= 0) { lua_pushnil(L); return 1; }

    PushTechno(L, pTargetTechno);
    return 1;
}

// === Gate 7.3: Spatial API ===

// game:GetWaypoint(waypoint_id) -> table {x, y, cell}
// Returns map coordinates for the given waypoint ID from rules/maps.
struct WaypointRead {
    bool ok;
    int x;
    int y;
};

// Tiny SEH helper: __try must not share a frame with C++ objects (C2712).
// All engine contact (Instance read, JMP_THIS calls) happens here.
WaypointRead ReadWaypointSafe(int idx) {
    WaypointRead out{ false, 0, 0 };
    __try {
        ScenarioClass* pScen = ScenarioClass::Instance;
        if (pScen && idx >= 0 && idx < 702 && pScen->IsDefinedWaypoint(idx)) {
            CellStruct cell = pScen->GetWaypointCoords(idx);
            out.ok = true;
            out.x = static_cast<int>(cell.X);
            out.y = static_cast<int>(cell.Y);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out.ok = false;
    }
    return out;
}

int game_GetWaypoint(lua_State* L) {
    int waypointId = static_cast<int>(luaL_checkinteger(L, 1));
    if (waypointId < 0 || waypointId >= 702)
        return 0; // nil: outside the engine's [0..701] waypoint range

    WaypointRead r = ReadWaypointSafe(waypointId);
    if (!r.ok)
        return 0; // nil: no live scenario, undefined waypoint, or engine fault

    lua_createtable(L, 0, 2);
    lua_pushinteger(L, r.x);              // x
    lua_setfield(L, -2, "x");
    lua_pushinteger(L, r.y);              // y
    lua_setfield(L, -2, "y");
    return 1;
}

// game:GetUnitsInRadius(x, y, radius_cells) -> table of techno pointers
// Returns all techno objects within the given radius (in map cells) from the center point.
int game_GetUnitsInRadius(lua_State* L) {
    int x = luaL_checkinteger(L, 1);
    int y = luaL_checkinteger(L, 2);
    int radius = luaL_checkinteger(L, 3);

    lua_createtable(L, 0, TechnoClass::Array.Count);
    int n = 0;

    for (int i = 0; i < TechnoClass::Array.Count; ++i) {
        TechnoClass* pTechno = TechnoClass::Array.GetItem(i);
        if (!pTechno)
            continue;

        // Validate the techno pointer safety
        if (!ValidateTechno(pTechno))
            continue;

        // Get coords and compute distance.
        // Leptons overflow signed 32-bit when squared (1 cell = 256 leptons),
        // so the delta math is 64-bit.
        CoordStruct coords = pTechno->GetCoords();
        long long dx = static_cast<long long>(coords.X) - static_cast<long long>(x) * 256;
        long long dy = static_cast<long long>(coords.Y) - static_cast<long long>(y) * 256;
        double dist = std::sqrt(static_cast<double>(dx * dx + dy * dy)) / 256.0;

        if (dist <= static_cast<double>(radius)) {
            PushTechno(L, pTechno);
            lua_seti(L, -2, ++n);
        }
    }
    return 1;
}

// M10 multi-turret bindings removed 2026-09-21 (see CHANGELOG). IronCurtain removed in 0.3.0.
// (M10 SetSubTurretTarget / FireSubTurret / ClearSubTurrets / SetSplitTargets /
// FireSplitSalvo removed 2026-09-21 with the SubTurretManager.)

// (M10 FireProjectile removed 2026-09-21 with BulletHook; it was the only
// BulletHook::Register caller and had no live consumers.)

// obj:Sell() -> bool — sells a building through the native
// ObjectClass::Sell virtual (vtable dispatch, no hardcoded address — the
// same call the engine makes for the player sell action). Buildings only;
// the engine honors per-type Unsellable and settles occupants/repair state
// itself. SEH-guarded, POD-only locals (C2712). Added for SmartAI surrender
// visibility (a surrendered house liquidates its base); any Lua caller gets
// the standard engine semantics, including refund.
// Returns true when the sell path was entered.
int Techno_Sell(lua_State* L) {
    auto* pTechno = CheckTechno(L, 1);
    if (!ValidateTechno(pTechno)) { lua_pushboolean(L, 0); return 1; }
    bool isBuilding = false;
    __try {
        isBuilding = (pTechno->WhatAmI() == AbstractType::Building);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        lua_pushboolean(L, 0); return 1;
    }
    if (!isBuilding) { lua_pushboolean(L, 0); return 1; }
    __try {
        pTechno->Sell(-1); // -1 = Always sell (ObjectClass contract)
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        lua_pushboolean(L, 0); return 1;
    }
    lua_pushboolean(L, 1);
    return 1;
}

const luaL_Reg kTechnoMethods[] = {
    { "GetTypeName",   Techno_GetTypeName   },
    { "GetHealth",     Techno_GetHealth     },
    { "GetMaxHealth",  Techno_GetMaxHealth  },
    { "GetVeterancy",  Techno_GetVeterancy  },
    { "GetAmmo",       Techno_GetAmmo       },
    { "GetCost",       Techno_GetCost       },
    { "GetBaseSpeed",  Techno_GetBaseSpeed  },
    { "GetSight",      Techno_GetSight      },
    { "GetOwner",      Techno_GetOwner      },
    { "GetPosition",   Techno_GetPosition   },
    { "IsAlive",       Techno_IsAlive       },
    { "GetDistanceTo", Techno_GetDistanceTo },
    { "GetId",         Techno_GetId         },
    { "GetKind",       Techno_GetKind       },
    { "Scatter",       Techno_Scatter       },
    { "MoveTo",        Techno_MoveTo        },
    { "ChronoWarpTo",  Techno_ChronoWarpTo  },
    { "GetHarvestLocation", Techno_GetHarvestLocation },
    { "HarvestAt",     Techno_HarvestAt     },
    { "ForceHarvestAt", Techno_ForceHarvestAt },
    { "Hunt",          Techno_Hunt          },
    { "Attack",        Techno_Attack        },
    { "Stop",          Techno_Stop          },
    { "Unload",        Techno_Unload        },
    { "GetMission",    Techno_GetMission    },
    { "IsIdle",        Techno_IsIdle        },
    { "IsAttacking",   Techno_IsAttacking   },
    { "IsOnFloor",     Techno_IsOnFloor     },
    { "IsInAir",       Techno_IsInAir       },
    { "IsLanding",     Techno_IsLanding     },
    { "Return",        Techno_Return        },
    { "Deploy",        Techno_Deploy        },
    { "TryToDeploy",   Techno_TryToDeploy   },
    { "Undeploy",      Techno_Undeploy      },
    { "CanDeployNow",  Techno_CanDeployNow  },
    { "IsDeployed",    Techno_IsDeployed    },
    { "IsDeploying",   Techno_IsDeploying   },
    { "IsUndeploying", Techno_IsUndeploying },
    { "GetTarget",     Techno_GetTarget     },
    { "Sell",           Techno_Sell           },
    { nullptr, nullptr }
};

// --- AI team visibility (SmartAI M1-A, read-only) ----------------------------
// Vanilla AI organizes attacks via TeamClass instances (TeamClass::Array):
// each team has a TeamType (INI id), an owner/target HouseClass, a current
// script mission index, and FootClass members linked FirstUnit->
// NextTeamMember. LuaAPI previously exposed none of this, so Lua could
// neither see nor attribute vanilla attack waves.
//
// World.GetAITeams() returns plain data tables (no userdata, no writes):
//   { index, teamtype, owner, targetHouse|nil, scriptMission|nil,
//     totalObjects, isFullStrength, isUnderStrength, isHasBeen,
//     creationFrame, members = {UniqueID, ...} }
// House names reuse the house:GetName() ID space for cross-reference.
// Member identity uses engine UniqueID; team identity uses the scan-local
// array index (TeamClass instances are NOT assigned engine UniqueIDs —
// live 2026-09-23: UniqueID reads back 0xFFFFFFFF for every team — so for
// tracking across scans combine teamtype + creationFrame + member set).
// Array membership proves liveness — never raw pointers. All engine reads
// are SEH-guarded in tiny POD-only helpers (C2712: no C++ objects with
// destructors inside __try).

namespace {

constexpr int kMaxTeamMembers = 64;
constexpr int kMaxTeamsPerCall = 512;
constexpr int kIdBuf = 64;

struct TeamSnapshot {
    bool ok = false;
    unsigned int id = 0; // scan-local TeamClass::Array index (see note above)
    char teamtype[kIdBuf] = {};
    char owner[kIdBuf] = {};
    char target[kIdBuf] = {};
    bool hasTarget = false;
    int scriptMission = -1;
    bool hasScript = false;
    int totalObjects = 0;
    bool isFullStrength = false;
    bool isUnderStrength = false;
    bool isHasBeen = false;
    int creationFrame = 0;
    unsigned int members[kMaxTeamMembers] = {};
    int memberCount = 0;
};

void CopyIdChars(char* dst, const char* src) {
    if (!dst)
        return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    for (int i = 0; i < kIdBuf - 1; ++i) {
        char c = '\0';
        __try {
            c = src[i];
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            break;
        }
        dst[i] = c;
        if (c == '\0')
            return;
    }
    dst[kIdBuf - 1] = '\0';
}

// HouseClass* -> house type ID string (same space as house:GetName()).
// Membership is proven by HouseClass::Array pointer comparison (no deref);
// the ID read itself is SEH-guarded. Returns false when the pointer is not
// a live house.
bool ReadHouseId(HouseClass* pHouse, char* dst) {
    if (!pHouse || !dst)
        return false;
    bool member = false;
    __try {
        for (int i = 0; i < HouseClass::Array.Count; ++i) {
            if (HouseClass::Array.GetItem(i) == pHouse) {
                member = true;
                break;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    if (!member)
        return false;
    const char* idStr = nullptr;
    __try {
        idStr = pHouse->get_ID();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    CopyIdChars(dst, idStr);
    return dst[0] != '\0';
}

void ReadTeamSafe(TeamClass* pTeam, TeamSnapshot& out) {
    if (!pTeam)
        return;
    __try {
        if (pTeam->WhatAmI() != AbstractType::Team)
            return;
        // NOTE: TeamClass::UniqueID is never assigned by the engine (reads
        // back 0xFFFFFFFF live) — the caller stamps the scan-local index.
        out.totalObjects = pTeam->TotalObjects;
        out.isFullStrength = pTeam->IsFullStrength;
        out.isUnderStrength = pTeam->IsUnderStrength;
        out.isHasBeen = pTeam->IsHasBeen;
        out.creationFrame = pTeam->CreationFrame;

        TeamTypeClass* pType = pTeam->Type;
        if (pType) {
            const char* typeId = pType->get_ID();
            CopyIdChars(out.teamtype, typeId);
        }

        ScriptClass* pScript = pTeam->CurrentScript;
        if (pScript) {
            out.scriptMission = pScript->CurrentMission;
            out.hasScript = true;
        }

        FootClass* pCur = pTeam->FirstUnit;
        int guard = 0;
        while (pCur && out.memberCount < kMaxTeamMembers && guard < kMaxTeamMembers + 8) {
            ++guard;
            auto what = pCur->WhatAmI();
            if (what != AbstractType::Unit && what != AbstractType::Infantry &&
                what != AbstractType::Aircraft) {
                break;
            }
            auto* pTech = static_cast<TechnoClass*>(pCur);
            if (pTech->Health <= 0)
                break;
            out.members[out.memberCount++] = pTech->UniqueID;
            pCur = pCur->NextTeamMember;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }

    // Pointer-chasing reads (owner/target houses) stay outside the main
    // __try so a fault there cannot mask a good partial snapshot; each is
    // guarded internally.
    if (!ReadHouseId(pTeam->Owner, out.owner))
        return;
    char tgt[kIdBuf] = {};
    if (pTeam->Target && ReadHouseId(pTeam->Target, tgt)) {
        for (int i = 0; i < kIdBuf; ++i) {
            out.target[i] = tgt[i];
            if (tgt[i] == '\0')
                break;
        }
        out.hasTarget = true;
    }
    out.ok = true;
}

} // anonymous namespace

// World.GetAITeams() -> array of plain team tables (see above).
int World_GetAITeams(lua_State* L) {
    lua_newtable(L);
    int n = 0;
    int count = 0;
    __try {
        count = TeamClass::Array.Count;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 1; // empty table on unreadable array
    }
    if (count < 0 || count > kMaxTeamsPerCall)
        return 1;
    for (int i = 0; i < count; ++i) {
        TeamClass* pTeam = nullptr;
        __try {
            pTeam = TeamClass::Array.GetItem(i);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            continue;
        }
        TeamSnapshot snap;
        ReadTeamSafe(pTeam, snap);
        if (!snap.ok)
            continue;
        snap.id = static_cast<unsigned int>(i);

        lua_newtable(L);
        lua_pushinteger(L, static_cast<lua_Integer>(snap.id));
        lua_setfield(L, -2, "index");
        lua_pushstring(L, snap.teamtype);
        lua_setfield(L, -2, "teamtype");
        lua_pushstring(L, snap.owner);
        lua_setfield(L, -2, "owner");
        if (snap.hasTarget) {
            lua_pushstring(L, snap.target);
        } else {
            lua_pushnil(L);
        }
        lua_setfield(L, -2, "targetHouse");
        if (snap.hasScript) {
            lua_pushinteger(L, snap.scriptMission);
        } else {
            lua_pushnil(L);
        }
        lua_setfield(L, -2, "scriptMission");
        lua_pushinteger(L, snap.totalObjects);
        lua_setfield(L, -2, "totalObjects");
        lua_pushboolean(L, snap.isFullStrength ? 1 : 0);
        lua_setfield(L, -2, "isFullStrength");
        lua_pushboolean(L, snap.isUnderStrength ? 1 : 0);
        lua_setfield(L, -2, "isUnderStrength");
        lua_pushboolean(L, snap.isHasBeen ? 1 : 0);
        lua_setfield(L, -2, "isHasBeen");
        lua_pushinteger(L, snap.creationFrame);
        lua_setfield(L, -2, "creationFrame");
        lua_createtable(L, snap.memberCount, 0);
        for (int m = 0; m < snap.memberCount; ++m) {
            lua_pushinteger(L, static_cast<lua_Integer>(snap.members[m]));
            lua_seti(L, -2, m + 1);
        }
        lua_setfield(L, -2, "members");

        lua_seti(L, -2, ++n);
    }
    return 1;
}

// --- World namespace -------------------------------------------------------

template <typename T>
int CollectArray(lua_State* L, DynamicVectorClass<T*>& array) {
    lua_createtable(L, static_cast<int>(array.Count), 0);
    int n = 0;
    for (int i = 0; i < array.Count; ++i) {
        T* pItem = array.GetItem(i);
        if (!pItem)
            continue;
        PushTechno(L, pItem);
        lua_seti(L, -2, ++n);
    }
    return 1;
}

// World.GetBuildings() -> table of techno objects
int World_GetBuildings(lua_State* L) {
    return CollectArray(L, BuildingClass::Array);
}

// World.GetUnits() -> table of all mobile technos (vehicles + infantry +
// aircraft), i.e. every entry of TechnoClass::Array that is not a building.
int World_GetUnits(lua_State* L) {
    lua_createtable(L, static_cast<int>(TechnoClass::Array.Count), 0);
    int n = 0;
    for (int i = 0; i < TechnoClass::Array.Count; ++i) {
        auto* pItem = TechnoClass::Array.GetItem(i);
        if (!pItem || pItem->WhatAmI() == AbstractType::Building)
            continue;
        PushTechno(L, pItem);
        lua_seti(L, -2, ++n);
    }
    return 1;
}

// World.GetAircraft() -> table of all aircraft (from AircraftClass::Array)
int World_GetAircraft(lua_State* L) {
    lua_createtable(L, static_cast<int>(AircraftClass::Array.Count), 0);
    int n = 0;
    for (int i = 0; i < AircraftClass::Array.Count; ++i) {
        auto* pItem = AircraftClass::Array.GetItem(i);
        if (!pItem)
            continue;
        PushTechno(L, pItem);
        lua_seti(L, -2, ++n);
    }
    return 1;
}

// World.GetAllUnits() -> table of EVERY techno in TechnoClass::Array
// (buildings, vehicles, infantry, aircraft). Never tied to coordinates,
// so it works on huge maps and reloaded saves.
int World_GetAllUnits(lua_State* L) {
    lua_createtable(L, static_cast<int>(TechnoClass::Array.Count), 0);
    int n = 0;
    for (int i = 0; i < TechnoClass::Array.Count; ++i) {
        TechnoClass* pItem = TechnoClass::Array.GetItem(i);
        if (!pItem || !ValidateTechno(pItem))
            continue;
        PushTechno(L, pItem);
        lua_seti(L, -2, ++n);
    }
    return 1;
}

// World.GetSelectedUnits() -> table of TechnoClass (только боевые юниты).
// Читает текущее выделение движка (ObjectClass::CurrentObjects = список
// выбранных объектов). Пустая таблица, если ничего не выделено. Здания и
// пехоту пропускаем — возвращаем только UnitClass.
int World_GetSelectedUnits(lua_State* L) {
    lua_createtable(L, ObjectClass::CurrentObjects.Count, 0);
    int n = 0;
    for (int i = 0; i < ObjectClass::CurrentObjects.Count; ++i) {
        ObjectClass* pObj = ObjectClass::CurrentObjects.GetItem(i);
        if (!pObj)
            continue;
        __try {
            AbstractType what = pObj->WhatAmI();
            if (what != AbstractType::Unit)
                continue;
            auto* pTechno = static_cast<TechnoClass*>(pObj);
            if (pTechno->Health <= 0)
                continue;
            PushTechno(L, pTechno);
            lua_seti(L, -2, ++n);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            continue;
        }
    }
    return 1;
}

// World.GetSelectedTechnos() -> table of TechnoClass (Unit + Infantry).
// Читает текущее выделение движка (ObjectClass::CurrentObjects). В отличие от
// World.GetSelectedUnits (который отсеивал пехоту) возвращает ВСЕ мобильные
// техно — юниты И пехоту, — чтобы мод синхронизации строя учитывал и
// тихоходных солдат. Здания пропускаем: двигаться они не могут.
int World_GetSelectedTechnos(lua_State* L) {
    lua_createtable(L, ObjectClass::CurrentObjects.Count, 0);
    int n = 0;
    for (int i = 0; i < ObjectClass::CurrentObjects.Count; ++i) {
        ObjectClass* pObj = ObjectClass::CurrentObjects.GetItem(i);
        if (!pObj)
            continue;
        __try {
            AbstractType what = pObj->WhatAmI();
            if (what != AbstractType::Unit && what != AbstractType::Infantry)
                continue;
            auto* pTechno = static_cast<TechnoClass*>(pObj);
            if (pTechno->Health <= 0)
                continue;
            PushTechno(L, pTechno);
            lua_seti(L, -2, ++n);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            continue;
        }
    }
    return 1;
}

// Предыдущее состояние клавиш для edge-детекта (Input.WasKeyPressed).
bool g_keyPrevState[256] = { false };

// Input.WasKeyPressed(vk) -> bool
// Возвращает true ОДИН раз на переход "не нажата -> нажата" (edge-triggered),
// затем false, пока клавиша удерживается. SEH-защищённый опрос GetAsyncKeyState.
int Input_WasKeyPressed(lua_State* L) {
    int vk = static_cast<int>(luaL_checkinteger(L, 1));
    if (vk < 0 || vk > 255) {
        lua_pushboolean(L, 0);
        return 1;
    }
    bool pressed = false;
    __try {
        pressed = (GetAsyncKeyState(vk) & 0x8000) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        pressed = false;
    }
    bool edge = pressed && !g_keyPrevState[vk];
    g_keyPrevState[vk] = pressed;
    lua_pushboolean(L, edge ? 1 : 0);
    return 1;
}

} // anonymous namespace

// Checks whether the pointer is still present in the engine's active object
// arrays. Only compares addresses - never dereferences ptr.



void ClearKeyPrevState() {
    for (int i = 0; i < 256; ++i)
        g_keyPrevState[i] = false;
}

void PushTechno(lua_State* L, void* pTechno) {
    auto* ud = static_cast<void**>(lua_newuserdatauv(L, sizeof(void*), 0));
    *ud = pTechno;
    luaL_getmetatable(L, kMetaName);
    lua_setmetatable(L, -2);
}

// --- M16 Gate 1: one-shot HVA turret frame-count scan -----------------------

// Logs TypeID -> TurretVoxel.HVA->FrameCount for every UnitTypeClass, plus the
// static Type->FireAngle for context. Purpose: close the M16 UNKNOWN "how many
// orientation matrices do stock turret HVAs actually have" with repository
// evidence instead of assumptions. Runs once per session on the first logic
// frame (rules/voxels are loaded by then; they are NOT loaded at DLL bootstrap).
// SEH-guarded per item; a broken entry skips itself.
void LogTurretHvaFrameCounts() {
    LUA_LOG_INFO("[M16] HVA scan begin: {} UnitTypeClass entries",
                 UnitTypeClass::Array.Count);

    int voxel = 0;
    int multi = 0;

    for (int i = 0; i < UnitTypeClass::Array.Count; ++i) {
        UnitTypeClass* pType = nullptr;
        const char* id = nullptr;
        int frameCount = 0;
        int fireAngle = 0;
        bool hasVoxelTurret = false;

        __try {
            pType = UnitTypeClass::Array.GetItem(i);
            if (!pType) continue;
            id = pType->get_ID();
            fireAngle = pType->FireAngle;

            if (pType->TurretVoxel.VXL && pType->TurretVoxel.HVA) {
                hasVoxelTurret = true;
                frameCount = pType->TurretVoxel.HVA->FrameCount;
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            LUA_LOG_WARN("[M16] HVA scan: SEH on entry {}", i);
            continue;
        }

        if (!hasVoxelTurret)
            continue;

        ++voxel;

        if (frameCount > 1)
            ++multi;

        LUA_LOG_INFO("[M16] HVA {} id={} frames={} fireAngle={}",
                     i, id ? id : "?", frameCount, fireAngle);
    }

    LUA_LOG_INFO("[M16] HVA scan end: {} voxel-turret unit types, {} multi-frame",
                 voxel, multi);
    LUA_LOG_INFO("[M16] (unit types without a voxel turret are not listed)");
}


// (Phase-2 spike block removed 2026-09-24 per its REMOVE-ME checklist;
// production House_SmartAILose bridge lives in bindings_house.cpp.)













void RegisterTechnoBindings(lua_State* L) {
    // Userdata metatable
    luaL_newmetatable(L, kMetaName);

    lua_newtable(L);
    luaL_setfuncs(L, kTechnoMethods, 0);
    lua_setfield(L, -2, "__index");

    lua_pop(L, 1); // pop metatable

    // Global "World" namespace
    lua_newtable(L);
    lua_pushcfunction(L, World_GetBuildings);
    lua_setfield(L, -2, "GetBuildings");
    lua_pushcfunction(L, World_GetUnits);
    lua_setfield(L, -2, "GetUnits");
    lua_pushcfunction(L, World_GetAircraft);
    lua_setfield(L, -2, "GetAircraft");
    lua_pushcfunction(L, World_GetAllUnits);
    lua_setfield(L, -2, "GetAllUnits");
    lua_pushcfunction(L, game_GetWaypoint);
    lua_setfield(L, -2, "GetWaypoint");
    lua_pushcfunction(L, game_GetUnitsInRadius);
    lua_setfield(L, -2, "GetUnitsInRadius");
    lua_pushcfunction(L, World_GetSelectedUnits);
    lua_setfield(L, -2, "GetSelectedUnits");
    lua_pushcfunction(L, World_GetSelectedTechnos);
    lua_setfield(L, -2, "GetSelectedTechnos");
    lua_pushcfunction(L, World_GetAITeams);
    lua_setfield(L, -2, "GetAITeams");
    lua_setglobal(L, "World");

    // Global "Input" namespace
    lua_newtable(L);
    lua_pushcfunction(L, Input_WasKeyPressed);
    lua_setfield(L, -2, "WasKeyPressed");
    lua_setglobal(L, "Input");

}

} // namespace LuaAPI
