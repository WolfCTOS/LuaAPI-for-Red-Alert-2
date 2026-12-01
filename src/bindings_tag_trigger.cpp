#include <LuaAPI/bindings_tag_trigger.hpp>
#include <LuaAPI/bindings_house.hpp>
#include <LuaAPI/logger.hpp>

#include <cstddef>
#include <unordered_map>

extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

// YRpp uses an unqualified 'byte' type but does not define it itself.
using byte = unsigned char;

// YRpp game classes
#include <YRPP.h>
#include <TagTypeClass.h>
#include <TriggerTypeClass.h>

// Pilot: read-only primitives of TagClass / TriggerClass (no hooks, no engine
// state changes). Offsets come from YRpp; they are asserted below against
// docs/ra2-classes-all.json so a layout drift fails the build, not the match.
static_assert(sizeof(TagClass) == 0x38, "TagClass size drifted from ra2-classes-all.json");
static_assert(sizeof(TriggerClass) == 0x48, "TriggerClass size drifted from ra2-classes-all.json");

// Field offsets actually read by this file, pinned to ra2-classes-all.json.
static_assert(offsetof(TagClass, Type) == 0x24, "TagClass::Type");
static_assert(offsetof(TagClass, FirstTrigger) == 0x28, "TagClass::FirstTrigger");
static_assert(offsetof(TagClass, InstanceCount) == 0x2C, "TagClass::InstanceCount");
static_assert(offsetof(TagClass, DefaultCoords) == 0x30, "TagClass::DefaultCoords");
static_assert(offsetof(TagClass, Destroyed) == 0x34, "TagClass::Destroyed");
static_assert(offsetof(TagClass, IsExecuting) == 0x35, "TagClass::IsExecuting");

static_assert(offsetof(TriggerClass, Type) == 0x24, "TriggerClass::Type");
static_assert(offsetof(TriggerClass, NextTrigger) == 0x28, "TriggerClass::NextTrigger");
static_assert(offsetof(TriggerClass, House) == 0x2C, "TriggerClass::House");
static_assert(offsetof(TriggerClass, Destroyed) == 0x30, "TriggerClass::Destroyed");
static_assert(offsetof(TriggerClass, Timer) == 0x34, "TriggerClass::Timer");
static_assert(offsetof(TriggerClass, OccuredEvents) == 0x40, "TriggerClass::OccuredEvents");
static_assert(offsetof(TriggerClass, Enabled) == 0x44, "TriggerClass::Enabled");

