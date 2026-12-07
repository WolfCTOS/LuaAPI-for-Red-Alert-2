-- Harness for the SmartAI Construction Director (Lua planner).
-- Stubs the LuaAPI AI construction bindings; drives SmartAI.Update.
-- Verifies: control refresh, power-deficit priority, prerequisite-gated
-- pick from the engine's buildable list, busy-factory silence.
--
-- Run from the repo root: lua tools/tmp/smartai_build_test.lua

package.path = "scripts/?.lua;" .. package.path

local CURRENT_FRAME = 0
local LOG = {}

_G.Engine = {
    PrintMessage = function(msg) LOG[#LOG + 1] = tostring(msg) end,
}

local HOUSES = {}
local WORLD = {}
local nextId = 100

local function mkHouse(name, isHuman)
    local h = {
        _name = name, _human = isHuman, _allies = {}, _powerOut = 0, _powerDrain = 0,
        GetName = function(self) return self._name end,
        IsHuman = function(self) return self._human end,
        IsAlliedWith = function(self, other)
            local on = type(other) == "table" and other._name or tostring(other)
            return self._allies[on] == true
        end,
        GetPowerOutput = function(self) return self._powerOut end,
        GetPowerDrain = function(self) return self._powerDrain end,
    }
    HOUSES[name] = h
    return h
end

local function mkUnit(ownerName, typeName, kind, x, y, idle)
    nextId = nextId + 1
    local u = {
        _id = nextId, _owner = ownerName, _type = typeName,
        _kind = kind or "unit", _pos = { x = x, y = y },
        _alive = true, _idle = (idle == nil) and true or idle,
        _hp = 400, _maxhp = 400,
        IsAlive = function(self) return self._alive end,
        GetOwner = function(self) return HOUSES[self._owner] end,
        GetKind = function(self) return self._kind end,
        GetTypeName = function(self) return self._type end,
        GetHealth = function(self) return self._hp end,
        GetMaxHealth = function(self) return self._maxhp end,
        GetPosition = function(self) return self._pos end,
        GetId = function(self) return self._id end,
        IsIdle = function(self) return self._idle end,
    }
    WORLD[#WORLD + 1] = u
    return u
end

HOUSES.P = mkHouse("P", true)
HOUSES.A = mkHouse("A", false)
local HOUSE_LIST = { HOUSES.P, HOUSES.A }

_G.House = {
    GetPlayer = function() return HOUSES.P end,
    GetCount = function() return #HOUSE_LIST end,
    GetByIndex = function(i) return HOUSE_LIST[i + 1] end,
}

_G.World = {
    GetUnits = function()
        local out = {}
        for _, u in ipairs(WORLD) do
            if u:IsAlive() and u:GetKind() ~= "building" then out[#out + 1] = u end
        end
        return out
    end,
    GetBuildings = function()
        local out = {}
        for _, u in ipairs(WORLD) do
            if u:IsAlive() and u:GetKind() == "building" then out[#out + 1] = u end
        end
        return out
    end,
}

-- === AI construction stubs ================================================
local AI_STATE = {
    buildable = {}, -- house name -> array of type ids
    busy = {},      -- house name -> bool
    prereq = {},    -- type id -> array of groups (array of type ids)
    orders = {},
    controls = {},
}

_G.AI = {
    SetConstructionControl = function(h, on)
        AI_STATE.controls[#AI_STATE.controls + 1] = { house = h._name, on = on }
        return false
    end,
    GetConstructionProgress = function(h)
        return {
            ok = true, busy = AI_STATE.busy[h._name] == true,
            done = false, suspended = false,
            progress = 0, buildTime = 0, type = "",
        }
    end,
    GetBuildableBuildings = function(h)
        return AI_STATE.buildable[h._name] or {}
    end,
    GetPrerequisiteGroups = function(h, t)
        return AI_STATE.prereq[t] or {}
    end,
    QueueBuilding = function(h, t)
        AI_STATE.orders[#AI_STATE.orders + 1] = { house = h._name, type = t }
        AI_STATE.busy[h._name] = true -- a queued item occupies the factory
        return true
    end,
}

local SAI = dofile("D:/Games/Red Alert 2 LuaAPI/mods/smart_ai/main.lua")

local passed, failed = 0, 0
local function T(cond, name)
    if cond then passed = passed + 1; print("PASS " .. name)
    else failed = failed + 1; print("FAIL " .. name) end
end

-- Keep house A out of surrender: barracks + war factory + construction yard.
mkUnit("A", "NACNST", "building", 50, 50)
mkUnit("A", "NAHAND", "building", 53, 50)
mkUnit("A", "NAWEAP", "building", 56, 50)

HOUSES.A._powerOut = 0
HOUSES.A._powerDrain = 100

local function runTo(target)
    for f = CURRENT_FRAME + 1, target do
        CURRENT_FRAME = f
        SAI.Update(f)
    end
end

AI_STATE.buildable.A = { "NAPOWR", "NAREFN" }

runTo(30)
T(#AI_STATE.orders == 1 and AI_STATE.orders[1].type == "NAPOWR",
    "power deficit queues a power plant first")
T(#AI_STATE.controls >= 1 and AI_STATE.controls[#AI_STATE.controls].on == true,
    "construction control refreshed for the AI house")

-- Factory busy: no new order for a full decision window.
AI_STATE.busy.A = true
AI_STATE.orders = {}
runTo(700)
T(#AI_STATE.orders == 0, "no order while the building factory is busy")

-- Idle again, power fine, refinery still missing: prerequisites list decides.
AI_STATE.busy.A = false
HOUSES.A._powerOut = 500
AI_STATE.buildable.A = { "NAREFN" }
AI_STATE.orders = {}
runTo(1100)
T(#AI_STATE.orders == 1 and AI_STATE.orders[1].type == "NAREFN",
    "next order follows the plan from the buildable (prerequisite) list")

-- Prerequisite expansion: refinery needs power, so power is built first.
AI_STATE.busy.A = false
AI_STATE.orders = {}
AI_STATE.buildable.A = { "NAPOWR" }
AI_STATE.prereq = { NAREFN = { { "NAPOWR" } } }
runTo(1500)
T(#AI_STATE.orders == 1 and AI_STATE.orders[1].type == "NAPOWR",
    "missing prerequisite is built before the target")

-- Once the power plant exists, the refinery itself is next.
mkUnit("A", "NAPOWR", "building", 58, 50)
AI_STATE.busy.A = false
AI_STATE.orders = {}
AI_STATE.buildable.A = { "NAREFN" }
runTo(1900)
T(#AI_STATE.orders == 1 and AI_STATE.orders[1].type == "NAREFN",
    "target is built once its prerequisite group is satisfied")

-- Fail-closed: an unsatisfiable prerequisite must block the target, not be
-- silently ignored (the groups=0 log bug).
AI_STATE.busy.A = false
AI_STATE.orders = {}
AI_STATE.buildable.A = { "NAREFN" }
AI_STATE.prereq = { NAREFN = { { "GATECH" } } }
runTo(2300)
T(#AI_STATE.orders == 0, "unsatisfiable prerequisite blocks the target")

print(string.format("build director harness: %d passed, %d failed", passed, failed))
if failed > 0 then os.exit(1) end
