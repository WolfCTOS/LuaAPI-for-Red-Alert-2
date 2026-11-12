#pragma once

// Public entry points for the dynamic-FOW proof-of-concept module.
// The implementation lives in src/dynamic_fow_poc.cpp; lua_engine.cpp calls
// Install/Disable around a session and RegisterDynamicFowBindings when the Lua
// state is created.

struct lua_State;

namespace LuaAPI {
namespace DynamicFowPoc {

bool Install();
void Disable();
void RegisterDynamicFowBindings(lua_State* L);

// Clears the marked-cell registry without touching engine shroud state.
int ClearMarks();

} // namespace DynamicFowPoc
} // namespace LuaAPI
