#pragma once

namespace LuaAPI {
namespace FogGapProbe {

// Runtime diagnostic entry point called from lua_engine.cpp. The probe is
// optional; this build ships a disabled stub because the probe implementation
// is not present in this worktree.
void Install();

} // namespace FogGapProbe
} // namespace LuaAPI
