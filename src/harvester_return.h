#pragma once

namespace LuaAPI {
namespace HarvesterReturn {

// Installs a best-effort hook on UnitClass::Mission_Harvest to keep a
// harvester returning to a forced ore-field cell (ArchiveTarget/destination)
// when requested via ForceHarvestAt. Degraded/no-op if hook install fails.
bool Install();

// Register (or refresh) a forced harvest return target for a unit (by engine
// UniqueID). Enforced for a limited number of frames unless refreshed.
void SetForce(unsigned int unitId, int cellX, int cellY, unsigned int frame);

// Clear forced return for one unit or all units.
void Clear(unsigned int unitId);
void ClearAll();

// Per-frame enforcement, called from the main game loop (game thread).
void EnforceFrame(unsigned int frame);

} // namespace HarvesterReturn
} // namespace LuaAPI