namespace LuaAPI {

namespace {

constexpr const char* kTagMeta = "LuaAPI.Tag";
constexpr const char* kTriggerMeta = "LuaAPI.Trigger";

// Same lifetime rule as the house cache: objects live for a match, the cache is
// dropped in ResetSession before lua_close, so identity (`==`) is stable inside
// one match.
std::unordered_map<TagClass*, int> g_tagCache;
std::unordered_map<TriggerClass*, int> g_triggerCache;

TagClass* CheckTag(lua_State* L, int idx) {
    void* ud = luaL_checkudata(L, idx, kTagMeta);
    auto* pTag = *static_cast<TagClass**>(ud);
    if (!pTag) {
        luaL_error(L, "tag object is no longer valid");
        return nullptr;
    }
    return pTag;
}

TriggerClass* CheckTrigger(lua_State* L, int idx) {
    void* ud = luaL_checkudata(L, idx, kTriggerMeta);
    auto* pTrigger = *static_cast<TriggerClass**>(ud);
    if (!pTrigger) {
        luaL_error(L, "trigger object is no longer valid");
        return nullptr;
    }
    return pTrigger;
}

TagClass* CheckTagOptional(lua_State* L, int idx) {
    void* ud = luaL_testudata(L, idx, kTagMeta);
    if (!ud)
        return nullptr;
    return *static_cast<TagClass**>(ud);
}

TriggerClass* CheckTriggerOptional(lua_State* L, int idx) {
    void* ud = luaL_testudata(L, idx, kTriggerMeta);
    if (!ud)
        return nullptr;
    return *static_cast<TriggerClass**>(ud);
}

TagClass** NewTag(lua_State* L, TagClass* pTag) {
    auto* ud = static_cast<TagClass**>(lua_newuserdatauv(L, sizeof(TagClass*), 0));
    *ud = pTag;
    luaL_getmetatable(L, kTagMeta);
    lua_setmetatable(L, -2);
    return ud;
}

TriggerClass** NewTrigger(lua_State* L, TriggerClass* pTrigger) {
    auto* ud = static_cast<TriggerClass**>(lua_newuserdatauv(L, sizeof(TriggerClass*), 0));
    *ud = pTrigger;
    luaL_getmetatable(L, kTriggerMeta);
    lua_setmetatable(L, -2);
    return ud;
}

// --- Tag: namespace functions ---------------------------------------------

// Tag.GetCount() -> int
int Tag_GetCount(lua_State* L) {
    int count = 0;
    __try {
        count = TagClass::Array.Count;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return luaL_error(L, "Tag array is unavailable");
    }
    lua_pushinteger(L, count);
    return 1;
}

// Tag.GetByIndex(idx) -> tag | nil
int Tag_GetByIndex(lua_State* L) {
    lua_Integer idx = luaL_checkinteger(L, 1);
    TagClass* pTag = nullptr;
    int count = 0;
    __try {
        count = TagClass::Array.Count;
        if (idx >= 0 && idx < count)
            pTag = TagClass::Array.GetItem(static_cast<int>(idx));
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        pTag = nullptr;
    }

    if (!pTag) {
        if (idx < 0 || idx >= count)
            LUA_LOG_WARN("Tag.GetByIndex({}) out of range (count={})", idx, count);
        return 0; // nil
    }
    return PushTag(L, pTag);
}

// --- Tag: instance getters -------------------------------------------------

// tag:GetTypeID() -> string | nil
int Tag_GetTypeID(lua_State* L) {
    TagClass* pTag = CheckTag(L, 1);
    const char* id = nullptr;
    __try {
        TagTypeClass* pType = pTag->Type;
        if (pType)
            id = pType->get_ID();
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        id = nullptr;
    }
    if (!id)
        return 0; // nil
    lua_pushstring(L, id);
    return 1;
}

// tag:GetInstanceCount() -> int
int Tag_GetInstanceCount(lua_State* L) {
    TagClass* pTag = CheckTag(L, 1);
    int value = 0;
    __try {
        value = pTag->InstanceCount;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return luaL_error(L, "tag:GetInstanceCount failed");
    }
    lua_pushinteger(L, value);
    return 1;
}

// tag:IsDestroyed() -> bool
int Tag_IsDestroyed(lua_State* L) {
    TagClass* pTag = CheckTag(L, 1);
    bool value = false;
    __try {
        value = pTag->Destroyed;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return luaL_error(L, "tag:IsDestroyed failed");
    }
    lua_pushboolean(L, value ? 1 : 0);
    return 1;
}

// tag:IsExecuting() -> bool
int Tag_IsExecuting(lua_State* L) {
    TagClass* pTag = CheckTag(L, 1);
    bool value = false;
    __try {
        value = pTag->IsExecuting;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return luaL_error(L, "tag:IsExecuting failed");
    }
    lua_pushboolean(L, value ? 1 : 0);
    return 1;
}

// tag:GetFirstTrigger() -> trigger | nil
int Tag_GetFirstTrigger(lua_State* L) {
    TagClass* pTag = CheckTag(L, 1);
    TriggerClass* pTrigger = nullptr;
    __try {
        pTrigger = pTag->FirstTrigger;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        pTrigger = nullptr;
    }
    if (!pTrigger)
        return 0; // nil
    return PushTrigger(L, pTrigger);
}

// tag:GetDefaultCoords() -> x, y
int Tag_GetDefaultCoords(lua_State* L) {
    TagClass* pTag = CheckTag(L, 1);
    short x = 0, y = 0;
    __try {
        x = pTag->DefaultCoords.X;
        y = pTag->DefaultCoords.Y;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return luaL_error(L, "tag:GetDefaultCoords failed");
    }
    lua_pushinteger(L, x);
    lua_pushinteger(L, y);
    return 2;
}

// --- Tag: read-only predicates (no engine state changes) -------------------

// tag:HasCrossesVerticalLineEvent() -> bool
int Tag_HasCrossesVerticalLineEvent(lua_State* L) {
    TagClass* pTag = CheckTag(L, 1);
    bool value = false;
    __try {
        value = pTag->HasCrossesVerticalLineEvent();
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return luaL_error(L, "tag:HasCrossesVerticalLineEvent failed");
    }
    lua_pushboolean(L, value ? 1 : 0);
    return 1;
}

// tag:HasCrossesHorizontalLineEvent() -> bool
int Tag_HasCrossesHorizontalLineEvent(lua_State* L) {
    TagClass* pTag = CheckTag(L, 1);
    bool value = false;
    __try {
        value = pTag->HasCrossesHorizontalLineEvent();
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return luaL_error(L, "tag:HasCrossesHorizontalLineEvent failed");
    }
    lua_pushboolean(L, value ? 1 : 0);
    return 1;
}

// tag:HasZoneEntryByEvent() -> bool
int Tag_HasZoneEntryByEvent(lua_State* L) {
    TagClass* pTag = CheckTag(L, 1);
    bool value = false;
    __try {
        value = pTag->HasZoneEntryByEvent();
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return luaL_error(L, "tag:HasZoneEntryByEvent failed");
    }
    lua_pushboolean(L, value ? 1 : 0);
    return 1;
}

// tag:HasAllowWinAction() -> bool
int Tag_HasAllowWinAction(lua_State* L) {
    TagClass* pTag = CheckTag(L, 1);
    bool value = false;
    __try {
        value = pTag->HasAllowWinAction();
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return luaL_error(L, "tag:HasAllowWinAction failed");
    }
    lua_pushboolean(L, value ? 1 : 0);
    return 1;
}

// tag:ContainsTrigger(trigger) -> bool
int Tag_ContainsTrigger(lua_State* L) {
    TagClass* pTag = CheckTag(L, 1);
    TriggerClass* pTrigger = CheckTrigger(L, 2);
    bool value = false;
    __try {
        value = pTag->ContainsTrigger(pTrigger);
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return luaL_error(L, "tag:ContainsTrigger failed");
    }
    lua_pushboolean(L, value ? 1 : 0);
    return 1;
}

// tag:IsOnlyInstanceOfType() -> bool
int Tag_IsOnlyInstanceOfType(lua_State* L) {
    TagClass* pTag = CheckTag(L, 1);
    bool value = false;
    __try {
        value = pTag->IsOnlyInstanceOfType();
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return luaL_error(L, "tag:IsOnlyInstanceOfType failed");
    }
    lua_pushboolean(L, value ? 1 : 0);
    return 1;
}

// tag:ShouldReplace() -> bool
int Tag_ShouldReplace(lua_State* L) {
    TagClass* pTag = CheckTag(L, 1);
    bool value = false;
    __try {
        value = pTag->ShouldReplace();
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return luaL_error(L, "tag:ShouldReplace failed");
    }
    lua_pushboolean(L, value ? 1 : 0);
    return 1;
}

// --- Trigger: namespace functions -----------------------------------------

// Trigger.GetCount() -> int
int Trigger_GetCount(lua_State* L) {
    int count = 0;
    __try {
        count = TriggerClass::Array.Count;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return luaL_error(L, "Trigger array is unavailable");
    }
    lua_pushinteger(L, count);
    return 1;
}

// Trigger.GetByIndex(idx) -> trigger | nil
int Trigger_GetByIndex(lua_State* L) {
    lua_Integer idx = luaL_checkinteger(L, 1);
    TriggerClass* pTrigger = nullptr;
    int count = 0;
    __try {
        count = TriggerClass::Array.Count;
        if (idx >= 0 && idx < count)
            pTrigger = TriggerClass::Array.GetItem(static_cast<int>(idx));
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        pTrigger = nullptr;
    }

    if (!pTrigger) {
        if (idx < 0 || idx >= count)
            LUA_LOG_WARN("Trigger.GetByIndex({}) out of range (count={})", idx, count);
        return 0; // nil
    }
    return PushTrigger(L, pTrigger);
}

// --- Trigger: instance getters --------------------------------------------

// trigger:GetTypeID() -> string | nil
int Trigger_GetTypeID(lua_State* L) {
    TriggerClass* pTrigger = CheckTrigger(L, 1);
    const char* id = nullptr;
    __try {
        TriggerTypeClass* pType = pTrigger->Type;
        if (pType)
            id = pType->get_ID();
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        id = nullptr;
    }
    if (!id)
        return 0; // nil
    lua_pushstring(L, id);
    return 1;
}

// trigger:GetHouse() -> house | nil
int Trigger_GetHouse(lua_State* L) {
    TriggerClass* pTrigger = CheckTrigger(L, 1);
    HouseClass* pHouse = nullptr;
    __try {
        pHouse = pTrigger->House;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        pHouse = nullptr;
    }
    if (!pHouse)
        return 0; // nil
    return PushHouse(L, pHouse);
}

// trigger:IsDestroyed() -> bool
int Trigger_IsDestroyed(lua_State* L) {
    TriggerClass* pTrigger = CheckTrigger(L, 1);
    bool value = false;
    __try {
        value = pTrigger->Destroyed;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return luaL_error(L, "trigger:IsDestroyed failed");
    }
    lua_pushboolean(L, value ? 1 : 0);
    return 1;
}

// trigger:IsEnabled() -> bool
int Trigger_IsEnabled(lua_State* L) {
    TriggerClass* pTrigger = CheckTrigger(L, 1);
    bool value = false;
    __try {
        value = pTrigger->Enabled;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return luaL_error(L, "trigger:IsEnabled failed");
    }
    lua_pushboolean(L, value ? 1 : 0);
    return 1;
}

// trigger:GetOccuredEvents() -> int (bitmask, 32 bits max)
int Trigger_GetOccuredEvents(lua_State* L) {
    TriggerClass* pTrigger = CheckTrigger(L, 1);
    unsigned int mask = 0;
    __try {
        mask = pTrigger->OccuredEvents;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return luaL_error(L, "trigger:GetOccuredEvents failed");
    }
    lua_pushinteger(L, static_cast<lua_Integer>(mask));
    return 1;
}

// trigger:IsEventOccured(idx) -> bool (reads the OccuredEvents bit only)
int Trigger_IsEventOccured(lua_State* L) {
    TriggerClass* pTrigger = CheckTrigger(L, 1);
    lua_Integer idx = luaL_checkinteger(L, 2);
    if (idx < 0 || idx > 31) {
        LUA_LOG_WARN("trigger:IsEventOccured({}) out of range (0..31)", idx);
        lua_pushboolean(L, 0);
        return 1;
    }
    bool value = false;
    __try {
        value = pTrigger->HasEventOccured(static_cast<int>(idx));
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return luaL_error(L, "trigger:IsEventOccured failed");
    }
    lua_pushboolean(L, value ? 1 : 0);
    return 1;
}

// trigger:GetTimerRemaining() -> int (frames)
int Trigger_GetTimerRemaining(lua_State* L) {
    TriggerClass* pTrigger = CheckTrigger(L, 1);
    int value = 0;
    __try {
        value = pTrigger->Timer.GetTimeLeft();
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return luaL_error(L, "trigger:GetTimerRemaining failed");
    }
    lua_pushinteger(L, value);
    return 1;
}

// --- Trigger: read-only predicates ----------------------------------------

// trigger:HasCrossesVerticalLineEvent() -> bool
int Trigger_HasCrossesVerticalLineEvent(lua_State* L) {
    TriggerClass* pTrigger = CheckTrigger(L, 1);
    bool value = false;
    __try {
        value = pTrigger->HasCrossesVerticalLineEvent();
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return luaL_error(L, "trigger:HasCrossesVerticalLineEvent failed");
    }
    lua_pushboolean(L, value ? 1 : 0);
    return 1;
}

// trigger:HasCrossesHorizontalLineEvent() -> bool
int Trigger_HasCrossesHorizontalLineEvent(lua_State* L) {
    TriggerClass* pTrigger = CheckTrigger(L, 1);
    bool value = false;
    __try {
        value = pTrigger->HasCrossesHorizontalLineEvent();
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return luaL_error(L, "trigger:HasCrossesHorizontalLineEvent failed");
    }
    lua_pushboolean(L, value ? 1 : 0);
    return 1;
}

// trigger:HasZoneEntryByEvent() -> bool
int Trigger_HasZoneEntryByEvent(lua_State* L) {
    TriggerClass* pTrigger = CheckTrigger(L, 1);
    bool value = false;
    __try {
        value = pTrigger->HasZoneEntryByEvent();
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return luaL_error(L, "trigger:HasZoneEntryByEvent failed");
    }
    lua_pushboolean(L, value ? 1 : 0);
    return 1;
}

// trigger:HasAllowWinAction() -> bool
int Trigger_HasAllowWinAction(lua_State* L) {
    TriggerClass* pTrigger = CheckTrigger(L, 1);
    bool value = false;
    __try {
        value = pTrigger->HasAllowWinAction();
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return luaL_error(L, "trigger:HasAllowWinAction failed");
    }
    lua_pushboolean(L, value ? 1 : 0);
    return 1;
}

const luaL_Reg kTagMethods[] = {
    { "GetTypeID",                    Tag_GetTypeID                    },
    { "GetInstanceCount",             Tag_GetInstanceCount             },
    { "IsDestroyed",                  Tag_IsDestroyed                  },
    { "IsExecuting",                  Tag_IsExecuting                  },
    { "GetFirstTrigger",              Tag_GetFirstTrigger              },
    { "GetDefaultCoords",             Tag_GetDefaultCoords             },
    { "HasCrossesVerticalLineEvent",  Tag_HasCrossesVerticalLineEvent  },
    { "HasCrossesHorizontalLineEvent",Tag_HasCrossesHorizontalLineEvent},
    { "HasZoneEntryByEvent",          Tag_HasZoneEntryByEvent          },
    { "HasAllowWinAction",            Tag_HasAllowWinAction            },
    { "ContainsTrigger",              Tag_ContainsTrigger              },
    { "IsOnlyInstanceOfType",         Tag_IsOnlyInstanceOfType         },
    { "ShouldReplace",                Tag_ShouldReplace                },
    { nullptr, nullptr }
};

const luaL_Reg kTriggerMethods[] = {
    { "GetTypeID",                    Trigger_GetTypeID                    },
    { "GetHouse",                     Trigger_GetHouse                     },
    { "IsDestroyed",                  Trigger_IsDestroyed                  },
    { "IsEnabled",                    Trigger_IsEnabled                    },
    { "GetOccuredEvents",             Trigger_GetOccuredEvents             },
    { "IsEventOccured",               Trigger_IsEventOccured               },
    { "GetTimerRemaining",            Trigger_GetTimerRemaining            },
    { "HasCrossesVerticalLineEvent",  Trigger_HasCrossesVerticalLineEvent  },
    { "HasCrossesHorizontalLineEvent",Trigger_HasCrossesHorizontalLineEvent},
    { "HasZoneEntryByEvent",          Trigger_HasZoneEntryByEvent          },
    { "HasAllowWinAction",            Trigger_HasAllowWinAction            },
    { nullptr, nullptr }
};

} // anonymous namespace

int PushTag(lua_State* L, TagClass* pTag) {
    if (!pTag)
        return 0;

    auto it = g_tagCache.find(pTag);
    if (it != g_tagCache.end()) {
        lua_rawgeti(L, LUA_REGISTRYINDEX, it->second);
        return 1;
    }

    NewTag(L, pTag);
    int ref = luaL_ref(L, LUA_REGISTRYINDEX);
    g_tagCache.emplace(pTag, ref);
    lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
    return 1;
}

int PushTrigger(lua_State* L, TriggerClass* pTrigger) {
    if (!pTrigger)
        return 0;

    auto it = g_triggerCache.find(pTrigger);
    if (it != g_triggerCache.end()) {
        lua_rawgeti(L, LUA_REGISTRYINDEX, it->second);
        return 1;
    }

    NewTrigger(L, pTrigger);
    int ref = luaL_ref(L, LUA_REGISTRYINDEX);
    g_triggerCache.emplace(pTrigger, ref);
    lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
    return 1;
}

void ClearTagTriggerCache(lua_State* L) {
    for (auto& kv : g_tagCache) {
        if (L)
            luaL_unref(L, LUA_REGISTRYINDEX, kv.second);
    }
    g_tagCache.clear();

    for (auto& kv : g_triggerCache) {
        if (L)
            luaL_unref(L, LUA_REGISTRYINDEX, kv.second);
    }
    g_triggerCache.clear();
}

void RegisterTagTriggerBindings(lua_State* L) {
    luaL_newmetatable(L, kTagMeta);
    lua_newtable(L);
    luaL_setfuncs(L, kTagMethods, 0);
    lua_setfield(L, -2, "__index");
    lua_pop(L, 1);

    luaL_newmetatable(L, kTriggerMeta);
    lua_newtable(L);
    luaL_setfuncs(L, kTriggerMethods, 0);
    lua_setfield(L, -2, "__index");
    lua_pop(L, 1);

    lua_newtable(L);
    lua_pushcfunction(L, Tag_GetCount);
    lua_setfield(L, -2, "GetCount");
    lua_pushcfunction(L, Tag_GetByIndex);
    lua_setfield(L, -2, "GetByIndex");
    lua_setglobal(L, "Tag");

    lua_newtable(L);
    lua_pushcfunction(L, Trigger_GetCount);
    lua_setfield(L, -2, "GetCount");
    lua_pushcfunction(L, Trigger_GetByIndex);
    lua_setfield(L, -2, "GetByIndex");
    lua_setglobal(L, "Trigger");
}

} // namespace LuaAPI
