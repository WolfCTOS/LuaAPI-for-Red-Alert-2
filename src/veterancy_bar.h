#pragma once

#include <windows.h>

struct lua_State;

namespace LuaAPI {
namespace VeterancyBar {

// Per-unit veterancy progress bar, drawn below the unit.
//
// The engine stores progress in TechnoClass::Veterancy.Veterancy as a float:
//   0.0 .. 1.0  rookie -> veteran
//   1.0 .. 2.0  veteran -> elite
// The bar therefore resets when the unit promotes:
//   first fill  -> veteran
//   second fill -> elite
//
// Draw-only and client-local. It never writes simulation state, so it is
// CnCNet-safe.
bool Install();

// Global switch and visibility mode:
//   0 = all visible technos
//   1 = own units only
//   2 = selected units only (default)
//   3 = own + selected
void SetEnabled(bool enabled);
void SetMode(int mode);
bool IsEnabled();
int GetMode();

// "+N XP" popups over own units when Veterancy grows. Default on.
void SetXpPopups(bool enabled);
bool IsXpPopupsEnabled();

// Clears XP tracking/popup state on session reset.
void ClearAll();

// Extends the existing Engine table:
//   Engine.SetVeterancyBar(enabled) -> bool
//   Engine.GetVeterancyBar()        -> enabled
//   Engine.SetVeterancyBarMode(mode)-> bool  (0..3)
//   Engine.GetVeterancyBarMode()    -> mode
void RegisterBindings(lua_State* L);

} // namespace VeterancyBar
} // namespace LuaAPI
