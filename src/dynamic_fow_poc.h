#pragma once

struct lua_State;

namespace LuaAPI {
namespace DynamicFowPoc {

// Installs the temporary diagnostic PoC detours (opt-in via env, see
// dynamic_fow_poc.cpp). Returns false when hooks are not installed.
bool Install();

// Disables the PoC substitution (hooks stay attached, passthrough).
void Disable();

// Registers the global "DynamicFow" table:
//   SetCell(x, y, on), ClearCells(), SetOverrideFrame(frame),
//   GetMarkCount(), CameraTestEnabled(), GetViewportCenterCell()
void RegisterDynamicFowBindings(lua_State* L);

} // namespace DynamicFowPoc
} // namespace LuaAPI
