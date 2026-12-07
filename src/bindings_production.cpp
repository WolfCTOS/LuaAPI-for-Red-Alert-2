#include <LuaAPI/bindings_production.hpp>
#include <LuaAPI/logger.hpp>

#include "construction_control.h"

extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

using byte = unsigned char;

#include <YRPP.h>

namespace LuaAPI {

namespace {

constexpr const char* kHouseMetaName = "LuaAPI.House";

HouseClass* CheckHouse(lua_State* L, int idx)
{
    void* ud = luaL_checkudata(L, idx, kHouseMetaName);

    auto* pHouse = *static_cast<HouseClass**>(ud);

    if (!pHouse) {
        luaL_error(L, "house object is no longer valid");
        return nullptr;
    }

    return pHouse;
}

// AI.QueueUnit(house, "DRED") -> boolean
int AI_QueueUnit(lua_State* L)
{
    HouseClass* pHouse = CheckHouse(L, 1);
    const char* typeName = luaL_checkstring(L, 2);

    if (!pHouse) {
        lua_pushboolean(L, 0);
        return 1;
    }

    TechnoTypeClass* pType = TechnoTypeClass::Find(typeName);

    if (!pType) {
        return luaL_error(
            L,
            "AI.QueueUnit: unknown techno type '%s'",
            typeName
        );
    }

    bool produced = false;

    for (auto* pFactory : FactoryClass::Array) {

        if (!pFactory)
            continue;

        if (pFactory->Owner != pHouse)
            continue;

        if (pFactory->DemandProduction(pType, pHouse, true)) {
            produced = true;
            break;
        }
    }

    LUA_LOG_INFO(
        "[Production] House={} request={} result={}",
        pHouse->get_ID(),
        typeName,
        produced ? "accepted" : "rejected"
    );

    lua_pushboolean(L, produced ? 1 : 0);
    return 1;
}


// AI.CountUnit(house, "DRED") -> integer
int AI_CountUnit(lua_State* L)
{
    HouseClass* pHouse = CheckHouse(L, 1);
    const char* typeName = luaL_checkstring(L, 2);

    if (!pHouse) {
        lua_pushinteger(L, 0);
        return 1;
    }

    TechnoTypeClass* pType = TechnoTypeClass::Find(typeName);

    if (!pType) {
        return luaL_error(
            L,
            "AI.CountUnit: unknown techno type '%s'",
            typeName
        );
    }

    int count = 0;

    for (auto* pFactory : FactoryClass::Array) {

        if (!pFactory)
            continue;

        if (pFactory->Owner != pHouse)
            continue;

        count += pFactory->CountTotal(pType);
    }

    lua_pushinteger(L, count);
    return 1;
}

// AI.SetConstructionControl(house, enabled) -> previous boolean
// Gives SmartAI ownership of a house's base-construction decisions: the
// vanilla AI_BaseConstructionUpdate is skipped while control is refreshed.
// The engine still progresses factories and places finished buildings.
int AI_SetConstructionControl(lua_State* L)
{
    HouseClass* pHouse = CheckHouse(L, 1);
    const bool enabled = lua_toboolean(L, 2) != 0;

    const bool previous = LuaAPI::ConstructionControl::SetControl(pHouse, enabled);

    lua_pushboolean(L, previous ? 1 : 0);
    return 1;
}

// AI.IsConstructionControlled(house) -> boolean
int AI_IsConstructionControlled(lua_State* L)
{
    HouseClass* pHouse = CheckHouse(L, 1);

    lua_pushboolean(L, LuaAPI::ConstructionControl::IsControlled(pHouse) ? 1 : 0);
    return 1;
}

// AI.GetBuildableBuildings(house) -> table of type IDs
// Engine prerequisite check (HouseClass::CanBuild) over every building type.
int AI_GetBuildableBuildings(lua_State* L)
{
    HouseClass* pHouse = CheckHouse(L, 1);

    lua_newtable(L);
    int n = 0;

    for (auto* pType : TechnoTypeClass::Array) {
        if (!pType) continue;
        if (pType->WhatAmI() != AbstractType::BuildingType) continue;
        // Construction yards come from MCV deployment, not factory
        // production: never offer them as a buildable prerequisite.
        if (static_cast<BuildingTypeClass*>(pType)->ConstructionYard) continue;
        if (!LuaAPI::ConstructionControl::CanBuild(pHouse, pType)) continue;

        const char* id = pType->get_ID();
        if (!id) continue;

        lua_pushstring(L, id);
        lua_rawseti(L, -2, ++n);
    }

    return 1;
}

// AI.QueueBuilding(house, typeId) -> boolean
int AI_QueueBuilding(lua_State* L)
{
    HouseClass* pHouse = CheckHouse(L, 1);
    const char* typeName = luaL_checkstring(L, 2);

    TechnoTypeClass* pType = TechnoTypeClass::Find(typeName);
    bool queued = false;

    if (pType && pType->WhatAmI() == AbstractType::BuildingType) {
        queued = LuaAPI::ConstructionControl::QueueBuilding(
            pHouse, static_cast<BuildingTypeClass*>(pType));
    }

    lua_pushboolean(L, queued ? 1 : 0);
    return 1;
}

// AI.CancelBuilding(house) -> boolean
int AI_CancelBuilding(lua_State* L)
{
    HouseClass* pHouse = CheckHouse(L, 1);

    lua_pushboolean(L, LuaAPI::ConstructionControl::CancelBuilding(pHouse) ? 1 : 0);
    return 1;
}

// AI.GetConstructionProgress(house) -> table
// { ok, busy, done, suspended, progress, buildTime, type }
int AI_GetConstructionProgress(lua_State* L)
{
    HouseClass* pHouse = CheckHouse(L, 1);
    const LuaAPI::ConstructionControl::Progress p =
        LuaAPI::ConstructionControl::GetProgress(pHouse);

    lua_newtable(L);

    lua_pushboolean(L, p.ok ? 1 : 0);
    lua_setfield(L, -2, "ok");
    lua_pushboolean(L, p.busy ? 1 : 0);
    lua_setfield(L, -2, "busy");
    lua_pushboolean(L, p.done ? 1 : 0);
    lua_setfield(L, -2, "done");
    lua_pushboolean(L, p.suspended ? 1 : 0);
    lua_setfield(L, -2, "suspended");
    lua_pushinteger(L, p.progress);
    lua_setfield(L, -2, "progress");
    lua_pushinteger(L, p.buildTime);
    lua_setfield(L, -2, "buildTime");
    lua_pushstring(L, p.typeId ? p.typeId : "");
    lua_setfield(L, -2, "type");

    return 1;
}

// BuildingTypes index -> BuildingTypeClass*.
// Exact path: Fetch_Techno_Type(RTTI_BUILDINGTYPE, id) -> BuildingTypes[id]
// (gamemd 0x48DCD0, decompiled signature: free function, __cdecl).
// Fallback: scan the combined techno-type array by heap id.
BuildingTypeClass* FindBuildingTypeById(int id) {
    BuildingTypeClass* found = nullptr;

    __try {
        // Verified from gamemd.exe at 0x48DCD0: type is in ECX, id in EDX
        // (the function indexes the type array with EDX) -> __fastcall.
        using FetchTechnoTypeFn = TechnoTypeClass* (__fastcall*)(int, int);
        auto fetch = reinterpret_cast<FetchTechnoTypeFn>(0x48DCD0);
        TechnoTypeClass* pType = fetch(7 /* RTTI_BUILDINGTYPE */, id);
        if (pType && pType->WhatAmI() == AbstractType::BuildingType) {
            found = static_cast<BuildingTypeClass*>(pType);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        found = nullptr;
    }

    if (!found) {
        __try {
            for (auto* pType : TechnoTypeClass::Array) {
                if (!pType || pType->WhatAmI() != AbstractType::BuildingType) continue;
                if (pType->GetArrayIndex() == id) {
                    found = static_cast<BuildingTypeClass*>(pType);
                    break;
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            found = nullptr;
        }
    }

    return found;
}

// AI.GetPrerequisiteGroups(house, typeId) -> array of groups
// Each group is an array of type IDs; owning ANY entry of a group satisfies
// that prerequisite. Negative entries (POWER/FACTORY/BARRACKS/RADAR/TECH/
// PROC) resolve through the RulesClass build groups, filtered to what this
// house may own. Empty result = no prerequisites (or an override is owned).
int AI_GetPrerequisiteGroups(lua_State* L)
{
    HouseClass* pHouse = CheckHouse(L, 1);
    const char* typeName = luaL_checkstring(L, 2);

    lua_newtable(L);

    TechnoTypeClass* pType = TechnoTypeClass::Find(typeName);
    if (!pType) return 1;

    // PrerequisiteOverride: owning any listed building satisfies everything.
    for (int i = 0; i < pType->PrerequisiteOverride.Count; ++i) {
        BuildingTypeClass* pReq = FindBuildingTypeById(pType->PrerequisiteOverride.GetItem(i));
        if (pReq && pHouse->CountOwnedNow(pReq) > 0) {
            return 1; // empty table
        }
    }

    int groupIndex = 0;

    for (int i = 0; i < pType->Prerequisite.Count; ++i) {
        const int pre = pType->Prerequisite.GetItem(i);

        lua_newtable(L);
        int n = 0;

        // Do NOT filter alternatives by whether this house may own them:
        // a foreign prerequisite (e.g. NACNST for a British house) must stay
        // visible so the group reads as unsatisfied and blocks the target.
        // What the house can actually build is filtered in
        // GetBuildableBuildings instead.
        auto pushReq = [&](TechnoTypeClass* pReq) {
            if (!pReq) return;
            const char* id = pReq->get_ID();
            if (!id) return;
            lua_pushstring(L, id);
            lua_rawseti(L, -2, ++n);
        };

        if (pre >= 0) {
            pushReq(FindBuildingTypeById(pre));
        } else if (pre >= -6 && pre <= -1) {
            TypeList<BuildingTypeClass*>* pGroup = nullptr;
            TypeList<int>* pIntGroup = nullptr;

            switch (pre) {
                case -1:
                    pGroup = &RulesClass::Instance->BuildPower;
                    pIntGroup = &RulesClass::Instance->PrerequisitePower;
                    break;
                case -2:
                    pGroup = &RulesClass::Instance->BuildWeapons;
                    pIntGroup = &RulesClass::Instance->PrerequisiteFactory;
                    break;
                case -3:
                    pGroup = &RulesClass::Instance->BuildBarracks;
                    pIntGroup = &RulesClass::Instance->PrerequisiteBarracks;
                    break;
                case -4:
                    pGroup = &RulesClass::Instance->BuildRadar;
                    pIntGroup = &RulesClass::Instance->PrerequisiteRadar;
                    break;
                case -5:
                    pGroup = &RulesClass::Instance->BuildTech;
                    pIntGroup = &RulesClass::Instance->PrerequisiteTech;
                    break;
                case -6:
                    pGroup = &RulesClass::Instance->BuildRefinery;
                    pIntGroup = &RulesClass::Instance->PrerequisiteProc;
                    break;
                default:
                    break;
            }

            if (pGroup) {
                for (int k = 0; k < pGroup->Count; ++k) {
                    pushReq(pGroup->GetItem(k));
                }
            }
            if (n == 0 && pIntGroup) {
                for (int k = 0; k < pIntGroup->Count; ++k) {
                    pushReq(FindBuildingTypeById(pIntGroup->GetItem(k)));
                }
            }
        }

        if (n > 0) {
            lua_rawseti(L, -2, ++groupIndex);
        } else {
            lua_pop(L, 1);
        }
    }

    return 1;
}

// ---- Unit production bindings ----------------------------------------------

// AI.BeginUnitProduction(house, typeId) -> boolean
// Queues a unit through HouseClass::Begin_Production (engine path used by
// FactoryClass::Resume_Queue). The engine assigns a factory, validates
// prerequisites, and handles production + exit automatically.
int AI_BeginUnitProduction(lua_State* L)
{
    HouseClass* pHouse = CheckHouse(L, 1);
    const char* typeName = luaL_checkstring(L, 2);

    TechnoTypeClass* pType = TechnoTypeClass::Find(typeName);
    bool queued = false;

    if (pType && pType->WhatAmI() == AbstractType::UnitType) {
        queued = LuaAPI::ConstructionControl::QueueUnit(
            pHouse, static_cast<UnitTypeClass*>(pType));
    }

    lua_pushboolean(L, queued ? 1 : 0);
    return 1;
}

// AI.BeginInfantryProduction(house, typeId) -> boolean
int AI_BeginInfantryProduction(lua_State* L)
{
    HouseClass* pHouse = CheckHouse(L, 1);
    const char* typeName = luaL_checkstring(L, 2);

    TechnoTypeClass* pType = TechnoTypeClass::Find(typeName);
    bool queued = false;

    if (pType && pType->WhatAmI() == AbstractType::InfantryType) {
        queued = LuaAPI::ConstructionControl::QueueInfantry(
            pHouse, static_cast<InfantryTypeClass*>(pType));
    }

    lua_pushboolean(L, queued ? 1 : 0);
    return 1;
}

// AI.BeginAircraftProduction(house, typeId) -> boolean
int AI_BeginAircraftProduction(lua_State* L)
{
    HouseClass* pHouse = CheckHouse(L, 1);
    const char* typeName = luaL_checkstring(L, 2);

    TechnoTypeClass* pType = TechnoTypeClass::Find(typeName);
    bool queued = false;

    if (pType && pType->WhatAmI() == AbstractType::AircraftType) {
        queued = LuaAPI::ConstructionControl::QueueAircraft(
            pHouse, static_cast<AircraftTypeClass*>(pType));
    }

    lua_pushboolean(L, queued ? 1 : 0);
    return 1;
}

// AI.CancelUnitProduction(house) -> boolean
int AI_CancelUnitProduction(lua_State* L)
{
    HouseClass* pHouse = CheckHouse(L, 1);
    lua_pushboolean(L, LuaAPI::ConstructionControl::CancelUnitProduction(pHouse) ? 1 : 0);
    return 1;
}

// AI.CancelInfantryProduction(house) -> boolean
int AI_CancelInfantryProduction(lua_State* L)
{
    HouseClass* pHouse = CheckHouse(L, 1);
    lua_pushboolean(L, LuaAPI::ConstructionControl::CancelInfantryProduction(pHouse) ? 1 : 0);
    return 1;
}

// AI.CancelAircraftProduction(house) -> boolean
int AI_CancelAircraftProduction(lua_State* L)
{
    HouseClass* pHouse = CheckHouse(L, 1);
    lua_pushboolean(L, LuaAPI::ConstructionControl::CancelAircraftProduction(pHouse) ? 1 : 0);
    return 1;
}

// AI.GetBuildableUnits(house) -> table of type IDs
int AI_GetBuildableUnits(lua_State* L)
{
    HouseClass* pHouse = CheckHouse(L, 1);

    lua_newtable(L);
    int n = 0;

    for (auto* pType : TechnoTypeClass::Array) {
        if (!pType) continue;
        if (pType->WhatAmI() != AbstractType::UnitType) continue;
        if (!LuaAPI::ConstructionControl::CanBuildUnit(pHouse, pType)) continue;

        const char* id = pType->get_ID();
        if (!id) continue;

        lua_pushstring(L, id);
        lua_rawseti(L, -2, ++n);
    }

    return 1;
}

// AI.GetBuildableInfantry(house) -> table of type IDs
int AI_GetBuildableInfantry(lua_State* L)
{
    HouseClass* pHouse = CheckHouse(L, 1);

    lua_newtable(L);
    int n = 0;

    for (auto* pType : TechnoTypeClass::Array) {
        if (!pType) continue;
        if (pType->WhatAmI() != AbstractType::InfantryType) continue;
        if (!LuaAPI::ConstructionControl::CanBuildInfantry(pHouse, pType)) continue;

        const char* id = pType->get_ID();
        if (!id) continue;

        lua_pushstring(L, id);
        lua_rawseti(L, -2, ++n);
    }

    return 1;
}

// AI.GetBuildableAircraft(house) -> table of type IDs
int AI_GetBuildableAircraft(lua_State* L)
{
    HouseClass* pHouse = CheckHouse(L, 1);

    lua_newtable(L);
    int n = 0;

    for (auto* pType : TechnoTypeClass::Array) {
        if (!pType) continue;
        if (pType->WhatAmI() != AbstractType::AircraftType) continue;
        if (!LuaAPI::ConstructionControl::CanBuildAircraft(pHouse, pType)) continue;

        const char* id = pType->get_ID();
        if (!id) continue;

        lua_pushstring(L, id);
        lua_rawseti(L, -2, ++n);
    }

    return 1;
}

// AI.GetUnitConstructionProgress(house) -> table
// { ok, busy, done, suspended, progress, buildTime, type }
int AI_GetUnitConstructionProgress(lua_State* L)
{
    HouseClass* pHouse = CheckHouse(L, 1);
    const LuaAPI::ConstructionControl::Progress p =
        LuaAPI::ConstructionControl::GetUnitProgress(pHouse);

    lua_newtable(L);
    lua_pushboolean(L, p.ok ? 1 : 0); lua_setfield(L, -2, "ok");
    lua_pushboolean(L, p.busy ? 1 : 0); lua_setfield(L, -2, "busy");
    lua_pushboolean(L, p.done ? 1 : 0); lua_setfield(L, -2, "done");
    lua_pushboolean(L, p.suspended ? 1 : 0); lua_setfield(L, -2, "suspended");
    lua_pushinteger(L, p.progress); lua_setfield(L, -2, "progress");
    lua_pushinteger(L, p.buildTime); lua_setfield(L, -2, "buildTime");
    lua_pushstring(L, p.typeId ? p.typeId : ""); lua_setfield(L, -2, "type");
    return 1;
}

// AI.GetInfantryConstructionProgress(house) -> table
int AI_GetInfantryConstructionProgress(lua_State* L)
{
    HouseClass* pHouse = CheckHouse(L, 1);
    const LuaAPI::ConstructionControl::Progress p =
        LuaAPI::ConstructionControl::GetInfantryProgress(pHouse);

    lua_newtable(L);
    lua_pushboolean(L, p.ok ? 1 : 0); lua_setfield(L, -2, "ok");
    lua_pushboolean(L, p.busy ? 1 : 0); lua_setfield(L, -2, "busy");
    lua_pushboolean(L, p.done ? 1 : 0); lua_setfield(L, -2, "done");
    lua_pushboolean(L, p.suspended ? 1 : 0); lua_setfield(L, -2, "suspended");
    lua_pushinteger(L, p.progress); lua_setfield(L, -2, "progress");
    lua_pushinteger(L, p.buildTime); lua_setfield(L, -2, "buildTime");
    lua_pushstring(L, p.typeId ? p.typeId : ""); lua_setfield(L, -2, "type");
    return 1;
}

// AI.GetAircraftConstructionProgress(house) -> table
int AI_GetAircraftConstructionProgress(lua_State* L)
{
    HouseClass* pHouse = CheckHouse(L, 1);
    const LuaAPI::ConstructionControl::Progress p =
        LuaAPI::ConstructionControl::GetAircraftProgress(pHouse);

    lua_newtable(L);
    lua_pushboolean(L, p.ok ? 1 : 0); lua_setfield(L, -2, "ok");
    lua_pushboolean(L, p.busy ? 1 : 0); lua_setfield(L, -2, "busy");
    lua_pushboolean(L, p.done ? 1 : 0); lua_setfield(L, -2, "done");
    lua_pushboolean(L, p.suspended ? 1 : 0); lua_setfield(L, -2, "suspended");
    lua_pushinteger(L, p.progress); lua_setfield(L, -2, "progress");
    lua_pushinteger(L, p.buildTime); lua_setfield(L, -2, "buildTime");
    lua_pushstring(L, p.typeId ? p.typeId : ""); lua_setfield(L, -2, "type");
    return 1;
}

const luaL_Reg kProductionFunctions[] = {
    { "QueueUnit", AI_QueueUnit },
    { "CountUnit", AI_CountUnit },
    { "SetConstructionControl", AI_SetConstructionControl },
    { "IsConstructionControlled", AI_IsConstructionControlled },
    { "GetBuildableBuildings", AI_GetBuildableBuildings },
    { "QueueBuilding", AI_QueueBuilding },
    { "CancelBuilding", AI_CancelBuilding },
    { "GetConstructionProgress", AI_GetConstructionProgress },
    { "GetPrerequisiteGroups", AI_GetPrerequisiteGroups },
    { "BeginUnitProduction", AI_BeginUnitProduction },
    { "BeginInfantryProduction", AI_BeginInfantryProduction },
    { "BeginAircraftProduction", AI_BeginAircraftProduction },
    { "CancelUnitProduction", AI_CancelUnitProduction },
    { "CancelInfantryProduction", AI_CancelInfantryProduction },
    { "CancelAircraftProduction", AI_CancelAircraftProduction },
    { "GetBuildableUnits", AI_GetBuildableUnits },
    { "GetBuildableInfantry", AI_GetBuildableInfantry },
    { "GetBuildableAircraft", AI_GetBuildableAircraft },
    { "GetUnitConstructionProgress", AI_GetUnitConstructionProgress },
    { "GetInfantryConstructionProgress", AI_GetInfantryConstructionProgress },
    { "GetAircraftConstructionProgress", AI_GetAircraftConstructionProgress },
    { nullptr, nullptr }
};

} // anonymous namespace


void RegisterProductionBindings(lua_State* L)
{
    // Get/create global AI table.
    lua_getglobal(L, "AI");

    if (!lua_istable(L, -1)) {

        lua_pop(L, 1);

        lua_newtable(L);
        lua_setglobal(L, "AI");

        lua_getglobal(L, "AI");
    }

    luaL_setfuncs(L, kProductionFunctions, 0);

    lua_pop(L, 1);

    LUA_LOG_INFO("[Production] bindings registered");
}

} // namespace LuaAPI