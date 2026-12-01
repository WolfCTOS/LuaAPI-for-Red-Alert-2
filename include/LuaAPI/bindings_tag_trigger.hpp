#pragma once
struct lua_State;
class TagClass;
class TriggerClass;

namespace LuaAPI {

// Registers the global "Tag"/"Trigger" namespaces and the "LuaAPI.Tag" /
// "LuaAPI.Trigger" userdata metatables on the given lua_State.
// Read-only pilot: no hooks, no engine state changes.
void RegisterTagTriggerBindings(lua_State* L);

// Pushes a userdata wrapping pTag/pTrigger onto the stack (or nothing if null).
// Returns the number of values pushed (1 or 0). Per-state cache keeps
// object identity: the same TagClass* always yields the same userdata.
int PushTag(lua_State* L, TagClass* pTag);
int PushTrigger(lua_State* L, TriggerClass* pTrigger);

// Releases every cached userdata reference and empties both caches.
// Call BEFORE lua_close() during a session reset, so refs die with the VM.
void ClearTagTriggerCache(lua_State* L);

} // namespace LuaAPI
