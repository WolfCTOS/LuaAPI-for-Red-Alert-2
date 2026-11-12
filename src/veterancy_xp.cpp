#include "veterancy_xp.h"

// YRpp uses an unqualified 'byte' type but does not define it itself.
using byte = unsigned char;

#include <YRPP.h>

#include <MinHook.h>

#include <LuaAPI/logger.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include <unordered_set>

extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

namespace LuaAPI {
namespace VeterancyXp {

namespace {

// The two ReceiveDamage implementations that call the shared
// TechnoClass::ReceiveDamage (0x701900):
//   0x442230  BuildingClass::ReceiveDamage
//   0x4D7330  FootClass::ReceiveDamage (units/infantry/aircraft)
// Hooking the wrappers avoids Phobos's entry hook at 0x701900.
constexpr uintptr_t kBuildingReceiveDamageAddr = 0x442230;
constexpr uintptr_t kFootReceiveDamageAddr = 0x4D7330;

using ReceiveDamageFn = DamageState(__fastcall*)(
    TechnoClass*, void*, int*, int, WarheadTypeClass*, ObjectClass*, bool,
    bool, HouseClass*);

ReceiveDamageFn g_originalBuilding = nullptr;
ReceiveDamageFn g_originalFoot = nullptr;

bool g_enabled = true;

struct DamageEntry {
    std::unordered_map<unsigned int, int> damageByAttacker;
    unsigned int lastAttacker = 0;
};

// Keyed by victim UniqueID.
std::unordered_map<unsigned int, DamageEntry> g_damage;
// A victim is awarded once, even if several post-death damage calls arrive.
std::unordered_set<unsigned int> g_awarded;

TechnoClass* ResolveAttacker(ObjectClass* pAttacker) {
    if (!pAttacker) return nullptr;

    TechnoClass* result = nullptr;
    __try {
        const AbstractType type = pAttacker->WhatAmI();
        if (type == AbstractType::Bullet) {
            result = static_cast<BulletClass*>(pAttacker)->Owner;
        } else if (type == AbstractType::Unit ||
                   type == AbstractType::Infantry ||
                   type == AbstractType::Aircraft ||
                   type == AbstractType::Building) {
            result = static_cast<TechnoClass*>(pAttacker);
        } else if (type == AbstractType::Anim) {
            // Radiation / animation damage: the owner object may be the
            // firing techno or a building.
            ObjectClass* pOwner = static_cast<AnimClass*>(pAttacker)->OwnerObject;
            if (pOwner) {
                const AbstractType ownerType = pOwner->WhatAmI();
                if (ownerType == AbstractType::Bullet) {
                    result = static_cast<BulletClass*>(pOwner)->Owner;
                } else if (ownerType == AbstractType::Unit ||
                           ownerType == AbstractType::Infantry ||
                           ownerType == AbstractType::Aircraft ||
                           ownerType == AbstractType::Building) {
                    result = static_cast<TechnoClass*>(pOwner);
                }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        result = nullptr;
    }
    return result;
}

TechnoClass* FindTechnoById(unsigned int id) {
    TechnoClass* found = nullptr;
    __try {
        for (int i = 0; i < TechnoClass::Array.Count; ++i) {
            TechnoClass* pTechno = TechnoClass::Array.GetItem(i);
            if (pTechno && pTechno->UniqueID == id) {
                found = pTechno;
                break;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        found = nullptr;
    }
    return found;
}

void AwardParticipation(TechnoClass* victim, unsigned int killerId,
                        const DamageEntry& entry) {
    int victimCost = 0;
    double veteranRatio = 3.0;
    double veteranCap = 2.0;

    __try {
        auto* pVictimType = static_cast<TechnoTypeClass*>(victim->GetType());
        if (pVictimType) victimCost = pVictimType->GetCost();
        if (RulesClass::Instance) {
            veteranRatio = RulesClass::Instance->VeteranRatio;
            veteranCap = RulesClass::Instance->VeteranCap;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }

    if (victimCost <= 0 || veteranRatio <= 0.0) return;

    double totalDamage = 0.0;
    for (const auto& it : entry.damageByAttacker) {
        if (it.second > 0) totalDamage += it.second;
    }
    if (totalDamage <= 0.0) return;

    int awarded = 0;
    for (const auto& it : entry.damageByAttacker) {
        const unsigned int attackerId = it.first;
        const int damage = it.second;
        if (attackerId == killerId || damage <= 0) continue;

        TechnoClass* pAttacker = FindTechnoById(attackerId);
        if (!pAttacker) continue;

        int attackerCost = 0;
        __try {
            auto* pAttackerType =
                static_cast<TechnoTypeClass*>(pAttacker->GetType());
            if (pAttackerType) attackerCost = pAttackerType->GetCost();
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            attackerCost = 0;
        }
        if (attackerCost <= 0) continue;

        const double share =
            static_cast<double>(damage) / totalDamage;
        const double delta =
            (static_cast<double>(victimCost) * share) /
            (static_cast<double>(attackerCost) * veteranRatio);

        __try {
            double newValue =
                static_cast<double>(pAttacker->Veterancy.Veterancy) + delta;
            if (newValue > veteranCap) newValue = veteranCap;
            if (newValue < 0.0) newValue = 0.0;
            pAttacker->Veterancy.Veterancy =
                static_cast<float>(newValue);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            continue;
        }

        ++awarded;
        LUA_LOG_INFO(
            "[ParticipationXp] victim={} attacker={} dmg={} share={:.2f} xp={:.2f}",
            victim->UniqueID, attackerId, damage, share, delta * 100.0);
    }

    if (awarded > 0) {
        LUA_LOG_INFO(
            "[ParticipationXp] victim={} cost={} attackers={} awarded={} killer={}",
            victim->UniqueID, victimCost,
            static_cast<int>(entry.damageByAttacker.size()), awarded,
            killerId);
    }
}

// Records the hit, calls the original wrapper, then awards participation XP
// if the hit killed the victim.
DamageState HandleReceiveDamage(ReceiveDamageFn original,
                                TechnoClass* pThis, void* edx,
                                int* pDamage, int distance,
                                WarheadTypeClass* pWarhead,
                                ObjectClass* pAttacker, bool ignoreDefenses,
                                bool preventPassengerEscape,
                                HouseClass* pAttackingHouse) {
    if (!g_enabled) {
        return original ? original(pThis, edx, pDamage, distance, pWarhead,
                                   pAttacker, ignoreDefenses,
                                   preventPassengerEscape, pAttackingHouse)
                        : DamageState::Unaffected;
    }

    const int incomingDamage = (pDamage ? *pDamage : 0);

    unsigned int victimId = 0;
    unsigned int attackerId = 0;
    bool recorded = false;
    __try {
        TechnoClass* pAttackerTechno = ResolveAttacker(pAttacker);
        // Exclude aircraft carrier and its hornet aircraft from participation XP:
        // the carrier itself is a building (no veterancy), and its spawned
        // hornets should not gain XP from kills.
        if (pAttackerTechno) {
            const char* attackerTypeId = pAttackerTechno->GetType()->get_ID();
            if (strcmp(attackerTypeId, "CARRIER") == 0 ||
                strcmp(attackerTypeId, "HORNET") == 0) {
                pAttackerTechno = nullptr;
            }
        }
        if (pAttackerTechno && pThis->Owner && pAttackerTechno->Owner &&
            pThis->Owner != pAttackerTechno->Owner &&
            !pThis->Owner->IsAlliedWith(pAttackerTechno->Owner) &&
            incomingDamage > 0) {
            victimId = pThis->UniqueID;
            attackerId = pAttackerTechno->UniqueID;
            recorded = (victimId != 0 && attackerId != 0 &&
                        victimId != attackerId);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        recorded = false;
    }

    if (recorded) {
        DamageEntry& entry = g_damage[victimId];
        entry.damageByAttacker[attackerId] += incomingDamage;
        entry.lastAttacker = attackerId;
    }

    const DamageState result =
        original ? original(pThis, edx, pDamage, distance, pWarhead,
                            pAttacker, ignoreDefenses,
                            preventPassengerEscape, pAttackingHouse)
                 : DamageState::Unaffected;

    if (recorded) {
        bool dead = false;
        __try {
            dead = (pThis->Health <= 0);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            dead = false;
        }

        if (dead) {
            auto it = g_damage.find(victimId);
            if (it != g_damage.end() &&
                g_awarded.insert(victimId).second) {
                AwardParticipation(pThis, attackerId, it->second);
                g_damage.erase(it);
            }
        }
    }

    return result;
}

DamageState __fastcall Hooked_BuildingReceiveDamage(
    TechnoClass* pThis, void* edx, int* pDamage, int distance,
    WarheadTypeClass* pWarhead, ObjectClass* pAttacker, bool ignoreDefenses,
    bool preventPassengerEscape, HouseClass* pAttackingHouse) {
    return HandleReceiveDamage(g_originalBuilding, pThis, edx, pDamage,
                               distance, pWarhead, pAttacker, ignoreDefenses,
                               preventPassengerEscape, pAttackingHouse);
}

DamageState __fastcall Hooked_FootReceiveDamage(
    TechnoClass* pThis, void* edx, int* pDamage, int distance,
    WarheadTypeClass* pWarhead, ObjectClass* pAttacker, bool ignoreDefenses,
    bool preventPassengerEscape, HouseClass* pAttackingHouse) {
    return HandleReceiveDamage(g_originalFoot, pThis, edx, pDamage, distance,
                               pWarhead, pAttacker, ignoreDefenses,
                               preventPassengerEscape, pAttackingHouse);
}

bool BytesMatch(uintptr_t address, const unsigned char* expected,
                size_t count) {
    if (!address || !expected) return false;
    bool match = false;
    __try {
        match = (std::memcmp(reinterpret_cast<const void*>(address), expected,
                            count) == 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        match = false;
    }
    return match;
}

bool InstallOne(const char* name, uintptr_t address,
                const unsigned char* signature, size_t signatureSize,
                ReceiveDamageFn hook, ReceiveDamageFn* original) {
    if (!BytesMatch(address, signature, signatureSize)) {
        LUA_LOG_WARN("[ParticipationXp] signature mismatch for {} @ 0x{:X}",
                     name, address);
        return false;
    }

    MH_STATUS status = MH_CreateHook(
        reinterpret_cast<LPVOID>(address),
        reinterpret_cast<LPVOID>(hook),
        reinterpret_cast<LPVOID*>(original));
    if (status != MH_OK) {
        LUA_LOG_WARN("[ParticipationXp] MH_CreateHook({} 0x{:X}) -> {} ({})",
                     name, address, MH_StatusToString(status),
                     static_cast<int>(status));
        return false;
    }

    status = MH_EnableHook(reinterpret_cast<LPVOID>(address));
    if (status != MH_OK) {
        LUA_LOG_WARN("[ParticipationXp] MH_EnableHook({} 0x{:X}) -> {} ({})",
                     name, address, MH_StatusToString(status),
                     static_cast<int>(status));
        return false;
    }

    LUA_LOG_INFO("[ParticipationXp] {} hook installed @ 0x{:X}", name,
                 address);
    return true;
}

int XP_SetEnabled(lua_State* L) {
    SetEnabled(lua_toboolean(L, 1) != 0);
    lua_pushboolean(L, IsEnabled() ? 1 : 0);
    return 1;
}

int XP_GetEnabled(lua_State* L) {
    lua_pushboolean(L, IsEnabled() ? 1 : 0);
    return 1;
}

} // namespace

bool Install() {
    if (g_originalBuilding && g_originalFoot) return true;

    // BuildingClass::ReceiveDamage / FootClass::ReceiveDamage prologues.
    static const unsigned char kBuildingSignature[] = {
        0x81, 0xEC, 0x8C, 0x00, 0x00, 0x00}; // sub esp, 0x8C
    static const unsigned char kFootSignature[] = {
        0x83, 0xEC, 0x0C}; // sub esp, 0xC

    bool ok = true;
    if (!g_originalBuilding) {
        ok &= InstallOne("BuildingClass::ReceiveDamage",
                         kBuildingReceiveDamageAddr, kBuildingSignature,
                         sizeof(kBuildingSignature),
                         &Hooked_BuildingReceiveDamage, &g_originalBuilding);
    }
    if (!g_originalFoot) {
        ok &= InstallOne("FootClass::ReceiveDamage",
                         kFootReceiveDamageAddr, kFootSignature,
                         sizeof(kFootSignature), &Hooked_FootReceiveDamage,
                         &g_originalFoot);
    }
    return ok;
}

void ClearAll() {
    g_damage.clear();
    g_awarded.clear();
}

void SetEnabled(bool enabled) {
    g_enabled = enabled;
    LUA_LOG_INFO("[ParticipationXp] enabled={}", enabled ? 1 : 0);
}

bool IsEnabled() { return g_enabled; }

void RegisterBindings(lua_State* L) {
    lua_getglobal(L, "Engine");
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        lua_newtable(L);
    }

    lua_pushcfunction(L, XP_SetEnabled);
    lua_setfield(L, -2, "SetParticipationXp");

    lua_pushcfunction(L, XP_GetEnabled);
    lua_setfield(L, -2, "GetParticipationXp");

    lua_setglobal(L, "Engine");
}

} // namespace VeterancyXp
} // namespace LuaAPI
