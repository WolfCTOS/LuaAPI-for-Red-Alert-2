#pragma once

// SmartAI construction control (LuaAPI-internal, not part of the public
// API.md surface yet).
//
// Takes the vanilla AI's base-construction *decision* away from a house
// (HouseClass::AI_BaseConstructionUpdate is skipped while control is
// active) while leaving the engine's factory progress and building
// placement untouched. The mod decides WHAT to build; the engine still
// builds and places it the way it does for any AI house.
//
// Control is time-limited: it expires unless refreshed, so a broken or
// unloaded mod can never permanently brick an AI house.

class HouseClass;
class BuildingTypeClass;
class TechnoTypeClass;
class UnitTypeClass;
class InfantryTypeClass;
class AircraftTypeClass;

namespace LuaAPI {
namespace ConstructionControl {

struct Progress {
    bool ok;
    bool busy;
    bool done;
    bool suspended;
    int  progress;
    int  buildTime;
    const char* typeId;
};

// Installs the MinHook detour. Degraded (vanilla everywhere) on failure.
bool Install();

// Enable/disable construction control for a house. Returns the previous
// state. Control auto-expires after kControlTtlFrames without a refresh.
bool SetControl(HouseClass* pHouse, bool enabled);
bool IsControlled(HouseClass* pHouse);

// Queue one building through the house's primary factory. The engine
// performs prerequisite validation itself (HouseClass::CanBuild).
bool QueueBuilding(HouseClass* pHouse, BuildingTypeClass* pType);

// Drop the current building production (queued + in production).
bool CancelBuilding(HouseClass* pHouse);

// Queue one unit through the engine's Begin_Production path. The engine
// assigns a factory, validates prerequisites, and handles production +
// exit automatically.
bool QueueUnit(HouseClass* pHouse, TechnoTypeClass* pType);

// Queue one infantry through Begin_Production.
bool QueueInfantry(HouseClass* pHouse, TechnoTypeClass* pType);

// Queue one aircraft through Begin_Production.
bool QueueAircraft(HouseClass* pHouse, TechnoTypeClass* pType);

// Drop the current unit/vehicle production (queued + in production).
bool CancelUnitProduction(HouseClass* pHouse);

// Drop the current infantry production.
bool CancelInfantryProduction(HouseClass* pHouse);

// Drop the current aircraft production.
bool CancelAircraftProduction(HouseClass* pHouse);

// HouseClass::CanBuild result == Buildable.
bool CanBuild(HouseClass* pHouse, TechnoTypeClass* pType);
bool CanBuildUnit(HouseClass* pHouse, TechnoTypeClass* pType);
bool CanBuildInfantry(HouseClass* pHouse, TechnoTypeClass* pType);
bool CanBuildAircraft(HouseClass* pHouse, TechnoTypeClass* pType);

// Current building-factory state (defense factory fallback included).
Progress GetProgress(HouseClass* pHouse);

// Current unit/vehicle factory state.
Progress GetUnitProgress(HouseClass* pHouse);

// Current infantry factory state.
Progress GetInfantryProgress(HouseClass* pHouse);

// Current aircraft factory state.
Progress GetAircraftProgress(HouseClass* pHouse);

// Per-session cleanup (called from ResetSession).
void ClearAll();

} // namespace ConstructionControl
} // namespace LuaAPI
