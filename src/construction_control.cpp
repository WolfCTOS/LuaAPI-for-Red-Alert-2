#include "construction_control.h"

// YRpp uses an unqualified 'byte' type but does not define it itself.
using byte = unsigned char;

#include <YRPP.h>

#include <MinHook.h>

#include <LuaAPI/logger.hpp>

#include <windows.h>

#include <array>
#include <cstdio>
#include <cstring>

namespace LuaAPI {
namespace ConstructionControl {

namespace {

// HouseClass::AI_BaseConstructionUpdate - the vanilla AI's base-building
// decision (what to build next, and placement kick-off). Address from YRpp.
constexpr uintptr_t kAIBaseUpdateAddr = 0x4FE3E0;

// Control expires unless refreshed: a crashed/unloaded mod must never leave
// an AI house unable to build. 300 frames = 10 seconds at 30 FPS.
constexpr unsigned int kControlTtlFrames = 300;

constexpr int kMaxHouses = 32;

std::array<bool, kMaxHouses> g_controlled{};
std::array<bool, kMaxHouses> g_levelLogged{};
std::array<unsigned int, kMaxHouses> g_refreshFrame{};

using AIBaseUpdateFn = int(__fastcall*)(HouseClass*, void*);
AIBaseUpdateFn g_original = nullptr;

// HouseClass::AI_Unit / AI_Infantry / AI_Aircraft - vanilla AI's unit
// production decisions. Skipped while SmartAI controls unit production.
constexpr uintptr_t kAIUnitAddr       = 0x4FEA60;
constexpr uintptr_t kAIInfantryAddr   = 0x4FEEE0;
constexpr uintptr_t kAIAAircraftAddr  = 0x4FF210;

using AIUnitFn = int(__fastcall*)(HouseClass*, void*);
AIUnitFn g_originalAIUnit = nullptr;
AIUnitFn g_originalAIInfantry = nullptr;
AIUnitFn g_originalAIAAircraft = nullptr;

// HouseClass::AI_TryFireSW - vanilla superweapon auto-fire decisions.
// Skipped while SmartAI controls the house; step 4 fires manually via a
// dedicated binding instead. (AISupers grant/charge logic stays enabled:
// it is what makes supers charge at all.)
constexpr uintptr_t kAITryFireSWAddr = 0x5098F0;

using AITryFireSWFn = void(__fastcall*)(HouseClass*, void*);
AITryFireSWFn g_originalTryFireSW = nullptr;

int SafeHouseIndex(HouseClass* pHouse) {
    int idx = -1;
    __try {
        if (pHouse) idx = pHouse->ArrayIndex;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        idx = -1;
    }
    return idx;
}

bool IsControlActive(int idx, unsigned int frame) {
    if (idx < 0 || idx >= kMaxHouses || !g_controlled[idx]) return false;
    const unsigned int start = g_refreshFrame[idx];
    if (frame < start) return false; // frame counter reset -> new match
    return (frame - start) <= kControlTtlFrames;
}

// TeamTypeClass::Suggested_New_Team gates new vanilla trigger teams on
// HouseClass::AITriggersActive. Off while controlled, restored on the
// fail-open path when control expires (see Hooked_AIBaseConstructionUpdate).
void SafeSetTriggersActive(HouseClass* pHouse, bool on) {
    __try {
        pHouse->AITriggersActive = on;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

int __fastcall Hooked_AIBaseConstructionUpdate(HouseClass* pThis, void* edx) {
    const int idx = SafeHouseIndex(pThis);
    unsigned int frame = 0;
    __try {
        frame = Unsorted::CurrentFrame;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        frame = 0;
    }

    if (IsControlActive(idx, frame)) {
        SafeSetTriggersActive(pThis, false);
        return 0; // SmartAI owns construction for this house this tick
    }

    SafeSetTriggersActive(pThis, true);
    return g_original ? g_original(pThis, edx) : 0;
}

// Skip vanilla unit production decisions while SmartAI owns them.
int __fastcall Hooked_AIUnit(HouseClass* pThis, void* edx) {
    const int idx = SafeHouseIndex(pThis);
    unsigned int frame = 0;
    __try {
        frame = Unsorted::CurrentFrame;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        frame = 0;
    }
    if (IsControlActive(idx, frame)) return 0;
    return g_originalAIUnit ? g_originalAIUnit(pThis, edx) : 0;
}

int __fastcall Hooked_AIInfantry(HouseClass* pThis, void* edx) {
    const int idx = SafeHouseIndex(pThis);
    unsigned int frame = 0;
    __try {
        frame = Unsorted::CurrentFrame;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        frame = 0;
    }
    if (IsControlActive(idx, frame)) return 0;
    return g_originalAIInfantry ? g_originalAIInfantry(pThis, edx) : 0;
}

int __fastcall Hooked_AIAAircraft(HouseClass* pThis, void* edx) {
    const int idx = SafeHouseIndex(pThis);
    unsigned int frame = 0;
    __try {
        frame = Unsorted::CurrentFrame;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        frame = 0;
    }
    if (IsControlActive(idx, frame)) return 0;
    return g_originalAIAAircraft ? g_originalAIAAircraft(pThis, edx) : 0;
}

// Skip vanilla superweapon auto-fire while SmartAI owns the house.
void __fastcall Hooked_AI_TryFireSW(HouseClass* pThis, void* edx) {
    const int idx = SafeHouseIndex(pThis);
    unsigned int frame = 0;
    __try {
        frame = Unsorted::CurrentFrame;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        frame = 0;
    }
    if (IsControlActive(idx, frame)) return;
    if (g_originalTryFireSW) g_originalTryFireSW(pThis, edx);
}

bool AddressInMainModule(uintptr_t addr) {
    HMODULE mod = GetModuleHandleA(nullptr);
    if (!mod) return false;
    auto* base = reinterpret_cast<unsigned char*>(mod);
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;
    const uintptr_t start = reinterpret_cast<uintptr_t>(base);
    const uintptr_t end = start + nt->OptionalHeader.SizeOfImage;
    return addr >= start && addr < end;
}

bool ByteReadable(uintptr_t addr, unsigned char& out) {
    bool ok = false;
    __try {
        out = *reinterpret_cast<unsigned char*>(addr);
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    return ok;
}

// Match intent for superweapons from spawn.ini [Settings] Superweapons=...
// The engine session flag (Unsorted::SWAllowed) arrives 0 through the
// rules/packet path even when the launcher asked for superweapons, but
// an explicit OFF in the setup must stay OFF - the director aligns the
// engine flag to the spawn intent instead of forcing it on.
// Returns 1 (on), 0 (off), -1 (unknown: no spawn.ini / no key found).
// Cached per process; reset by ClearAll between matches.
int g_spawnSWIntent = -2;

int ReadSpawnSWIntent() {
    if (g_spawnSWIntent != -2) return g_spawnSWIntent;
    g_spawnSWIntent = -1;

    char path[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameA(nullptr, path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return g_spawnSWIntent;
    char* slash = std::strrchr(path, '\\');
    if (!slash) return g_spawnSWIntent;
    *slash = '\0';
    const std::size_t len = std::strlen(path);
    const char* suffix = "\\spawn.ini";
    const std::size_t suffixLen = std::strlen(suffix);
    if (len + suffixLen + 1 >= MAX_PATH) return g_spawnSWIntent;
    std::memcpy(path + len, suffix, suffixLen + 1);

    FILE* f = nullptr;
    if (fopen_s(&f, path, "r") != 0 || !f) return g_spawnSWIntent;

    char line[256];
    bool inSettings = false;
    while (std::fgets(line, sizeof(line), f)) {
        char* p = line;
        while (*p == ' ' || *p == '\t') ++p;
        if (*p == '[') {
            inSettings = (_strnicmp(p + 1, "Settings]", 9) == 0);
            continue;
        }
        if (!inSettings) continue;
        if (_strnicmp(p, "Superweapons", 12) != 0) continue;
        char* eq = std::strchr(p, '=');
        if (!eq) continue;
        ++eq;
        while (*eq == ' ' || *eq == '\t') ++eq;
        char* e = eq + std::strlen(eq);
        while (e > eq && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ' || e[-1] == '\t')) *--e = '\0';
        if (_stricmp(eq, "yes") == 0 || _stricmp(eq, "true") == 0
            || _stricmp(eq, "1") == 0 || _stricmp(eq, "on") == 0) {
            g_spawnSWIntent = 1;
        } else if (_stricmp(eq, "no") == 0 || _stricmp(eq, "false") == 0
            || _stricmp(eq, "0") == 0 || _stricmp(eq, "off") == 0) {
            g_spawnSWIntent = 0;
        }
        break;
    }
    std::fclose(f);
    return g_spawnSWIntent;
}

} // namespace

bool Install() {
    if (!AddressInMainModule(kAIBaseUpdateAddr)) {
        LUA_LOG_WARN(
            "[ConstructionControl] AI_BaseConstructionUpdate address 0x{:X} is not in the main module; hook NOT installed",
            kAIBaseUpdateAddr);
        return false;
    }

    unsigned char firstByte = 0;
    if (!ByteReadable(kAIBaseUpdateAddr, firstByte) || firstByte == 0xCC || firstByte == 0x00) {
        LUA_LOG_WARN(
            "[ConstructionControl] AI_BaseConstructionUpdate at 0x{:X} looks unreadable/padded (first byte 0x{:02X}); hook NOT installed",
            kAIBaseUpdateAddr, firstByte);
        return false;
    }

    MH_STATUS st = MH_CreateHook(
        reinterpret_cast<LPVOID>(kAIBaseUpdateAddr),
        reinterpret_cast<LPVOID>(&Hooked_AIBaseConstructionUpdate),
        reinterpret_cast<LPVOID*>(&g_original));

    LUA_LOG_INFO(
        "[ConstructionControl] MH_CreateHook(AI_BaseConstructionUpdate @ 0x{:X}) -> {} ({})",
        kAIBaseUpdateAddr, MH_StatusToString(st), static_cast<int>(st));

    if (st != MH_OK) {
        LUA_LOG_WARN("[ConstructionControl] hook NOT installed (degraded: vanilla construction everywhere)");
        return false;
    }

    st = MH_EnableHook(reinterpret_cast<LPVOID>(kAIBaseUpdateAddr));
    if (st != MH_OK) {
        LUA_LOG_WARN(
            "[ConstructionControl] MH_EnableHook failed -> {} ({}); degraded",
            MH_StatusToString(st), static_cast<int>(st));
        return false;
    }

    LUA_LOG_INFO("[ConstructionControl] AI_BaseConstructionUpdate hook installed (SmartAI construction control available)");

    // ---- Hook unit-production decisions ------------------------------------
    for (auto addr : {kAIUnitAddr, kAIInfantryAddr, kAIAAircraftAddr, kAITryFireSWAddr}) {
        if (!AddressInMainModule(addr)) {
            LUA_LOG_WARN(
                "[ConstructionControl] unit-production address 0x{:X} not in main module; hook NOT installed",
                addr);
            continue;
        }
        unsigned char fb = 0;
        if (!ByteReadable(addr, fb) || fb == 0xCC || fb == 0x00) {
            LUA_LOG_WARN(
                "[ConstructionControl] unit-production at 0x{:X} unreadable/padded (first byte 0x{:02X}); hook NOT installed",
                addr, fb);
            continue;
        }
    }

    st = MH_CreateHook(
        reinterpret_cast<LPVOID>(kAIUnitAddr),
        reinterpret_cast<LPVOID>(&Hooked_AIUnit),
        reinterpret_cast<LPVOID*>(&g_originalAIUnit));
    LUA_LOG_INFO(
        "[ConstructionControl] MH_CreateHook(AI_Unit @ 0x{:X}) -> {} ({})",
        kAIUnitAddr, MH_StatusToString(st), static_cast<int>(st));
    if (st == MH_OK) st = MH_EnableHook(reinterpret_cast<LPVOID>(kAIUnitAddr));
    if (st != MH_OK) LUA_LOG_WARN("[ConstructionControl] AI_Unit hook NOT installed");

    st = MH_CreateHook(
        reinterpret_cast<LPVOID>(kAIInfantryAddr),
        reinterpret_cast<LPVOID>(&Hooked_AIInfantry),
        reinterpret_cast<LPVOID*>(&g_originalAIInfantry));
    LUA_LOG_INFO(
        "[ConstructionControl] MH_CreateHook(AI_Infantry @ 0x{:X}) -> {} ({})",
        kAIInfantryAddr, MH_StatusToString(st), static_cast<int>(st));
    if (st == MH_OK) st = MH_EnableHook(reinterpret_cast<LPVOID>(kAIInfantryAddr));
    if (st != MH_OK) LUA_LOG_WARN("[ConstructionControl] AI_Infantry hook NOT installed");

    st = MH_CreateHook(
        reinterpret_cast<LPVOID>(kAIAAircraftAddr),
        reinterpret_cast<LPVOID>(&Hooked_AIAAircraft),
        reinterpret_cast<LPVOID*>(&g_originalAIAAircraft));
    LUA_LOG_INFO(
        "[ConstructionControl] MH_CreateHook(AI_Aircraft @ 0x{:X}) -> {} ({})",
        kAIAAircraftAddr, MH_StatusToString(st), static_cast<int>(st));
    if (st == MH_OK) st = MH_EnableHook(reinterpret_cast<LPVOID>(kAIAAircraftAddr));
    if (st != MH_OK) LUA_LOG_WARN("[ConstructionControl] AI_Aircraft hook NOT installed");

    st = MH_CreateHook(
        reinterpret_cast<LPVOID>(kAITryFireSWAddr),
        reinterpret_cast<LPVOID>(&Hooked_AI_TryFireSW),
        reinterpret_cast<LPVOID*>(&g_originalTryFireSW));
    LUA_LOG_INFO(
        "[ConstructionControl] MH_CreateHook(AI_TryFireSW @ 0x{:X}) -> {} ({})",
        kAITryFireSWAddr, MH_StatusToString(st), static_cast<int>(st));
    if (st == MH_OK) st = MH_EnableHook(reinterpret_cast<LPVOID>(kAITryFireSWAddr));
    if (st != MH_OK) LUA_LOG_WARN("[ConstructionControl] AI_TryFireSW hook NOT installed");

    return true;
}

bool SetControl(HouseClass* pHouse, bool enabled) {
    const int idx = SafeHouseIndex(pHouse);
    if (idx < 0 || idx >= kMaxHouses) return false;

    const bool previous = IsControlActive(idx, Unsorted::CurrentFrame);
    g_controlled[idx] = enabled;
    if (enabled) {
        // HouseClass::CanBuild rejects types whose TechLevel exceeds the
        // house level before any AI shortcut - and in this launch path
        // that level sits below 10 (live log: TL8 Battle Lab buildable,
        // every TL10 superweapon building b=false). A house under
        // director control owns its tech decisions, so raise to max (10).
        int oldLevel = -1;
        __try {
            oldLevel = pHouse->TechLevel;
            if (oldLevel < 10) pHouse->TechLevel = 10;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            oldLevel = -1;
        }
        if (oldLevel >= 0 && oldLevel < 10) {
            LUA_LOG_INFO(
                "[ConstructionControl] TechLevel raised {} -> 10 for house={} (superweapon-tier types need 10)",
                oldLevel, pHouse->ArrayIndex);
        }
        if (!g_levelLogged[idx]) {
            g_levelLogged[idx] = true;
            int sw = -1;
            __try {
                sw = static_cast<int>(Unsorted::SWAllowed);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                sw = -1;
            }
            const int swIntent = ReadSpawnSWIntent();
            LUA_LOG_INFO(
                "[ConstructionControl] house={} TechLevel={} SWAllowed={} SpawnIntent={} (one-time diagnostic)",
                pHouse->ArrayIndex, oldLevel, sw, swIntent);
            // Align the engine session flag with the match intent from
            // spawn.ini: it arrives 0 through the rules/packet path even
            // when the launcher asked for superweapons (live-matched), and
            // CanBuild rejects every SuperWeapon building while it is 0.
            // An explicit OFF in the setup stays OFF - never force on
            // against the player's match setting.
            if (swIntent >= 0 && sw != swIntent) {
                __try {
                    Unsorted::SWAllowed = static_cast<byte>(swIntent);
                } __except (EXCEPTION_EXECUTE_HANDLER) {
                }
                LUA_LOG_INFO(
                    "[ConstructionControl] SWAllowed aligned {} -> {} from spawn.ini intent for house={}",
                    sw, swIntent, pHouse->ArrayIndex);
            }
        }
        // Vanilla aimd trigger teams off while controlled: Suggested_New_Team
        // gates on AITriggersActive. Re-asserted every refresh because the
        // engine flips it true at house start / MCV deploy moments.
        SafeSetTriggersActive(pHouse, false);
        g_refreshFrame[idx] = Unsorted::CurrentFrame;
    }
    return previous;
}

bool IsControlled(HouseClass* pHouse) {
    const int idx = SafeHouseIndex(pHouse);
    return IsControlActive(idx, Unsorted::CurrentFrame);
}

bool QueueBuilding(HouseClass* pHouse, BuildingTypeClass* pType) {
    if (!pHouse || !pType) return false;

    // The engine's own building pipeline is BuildingClass::Factory_AI:
    // it reads HouseClass::ProducingBuildingTypeIndex (BuildStructure),
    // creates the construction-yard factory, produces the object and
    // places it through Exit_Object. The AI_BaseConstructionUpdate hook
    // keeps vanilla from overwriting this index, so all we must do is set
    // it (and make sure the "house started" gate is open).
    bool ok = false;
    __try {
        if (CanBuild(pHouse, pType)) {
            pHouse->Production = true; // IsStarted gate for Factory_AI
            pHouse->ProducingBuildingTypeIndex = pType->GetArrayIndex();
            ok = true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }

    LUA_LOG_INFO(
        "[ConstructionControl] QueueBuilding house={} type={} result={}",
        pHouse->ArrayIndex,
        pType->get_ID() ? pType->get_ID() : "?",
        ok ? "accepted" : "rejected");

    return ok;
}

bool CancelBuilding(HouseClass* pHouse) {
    if (!pHouse) return false;

    bool cancelled = false;
    __try {
        pHouse->ProducingBuildingTypeIndex = -1; // STRUCT_NONE
        for (auto* pBld : pHouse->Buildings) {
            if (pBld && pBld->Factory) {
                cancelled = pBld->Factory->AbandonProduction();
                break;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        cancelled = false;
    }
    return cancelled;
}

bool CanBuild(HouseClass* pHouse, TechnoTypeClass* pType) {
    if (!pHouse || !pType) return false;

    bool buildable = false;
    __try {
        // HouseClass::CanBuild does not check faction ownership (the engine's
        // FirstBuildableFromArray does this separately), so a British house
        // would otherwise "want" NAPOWR. Mirror the engine's ownership checks
        // before asking CanBuild for prerequisites/power/build-limit.
        buildable =
            pHouse->InOwners(pType) &&
            pHouse->InRequiredHouses(pType) &&
            !pHouse->InForbiddenHouses(pType) &&
            pHouse->CanBuild(pType, false, true) == CanBuildResult::Buildable;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        buildable = false;
    }
    return buildable;
}

Progress GetProgress(HouseClass* pHouse) {
    Progress p{};

    if (!pHouse) return p;

    __try {
        FactoryClass* pFactory = nullptr;

        // The construction yard owns its own FactoryClass (BuildingClass::
        // Factory) - that is the one BuildingClass::Factory_AI drives.
        // Primary_ForBuildings is only a fallback (older production paths).
        for (auto* pBld : pHouse->Buildings) {
            if (pBld && pBld->Factory &&
                (pBld->Factory->Object || pBld->Factory->QueuedObjects.Count > 0)) {
                pFactory = pBld->Factory;
                break;
            }
        }
        if (!pFactory) pFactory = pHouse->Primary_ForBuildings;
        if (!pFactory) pFactory = pHouse->Primary_ForDefenses;

        if (pFactory) {
            p.ok = true;
            p.progress = pFactory->GetProgress();
            p.buildTime = pFactory->GetBuildTimeFrames();
            p.done = pFactory->IsDone();
            p.suspended = pFactory->IsSuspended;
            p.busy = (pFactory->Object != nullptr) || (pFactory->QueuedObjects.Count > 0);

            TechnoTypeClass* pType = nullptr;
            if (pFactory->Object) {
                pType = pFactory->Object->GetTechnoType();
            } else if (pFactory->QueuedObjects.Count > 0) {
                pType = pFactory->QueuedObjects[0];
            }
            if (pType) {
                p.typeId = pType->get_ID();
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        p = Progress{};
    }

    return p;
}

void ClearAll() {
    g_controlled.fill(false);
    g_refreshFrame.fill(0);
    g_levelLogged.fill(false);
    g_spawnSWIntent = -2;
}

// ---- Unit production -------------------------------------------------------

// Unit production goes through the engine's own AI pipeline, exactly like
// buildings: BuildingClass::Factory_AI reads HouseClass::Suggest_New_Object
// (Producing*TypeIndex), creates the building-attached factory, produces
// the unit and exits it through Exit_Object. Calling Begin_Production
// directly creates a house-primary factory that no exit path drives -
// live-verified: MTNK/ORCA accepted but never left the factory
// (busy type=MTNK for the rest of the match), while infantry happened
// to exit. Set the index; the AI_* hooks keep vanilla from overwriting it.

bool QueueUnit(HouseClass* pHouse, TechnoTypeClass* pType) {
    if (!pHouse || !pType) return false;
    bool ok = false;
    __try {
        if (CanBuildUnit(pHouse, pType)) {
            pHouse->Production = true; // IsStarted gate for Factory_AI
            pHouse->ProducingUnitTypeIndex = pType->GetArrayIndex();
            ok = true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    LUA_LOG_INFO(
        "[ConstructionControl] QueueUnit house={} type={} result={}",
        pHouse->ArrayIndex,
        pType->get_ID() ? pType->get_ID() : "?",
        ok ? "accepted" : "rejected");
    return ok;
}

bool QueueInfantry(HouseClass* pHouse, TechnoTypeClass* pType) {
    if (!pHouse || !pType) return false;
    bool ok = false;
    __try {
        if (CanBuildInfantry(pHouse, pType)) {
            pHouse->Production = true;
            pHouse->ProducingInfantryTypeIndex = pType->GetArrayIndex();
            ok = true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    LUA_LOG_INFO(
        "[ConstructionControl] QueueInfantry house={} type={} result={}",
        pHouse->ArrayIndex,
        pType->get_ID() ? pType->get_ID() : "?",
        ok ? "accepted" : "rejected");
    return ok;
}

bool QueueAircraft(HouseClass* pHouse, TechnoTypeClass* pType) {
    if (!pHouse || !pType) return false;
    bool ok = false;
    __try {
        if (CanBuildAircraft(pHouse, pType)) {
            pHouse->Production = true;
            pHouse->ProducingAircraftTypeIndex = pType->GetArrayIndex();
            ok = true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    LUA_LOG_INFO(
        "[ConstructionControl] QueueAircraft house={} type={} result={}",
        pHouse->ArrayIndex,
        pType->get_ID() ? pType->get_ID() : "?",
        ok ? "accepted" : "rejected");
    return ok;
}

// Clear the suggestion index and abandon the building-attached factory
// currently producing this category (if any).
bool CancelCategoryProduction(HouseClass* pHouse, int* pIndex, AbstractType expect) {
    bool cancelled = false;
    __try {
        *pIndex = -1; // *_NONE: Suggest_New_Object returns nothing
        for (auto* pBld : pHouse->Buildings) {
            if (!pBld || !pBld->Factory || !pBld->Factory->Object) continue;
            TechnoTypeClass* t = pBld->Factory->Object->GetTechnoType();
            if (t && t->WhatAmI() == expect) {
                cancelled = pBld->Factory->AbandonProduction();
                break;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        cancelled = false;
    }
    return cancelled;
}

bool CancelUnitProduction(HouseClass* pHouse) {
    if (!pHouse) return false;
    return CancelCategoryProduction(pHouse, &pHouse->ProducingUnitTypeIndex, AbstractType::UnitType);
}

bool CancelInfantryProduction(HouseClass* pHouse) {
    if (!pHouse) return false;
    return CancelCategoryProduction(pHouse, &pHouse->ProducingInfantryTypeIndex, AbstractType::InfantryType);
}

bool CancelAircraftProduction(HouseClass* pHouse) {
    if (!pHouse) return false;
    return CancelCategoryProduction(pHouse, &pHouse->ProducingAircraftTypeIndex, AbstractType::AircraftType);
}

bool CanBuildUnit(HouseClass* pHouse, TechnoTypeClass* pType) {
    if (!pHouse || !pType) return false;
    bool buildable = false;
    __try {
        buildable =
            pHouse->InOwners(pType) &&
            pHouse->InRequiredHouses(pType) &&
            !pHouse->InForbiddenHouses(pType) &&
            pHouse->CanBuild(pType, false, true) == CanBuildResult::Buildable;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        buildable = false;
    }
    return buildable;
}

bool CanBuildInfantry(HouseClass* pHouse, TechnoTypeClass* pType) {
    return CanBuildUnit(pHouse, pType); // same checks
}

bool CanBuildAircraft(HouseClass* pHouse, TechnoTypeClass* pType) {
    return CanBuildUnit(pHouse, pType); // same checks
}

// Find the primary factory for a production category. The scan must stay
// inside the category: the construction yard's factory always has a building
// in progress, and matching it made unit production look permanently busy
// (live log: busy=true type=GAWEAP/GAPOWR in the unit progress report).
FactoryClass* FindPrimaryFactory(HouseClass* pHouse, FactoryClass* pPrimary, AbstractType expect) {
    auto matches = [&](FactoryClass* f) -> bool {
        if (!f) return false;
        if (f->Object) {
            TechnoTypeClass* t = f->Object->GetTechnoType();
            return t && t->WhatAmI() == expect;
        }
        if (f->QueuedObjects.Count > 0) {
            TechnoTypeClass* t = f->QueuedObjects[0];
            return t && t->WhatAmI() == expect;
        }
        return false;
    };

    if (pPrimary && matches(pPrimary)) return pPrimary;
    for (auto* pFact : FactoryClass::Array) {
        if (!pFact) continue;
        if (pFact->Owner != pHouse) continue;
        if (matches(pFact)) return pFact;
    }
    return pPrimary;
}

Progress GetUnitProgress(HouseClass* pHouse) {
    Progress p{};
    if (!pHouse) return p;
    __try {
        FactoryClass* pFactory = FindPrimaryFactory(pHouse, pHouse->Primary_ForVehicles, AbstractType::UnitType);
        if (pFactory) {
            p.ok = true;
            p.progress = pFactory->GetProgress();
            p.buildTime = pFactory->GetBuildTimeFrames();
            p.done = pFactory->IsDone();
            p.suspended = pFactory->IsSuspended;
            p.busy = (pFactory->Object != nullptr) || (pFactory->QueuedObjects.Count > 0);
            TechnoTypeClass* pType = nullptr;
            if (pFactory->Object) pType = pFactory->Object->GetTechnoType();
            else if (pFactory->QueuedObjects.Count > 0) pType = pFactory->QueuedObjects[0];
            if (pType) p.typeId = pType->get_ID();
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { p = Progress{}; }
    return p;
}

Progress GetInfantryProgress(HouseClass* pHouse) {
    Progress p{};
    if (!pHouse) return p;
    __try {
        FactoryClass* pFactory = FindPrimaryFactory(pHouse, pHouse->Primary_ForInfantry, AbstractType::InfantryType);
        if (pFactory) {
            p.ok = true;
            p.progress = pFactory->GetProgress();
            p.buildTime = pFactory->GetBuildTimeFrames();
            p.done = pFactory->IsDone();
            p.suspended = pFactory->IsSuspended;
            p.busy = (pFactory->Object != nullptr) || (pFactory->QueuedObjects.Count > 0);
            TechnoTypeClass* pType = nullptr;
            if (pFactory->Object) pType = pFactory->Object->GetTechnoType();
            else if (pFactory->QueuedObjects.Count > 0) pType = pFactory->QueuedObjects[0];
            if (pType) p.typeId = pType->get_ID();
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { p = Progress{}; }
    return p;
}

Progress GetAircraftProgress(HouseClass* pHouse) {
    Progress p{};
    if (!pHouse) return p;
    __try {
        FactoryClass* pFactory = FindPrimaryFactory(pHouse, pHouse->Primary_ForAircraft, AbstractType::AircraftType);
        if (pFactory) {
            p.ok = true;
            p.progress = pFactory->GetProgress();
            p.buildTime = pFactory->GetBuildTimeFrames();
            p.done = pFactory->IsDone();
            p.suspended = pFactory->IsSuspended;
            p.busy = (pFactory->Object != nullptr) || (pFactory->QueuedObjects.Count > 0);
            TechnoTypeClass* pType = nullptr;
            if (pFactory->Object) pType = pFactory->Object->GetTechnoType();
            else if (pFactory->QueuedObjects.Count > 0) pType = pFactory->QueuedObjects[0];
            if (pType) p.typeId = pType->get_ID();
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { p = Progress{}; }
    return p;
}

} // namespace ConstructionControl
} // namespace LuaAPI
