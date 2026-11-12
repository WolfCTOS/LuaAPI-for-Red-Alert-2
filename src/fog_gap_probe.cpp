#include "fog_gap_probe.h"

#include <LuaAPI/logger.hpp>

namespace LuaAPI {
namespace FogGapProbe {

void Install() {
    // The original probe implementation is not present in this worktree.
    // Keep the entry point so lua_engine.cpp builds and the optional
    // diagnostic can be restored without touching the engine.
    LUA_LOG_INFO("[FogGapProbe] disabled: probe source not present in this build");
}

} // namespace FogGapProbe
} // namespace LuaAPI
