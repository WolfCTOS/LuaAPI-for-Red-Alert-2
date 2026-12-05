#include "harvester_return.h"

// YRpp uses an unqualified 'byte' type but does not define it itself.
using byte = unsigned char;

#include <YRPP.h>

#include <MinHook.h>

#include <LuaAPI/logger.hpp>

#include <unordered_map>

namespace LuaAPI {
namespace HarvesterReturn {

namespace {

constexpr uintptr_t kMissionHarvestAddr = 0x73E5E0;
// sub esp,54; push ebx; push ebp; mov ebp,ecx; push esi; push edi
static const uint8_t kMissionHarvestSig[8] = {
    0x83, 0xEC, 0x54, 0x53, 0x55, 0x8B, 0xE9, 0x56
};

// How long a force command stays active without refresh (frames). Mod retries
// about every 60 frames while enforcing, so this keeps enforcement alive across
// gaps but lets it expire when the mod stops commanding (e.g. under attack).
constexpr unsigned int kForceTtlFrames = 300;

// When already near the forced field, stop overriding Destination so the
// harvester can perform normal ore collection/unload cycles; keep ArchiveTarget
// to remember the field. When far away, force travel toward the field.
constexpr int kWorkRadius = 10;

struct ForceTarget {
    short x = 0;
    short y = 0;
    unsigned int lastFrame = 0;
};

std::unordered_map<unsigned int, ForceTarget> g_forced;

using MissionHarvestFn = int(__fastcall*)(UnitClass* pThis, void* edx);
MissionHarvestFn g_originalMissionHarvest = nullptr;

bool SigMatches(uintptr_t addr, const uint8_t* sig, size_t len) {
    bool ok = false;
    __try {
        const uint8_t* p = reinterpret_cast<const uint8_t*>(addr);
        ok = true;
        for (size_t i = 0; i < len; ++i) {
            if (p[i] != sig[i]) { ok = false; break; }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    return ok;
}

bool IsEntryActive(const ForceTarget& t, unsigned int frame) {
    if (frame < t.lastFrame) return true; // frame counter reset/wrap edge case
    return (frame - t.lastFrame) <= kForceTtlFrames;
}

UnitClass* FindUnitByIdSafe(unsigned int unitId) {
    UnitClass* found = nullptr;
    __try {
        for (int i = 0; i < UnitClass::Array.Count; ++i) {
            UnitClass* pObj = UnitClass::Array.GetItem(i);
            if (pObj && pObj->UniqueID == unitId) { found = pObj; break; }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        found = nullptr;
    }
    return found;
}

bool IsValidHarvesterSafe(UnitClass* pUnit) {
    bool ok = false;
    __try {
        if (!pUnit) return false;
        if (pUnit->WhatAmI() != AbstractType::Unit) return false;
        if (!pUnit->IsAlive || pUnit->Health <= 0 || pUnit->InLimbo) return false;
        auto* pType = pUnit->Type;
        if (!pType) return false;
        ok = pType->Harvester || pType->Weeder;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    return ok;
}

void ApplyForceToUnit(UnitClass* pUnit, short x, short y) {
    if (!pUnit) return;
    __try {
        // Do not fight refinery unload/dock flow; mod should stop refreshing, but
        // be defensive if enforcement is still active.
        Mission mission = pUnit->CurrentMission;
        if (mission == Mission::Enter || mission == Mission::Unload) {
            return;
        }

        CellStruct cell{ x, y };
        CellClass* pCell = MapClass::Instance.TryGetCellAt(cell);
        if (!pCell) return;

        CellStruct cur = pUnit->GetMapCoords();
        int dx = static_cast<int>(cur.X) - static_cast<int>(cell.X);
        int dy = static_cast<int>(cur.Y) - static_cast<int>(cell.Y);
        int d2 = dx * dx + dy * dy;

        // Always keep the harvester's remembered ore field on the forced area.
        pUnit->SetArchiveTarget(pCell);

        // Only force movement destination while far away. Once in the area, let
        // Mission_Harvest choose actual ore tiles / collect / head to refinery.
        if (d2 > kWorkRadius * kWorkRadius) {
            pUnit->Destination = pCell;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        // swallow: best-effort enforcement
    }
}

ForceTarget* LookupActive(unsigned int unitId, unsigned int frame) {
    auto it = g_forced.find(unitId);
    if (it == g_forced.end()) return nullptr;
    if (!IsEntryActive(it->second, frame)) {
        g_forced.erase(it);
        return nullptr;
    }
    return &it->second;
}

int __fastcall Hooked_MissionHarvest(UnitClass* pThis, void* edx) {
    ForceTarget* ft = nullptr;
    unsigned int id = 0;
    unsigned int frame = 0;

    __try { frame = Unsorted::CurrentFrame; } __except (EXCEPTION_EXECUTE_HANDLER) { frame = 0; }
    __try { if (pThis) id = pThis->UniqueID; } __except (EXCEPTION_EXECUTE_HANDLER) { id = 0; }

    if (id != 0) {
        ft = LookupActive(id, frame);
        if (ft && IsValidHarvesterSafe(pThis)) {
            ApplyForceToUnit(pThis, ft->x, ft->y);
        } else {
            ft = nullptr;
        }
    }

    int ret = 0;
    if (g_originalMissionHarvest) {
        ret = g_originalMissionHarvest(pThis, edx);
    }

    if (id != 0) {
        // Re-lookup in case state changed; re-assert appropriately after engine logic.
        ft = LookupActive(id, frame);
        if (ft && IsValidHarvesterSafe(pThis)) {
            ApplyForceToUnit(pThis, ft->x, ft->y);
        }
    }

    return ret;
}

} // namespace

bool Install() {
    if (!SigMatches(kMissionHarvestAddr, kMissionHarvestSig, sizeof(kMissionHarvestSig))) {
        LUA_LOG_WARN("[HarvesterReturn] Mission_Harvest signature mismatch at 0x{:X}, hook NOT installed", kMissionHarvestAddr);
        return false;
    }

    DWORD oldProtect = 0;
    if (!VirtualProtect(reinterpret_cast<LPVOID>(kMissionHarvestAddr), 64,
                        PAGE_EXECUTE_READWRITE, &oldProtect)) {
        LUA_LOG_WARN("[HarvesterReturn] VirtualProtect(Mission_Harvest 0x{:X}) failed (error {})",
                     kMissionHarvestAddr, GetLastError());
    }

    MH_STATUS st = MH_CreateHook(
        reinterpret_cast<LPVOID>(kMissionHarvestAddr),
        reinterpret_cast<LPVOID>(&Hooked_MissionHarvest),
        reinterpret_cast<LPVOID*>(&g_originalMissionHarvest));
    LUA_LOG_INFO("[HarvesterReturn] MH_CreateHook(Mission_Harvest @ 0x{:X}) -> {} ({})",
                 kMissionHarvestAddr, MH_StatusToString(st), static_cast<int>(st));

    if (st != MH_OK) {
        LUA_LOG_WARN("[HarvesterReturn] Mission_Harvest hook NOT installed (degraded)");
        return false;
    }

    st = MH_EnableHook(reinterpret_cast<LPVOID>(kMissionHarvestAddr));
    LUA_LOG_INFO("[HarvesterReturn] MH_EnableHook(Mission_Harvest) -> {} ({})",
                 MH_StatusToString(st), static_cast<int>(st));
    if (st != MH_OK) {
        LUA_LOG_WARN("[HarvesterReturn] Mission_Harvest hook could not be enabled (degraded)");
        return false;
    }

    LUA_LOG_INFO("[HarvesterReturn] Mission_Harvest hook installed (forced return enforcement active)");
    return true;
}

void SetForce(unsigned int unitId, int cellX, int cellY, unsigned int frame) {
    if (unitId == 0) return;
    ForceTarget t;
    t.x = static_cast<short>(cellX);
    t.y = static_cast<short>(cellY);
    t.lastFrame = frame;
    g_forced[unitId] = t;
}

void Clear(unsigned int unitId) {
    g_forced.erase(unitId);
}

void ClearAll() {
    g_forced.clear();
}

void EnforceFrame(unsigned int frame) {
    if (g_forced.empty()) return;
    // Iterate over a snapshot of ids to allow erase.
    // (small map; copy keys is cheap enough per frame)
    // But to avoid allocation churn, do in-place erase of expired and enforce active.
    for (auto it = g_forced.begin(); it != g_forced.end(); ) {
        if (!IsEntryActive(it->second, frame)) {
            it = g_forced.erase(it);
            continue;
        }
        UnitClass* pUnit = FindUnitByIdSafe(it->first);
        if (!pUnit) { ++it; continue; } // keep entry briefly; unit may be transiently unresolvable
        if (!IsValidHarvesterSafe(pUnit)) { it = g_forced.erase(it); continue; }
        ApplyForceToUnit(pUnit, it->second.x, it->second.y);
        ++it;
    }
}

} // namespace HarvesterReturn
} // namespace LuaAPI
