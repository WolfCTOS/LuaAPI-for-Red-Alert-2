#pragma once

#include <windows.h>

struct lua_State;

namespace LuaAPI {
namespace VeterancyXp {

// Participation XP: when a victim dies, every hostile attacker that damaged it
// gets a share of the kill XP, not only the last hitter.
//
// The engine awards the full kill XP to the final killer in
// ObjectClass::RegisterDestruction (last hitter wins). This module records
// damage per victim/attacker and, on death, awards the damage-share of the
// victim's XP to every *other* attacker. The last hitter keeps the engine's
// full award, so it is never double-paid.
bool Install();
void ClearAll();

// Global switch. Default on.
void SetEnabled(bool enabled);
bool IsEnabled();

// Extends the existing Engine table:
//   Engine.SetParticipationXp(enabled) -> bool
//   Engine.GetParticipationXp()        -> enabled
void RegisterBindings(lua_State* L);

} // namespace VeterancyXp
} // namespace LuaAPI
