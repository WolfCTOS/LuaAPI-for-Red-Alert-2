-- cmin_probe (0.3.0 showcase: Chrono Miner read + harvest order path).
--
-- Purpose: prove the miner surface survives the 0.3.0 API cleanup using
-- ONLY kept bindings (see / order / decide). Stat setters (`SetAmmo`,
-- `SetSpeedPercent`, ...) were removed in 0.3.0 — this probe is the living
-- counter-example: `GetAmmo`/`GetBaseSpeed`/`GetSight` stay readable and
-- `HarvestAt` still orders a real CMIN (Chrono Miner) to a cell.
--
-- Bindings used (all KEPT in 0.3.0):
--   World.GetUnits, unit:GetTypeName/GetId/GetOwner/GetHealth/GetMaxHealth,
--   unit:GetAmmo/GetSight/GetBaseSpeed/GetVeterancy, unit:GetPosition,
--   unit:GetMission, unit:GetHarvestLocation, unit:IsAlive,
--   unit:HarvestAt, Engine.PrintMessage, Engine.version
--
-- To run: keep `cmin_probe` in scripts/active_mods.txt, launch a skirmish.
-- Expect in LuaAPI.log (Allied/AI CMINs are scanned, any house):
--   [CMINPROBE] type=CMIN id=... hp=... ammo=... sight=... speed=...
--               vet=... mission=... pos=x,y harvest=x,y
--   [CMINPROBE] HarvestAt(...) -> ok=... result=...
-- Remove the id from active_mods.txt to stop the probe.

local Probe = {}

local SCAN_EVERY = 60
local MAX_LOGGED = 4

local lastFrame = 0
local lastScan = -SCAN_EVERY
local ordered = {} -- unit UniqueID -> frame of our HarvestAt order

local function reset()
    ordered = {}
    lastScan = -SCAN_EVERY
end

local function safe(fn, self, ...)
    if type(fn) ~= "function" then return false, nil end
    return pcall(fn, self, ...)
end

local function fmtPos(pos)
    if type(pos) == "table" and pos.x ~= nil and pos.y ~= nil then
        return string.format("%s,%s", tostring(pos.x), tostring(pos.y))
    end
    return "nil"
end

function Probe.Update(frame)
    -- New match (frame counter restarted): forget previous orders.
    if frame < lastFrame then reset() end
    lastFrame = frame

    if frame - lastScan < SCAN_EVERY then return end
    lastScan = frame

    local okUnits, units = pcall(World.GetUnits)
    if not okUnits or type(units) ~= "table" then return end

    local logged = 0
    for _, u in ipairs(units) do
        if logged >= MAX_LOGGED then break end

        local okType, typeName = safe(u.GetTypeName, u)
        if okType and typeName == "CMIN" then
            local _, alive    = safe(u.IsAlive, u)
            local _, hp       = safe(u.GetHealth, u)
            local _, maxHp    = safe(u.GetMaxHealth, u)
            local _, ammo     = safe(u.GetAmmo, u)
            local _, sight    = safe(u.GetSight, u)
            local _, speed    = safe(u.GetBaseSpeed, u)
            local _, vet      = safe(u.GetVeterancy, u)
            local _, mission  = safe(u.GetMission, u)
            local _, pos      = safe(u.GetPosition, u)
            local _, harvest  = safe(u.GetHarvestLocation, u)
            local _, owner    = safe(u.GetOwner, u)
            local ownerName   = "?"
            if owner then
                local okN, n = safe(owner.GetName, owner)
                if okN and n then ownerName = tostring(n) end
            end

            local msg = string.format(
                "[CMINPROBE] type=%s id=%s owner=%s alive=%s hp=%s/%s ammo=%s sight=%s speed=%s vet=%s mission=%s pos=%s harvest=%s ver=%s",
                tostring(typeName), tostring(u:GetId()), ownerName,
                tostring(alive), tostring(hp), tostring(maxHp),
                tostring(ammo), tostring(sight), tostring(speed),
                tostring(vet), tostring(mission), fmtPos(pos),
                fmtPos(harvest), tostring(Engine.version))
            print("[LuaAPI] " .. msg)

            -- One showcase order per miner: harvest a few cells east.
            local id = u:GetId()
            if alive and ordered[id] == nil
                and type(pos) == "table" and pos.x ~= nil then
                local okOrder, res = safe(u.HarvestAt, u, pos.x + 3, pos.y)
                ordered[id] = frame
                local omsg = string.format(
                    "[CMINPROBE] HarvestAt(%s,%s) -> ok=%s result=%s",
                    tostring(pos.x + 3), tostring(pos.y),
                    tostring(okOrder), tostring(res))
                print("[LuaAPI] " .. omsg)
                Engine.PrintMessage(omsg)
            end

            logged = logged + 1
        end
    end
end

return Probe
