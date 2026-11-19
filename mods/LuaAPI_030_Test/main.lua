local C = require("mods.LuaAPI_030_Test.test_common")
local HouseTests = require("mods.LuaAPI_030_Test.test_house")
local TechnoTests = require("mods.LuaAPI_030_Test.test_techno")
local VisualTests = require("mods.LuaAPI_030_Test.test_visual")

local M = {}

local state = {
  started = false,
  scheduled = false,
  start_frame = nil,
  summary_printed = false,
  visual_started = false,
  techno_fixed_started = false,
}

-- Pre-register all tests so TEST_REPORT/summary always lists T01-T10.
local function register_all()
  C.ensure("T01", "house:SpawnInfantry(typeId, count?, x, y)", "Spawn infantry creation/count/coords/owner/invalid type")
  C.ensure("T02", "obj:GetPassengerCount()", "Passenger count empty/loaded/unloaded")
  C.ensure("T03", "obj:GetPassengers()", "Passenger list/content/unload/safety")
  C.ensure("T04", "obj:HealPassengers(amount)", "Passenger healing amount/cap/multi-passenger")
  C.ensure("T07", "obj:ChronoWarpTo(cellX, cellY)", "Chrono warp destination/invalid coords")
  C.ensure("T08", "Engine.SetVeterancyBar/GetVeterancyBar/SetVeterancyBarMode/GetVeterancyBarMode", "Veterancy bar display/progress/modes/disable")
  C.ensure("T09", "Engine.SetVeterancyXpPopups/GetVeterancyXpPopups", "XP popup appearance/value/duplicates/toggle")
  C.ensure("T10", "Engine.SetCellLabel/ClearCellLabel/ClearCellLabels/GetCellLabelCount", "Cell label create/update/remove/clear/count")
end

function M.Update(frame)
  if not state.started then
    state.started = true
    state.start_frame = frame
    register_all()
    C.log("=== LuaAPI 0.3.0 isolated test mod loaded ===")
    C.log("Mod: " .. C.MOD_ID .. " | frame=" .. tostring(frame))
    C.log("NOTE: This harness prepares and runs checks; real in-game verification may require manual/visual confirmation. Do not treat absence of errors as PASS.")
  end

  -- Allow game world a moment to initialize before running world-dependent tests.
  if not state.scheduled and frame >= (state.start_frame + 30) then
    state.scheduled = true
    C.log("Scheduling T01-T10 execution (staggered)")
  end
  if not state.scheduled then return end

  -- T01: readiness-gated (player unit with readable GetPosition), poll every 30 frames, limit 3600.
  if not HouseTests.done then
    HouseTests.run(state, frame)
  end

  -- T02-T04, T05-T06: fixed schedule at +45 (unchanged). T07: readiness-gated inside TechnoTests.
  if not TechnoTests.done then
    TechnoTests.run(state, frame)
  end

  -- T08,T09: fixed schedule at +60 (unchanged). T10: readiness-gated inside VisualTests.
  if not state.visual_started and frame >= (state.start_frame + 60) then
    state.visual_started = true
    VisualTests.run(state, frame)
  elseif state.visual_started and not VisualTests.done then
    VisualTests.run(state, frame)
  end

  local all_done = HouseTests.done and TechnoTests.done and VisualTests.done
  if all_done and not state.summary_printed then
    state.summary_printed = true
    C.log("=== All scheduled tests finished (runtime). See evidence above. ===")
    C.summary()
  end
end

return M
