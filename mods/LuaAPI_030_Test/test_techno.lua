local C = require("mods.LuaAPI_030_Test.test_common")

local M = { fixed_done = false, done = false, t07_state = nil, t07_phase = "wait_ready", t07_next_check = nil }

local function find_transport_with_passengers()
  if not World or not World.GetUnits then return nil, 0 end
  local ok, units = pcall(function() return World.GetUnits() end)
  if not ok or type(units) ~= "table" then return nil, 0 end
  local best, bestN = nil, -1
  for _, u in ipairs(units) do
    pcall(function()
      if u.GetPassengerCount then
        local n = tonumber(u:GetPassengerCount()) or 0
        if n > bestN then best, bestN = u, n end
      end
    end)
  end
  return best, bestN
end

local function find_foot_with_chrono(player)
  if not World or not World.GetUnits then return nil, "World.GetUnits unavailable" end
  local ok, units = pcall(function() return World.GetUnits() end)
  if not ok or type(units) ~= "table" then return nil, "World.GetUnits failed" end
  for _, u in ipairs(units) do
    local candidate = nil
    pcall(function()
      if player then
        local owner = u:GetOwner()
        if owner ~= player then return end
      end
      local kind = u.GetKind and u:GetKind() or ""
      if kind == "unit" or kind == "infantry" or kind == "aircraft" then
        if type(u.ChronoWarpTo) == "function" then
          candidate = u
        end
      end
    end)
    if candidate then return candidate, nil end
  end
  return nil, "no player-owned foot techno with ChronoWarpTo method found"
end

local function run_t02_t04(ctx)
  for _, spec in ipairs({
    {"T02", "obj:GetPassengerCount()", "Passenger count on transport (empty/loaded/unloaded)"},
    {"T03", "obj:GetPassengers()", "Passenger enumeration/list correspondence/safety"},
    {"T04", "obj:HealPassengers(amount)", "Heal passengers amount/cap/multi-passenger"},
  }) do
    C.start(spec[1], spec[2], spec[3])
  end

  local tr, n = find_transport_with_passengers()
  if not tr then
    C.inconclusive("T02", "No transport-like techno found via scan")
    C.inconclusive("T03", "No transport-like techno found via scan")
    C.inconclusive("T04", "No transport-like techno found via scan")
    return
  end

  local tname = "?"
  pcall(function() tname = tr:GetTypeName() or "?" end)
  C.add_evidence("T02", string.format("candidate transport type=%s passenger_count=%s", tostring(tname), tostring(n)))
  C.add_evidence("T03", string.format("candidate transport type=%s passenger_count=%s", tostring(tname), tostring(n)))
  C.add_evidence("T04", string.format("candidate transport type=%s passenger_count=%s", tostring(tname), tostring(n)))

  -- T02: verify count is numeric and consistent with GetPassengers length at scan time.
  C.safe_call("T02", function()
    local okCount, cnt = pcall(function() return tr:GetPassengerCount() end)
    local okList, list = pcall(function() return tr:GetPassengers() end)
    C.add_evidence("T02", string.format("GetPassengerCount ok=%s value=%s type=%s", tostring(okCount), tostring(cnt), type(cnt)))
    if not okCount or type(cnt) ~= "number" then
      C.fail("T02", "GetPassengerCount failed or did not return number")
      return
    end
    if okList and type(list) == "table" then
      C.add_evidence("T02", string.format("GetPassengers length=%d (cross-check at same moment)", #list))
      if cnt == #list then
        if cnt == 0 then
          C.inconclusive("T02", "Transport empty (count==0==list length). Need loaded/unloaded scenario to fully verify transitions.")
        else
          C.pass("T02", "GetPassengerCount matches GetPassengers length (>0) at scan time. Unload transition requires manual scenario.")
        end
      else
        C.fail("T02", string.format("Mismatch: GetPassengerCount=%s but #GetPassengers=%d", tostring(cnt), #list))
      end
    else
      C.inconclusive("T02", "Count readable but GetPassengers unavailable for cross-check")
    end
  end)

  -- T03: inspect returned list if non-empty; verify object usability.
  C.safe_call("T03", function()
    local okList, list = pcall(function() return tr:GetPassengers() end)
    if not okList or type(list) ~= "table" then
      C.fail("T03", "GetPassengers failed or did not return table")
      return
    end
    C.add_evidence("T03", string.format("list_type=%s count=%d", type(list), #list))
    if #list == 0 then
      C.inconclusive("T03", "No passengers in selected transport; cannot verify list contents/safety. Requires loaded transport.")
      return
    end
    local readable = 0
    for i, p in ipairs(list) do
      local okRead, tn, hp = pcall(function()
        return (p.GetTypeName and p:GetTypeName() or nil), (p.GetHealth and p:GetHealth() or nil)
      end)
      local aliveState = "n/a"
      pcall(function() if p.IsAlive then aliveState = tostring(p:IsAlive()) end end)
      C.add_evidence("T03", string.format("passenger[%d] readable=%s type=%s hp=%s IsAlive=%s", i, tostring(okRead), tostring(tn), tostring(hp), aliveState))
      if okRead then readable = readable + 1 end
    end
    if readable == #list then
      C.pass("T03", string.format("All %d passenger entries readable (TypeName/Health calls ok). Limbo IsAlive semantics expected; unload transition needs manual check.", #list))
    else
      C.fail("T03", string.format("Only %d/%d passenger entries readable", readable, #list))
    end
  end)

  -- T04: attempt small heal; verify numeric return and HP delta where observable.
  C.safe_call("T04", function()
    local okList, list = pcall(function() return tr:GetPassengers() end)
    if not okList or type(list) ~= "table" or #list == 0 then
      C.inconclusive("T04", "No passengers available to heal; requires transport with passengers (ideally damaged).")
      return
    end
    local before = {}
    for i, p in ipairs(list) do
      local hp, mhp = nil, nil
      pcall(function() hp = p:GetHealth(); mhp = p:GetMaxHealth() end)
      before[i] = {hp=hp, mhp=mhp}
      C.add_evidence("T04", string.format("before[%d] hp=%s max=%s", i, tostring(hp), tostring(mhp)))
    end
    local amount = 10
    local okHeal, healed = pcall(function() return tr:HealPassengers(amount) end)
    C.add_evidence("T04", string.format("HealPassengers(%d) ok=%s returned=%s", amount, tostring(okHeal), tostring(healed)))
    if not okHeal or type(healed) ~= "number" then
      C.fail("T04", "HealPassengers failed or did not return number")
      return
    end
    local after = {}
    for i, p in ipairs(list) do
      local hp, mhp = nil, nil
      pcall(function() hp = p:GetHealth(); mhp = p:GetMaxHealth() end)
      after[i] = {hp=hp, mhp=mhp}
      C.add_evidence("T04", string.format("after[%d] hp=%s max=%s", i, tostring(hp), tostring(mhp)))
    end
    local allFull = true
    for i=1,#list do
      local b,a = before[i], after[i]
      if not (b.hp and b.mhp and a.hp and a.mhp) then allFull = false end
      if b.hp and b.mhp and b.hp < b.mhp then allFull = false end
      if a.hp and a.mhp and a.hp > a.mhp then
        C.fail("T04", "Passenger HP exceeded MaxHealth after heal")
        return
      end
    end
    if healed == 0 and allFull then
      C.inconclusive("T04", "HealPassengers returned 0 and all observed passengers were at full HP; cannot prove healing delta/cap behavior. Need damaged passengers.")
    elseif healed >= 0 then
      C.inconclusive("T04", "Call succeeded with numeric result and HPs stayed within bounds; full amount/cap/multi-passenger proof requires controlled damaged-passenger scenario.")
    else
      C.fail("T04", "HealPassengers returned negative value")
    end
  end)
end

-- T05 and T06 have no check in this harness. Report them explicitly in the
-- same START/RESULT format as other tests so fixed phase cannot fail on a nil call
-- and the summary still accounts for every registered test ID.
local function run_t05_t06()
  local specs = {
    { "T05", "", "not implemented in this harness" },
    { "T06", "", "not implemented in this harness" },
  }
  for _, spec in ipairs(specs) do
    local id = spec[1]
    local r = C.start(id, spec[2], spec[3])
    if not r.finished then
      C.finish(id, "NOT_IMPLEMENTED", "No check defined for this test ID")
    end
  end
end

local function run_t07_start(frame, ready)
  local id = "T07"
  local r = C.start(id, "obj:ChronoWarpTo(cellX, cellY)", "Chrono warp move/coordinates/invalid coords behavior")
  C.add_evidence(id, "launch_frame=" .. tostring(frame))
  if r.finished then
    M.t07_phase = "done"
    return
  end

  C.safe_call(id, function()
    local player = C.get_player_house()
    local u, reason = find_foot_with_chrono(player)
    if not u then
      C.inconclusive(id, "Cannot auto-select chrono-capable foot unit: " .. tostring(reason) .. ". Manual test: call ChronoWarpTo on Chrono Miner/Chrono Legionnaire.")
      M.t07_phase = "done"
      return
    end
    local bx, by = C.cell_of(u)
    local tn = "?"
    local uid = "?"
    pcall(function() tn = u:GetTypeName() or "?"; uid = tostring(u:GetId()) end)
    C.add_evidence(id, string.format("selected unit type=%s id=%s at (%s,%s)", tostring(tn), uid, tostring(bx), tostring(by)))
    C.add_evidence(id, string.format("readiness anchor=(%s,%s) source=player unit: %s", tostring(ready.x), tostring(ready.y), tostring(ready.type)))
    if not bx or not by then
      C.inconclusive(id, "Selected unit has no readable position")
      M.t07_phase = "done"
      return
    end
    local tx, ty = bx + 4, by + 1
    local okW, ret = pcall(function() return u:ChronoWarpTo(tx, ty) end)
    C.add_evidence(id, string.format("ChronoWarpTo(%d,%d) ok=%s returned=%s", tx, ty, tostring(okW), tostring(ret)))
    if not okW then
      C.fail(id, "ChronoWarpTo raised Lua error")
      M.t07_phase = "done"
      return
    end
    -- Defer position verification to later frame because warp may be processed asynchronously.
    M.t07_state = {unit=u, tx=tx, ty=ty, wait=0, ret=ret}
    M.t07_phase = "post_check"
  end)
end

local function run_t07_post_check()
  local id = "T07"
  if M.t07_phase ~= "post_check" or not M.t07_state then return end
  M.t07_state.wait = (M.t07_state.wait or 0) + 1
  if M.t07_state.wait < 30 then return end -- ~0.5s at 60fps logical pacing; best-effort

  C.safe_call(id, function()
    local u = M.t07_state.unit
    local tx, ty = M.t07_state.tx, M.t07_state.ty
    local x, y = C.cell_of(u)
    C.add_evidence(id, string.format("post-check position=(%s,%s) target=(%d,%d) initial_return=%s", tostring(x), tostring(y), tx, ty, tostring(M.t07_state.ret)))
    -- Invalid coords safety probe (far outside typical map; engine should refuse/return false; must not error).
    local okBad, retBad = pcall(function() return u:ChronoWarpTo(9999, 9999) end)
    C.add_evidence(id, string.format("invalid_coords call ok=%s returned=%s", tostring(okBad), tostring(retBad)))
    if not okBad then
      C.fail(id, "ChronoWarpTo with extreme coords raised Lua error")
      M.t07_phase = "done"
      M.t07_state = nil
      return
    end
    if M.t07_state.ret == true and x == tx and y == ty then
      C.pass(id, "ChronoWarpTo returned true and unit reached target cell after delay; extreme-coords call did not error.")
    elseif M.t07_state.ret == true then
      C.inconclusive(id, "ChronoWarpTo returned true but target-cell match not confirmed after delay (warp may be in progress/refused by engine state/pathing). Manual verification required.")
    elseif M.t07_state.ret == false then
      C.inconclusive(id, "ChronoWarpTo returned false for selected unit/target (engine may refuse based on unit state/teleport capability/target). Invalid-coords call was safe.")
    else
      C.inconclusive(id, "ChronoWarpTo returned non-boolean/unknown result; see evidence.")
    end
    M.t07_phase = "done"
    M.t07_state = nil
  end)
end

local function run_t07_readiness(ctx, frame)
  if M.t07_phase == "done" then return end
  if M.t07_phase == "post_check" then
    run_t07_post_check()
    return
  end
  if M.t07_phase ~= "wait_ready" then return end

  local start = ctx.start_frame or 0
  local limit = 3600
  if M.t07_next_check == nil then M.t07_next_check = frame end
  if frame < M.t07_next_check and frame <= (start + limit) then return end
  M.t07_next_check = frame + 30

  local ready, info = C.probe_player_unit_with_position()
  if ready then
    run_t07_start(frame, ready)
    if M.t07_phase == "post_check" then run_t07_post_check() end
    return
  end

  if frame >= (start + limit) then
    local id = "T07"
    C.start(id, "obj:ChronoWarpTo(cellX, cellY)", "Chrono warp move/coordinates/invalid coords behavior")
    C.add_evidence(id, "launch_frame=" .. tostring(frame))
    C.add_evidence(id, C.readiness_not_ready_evidence(info))
    C.inconclusive(id, "world not ready after " .. tostring(limit) .. " frames")
    M.t07_phase = "done"
  end
end

function M.run(ctx, frame)
  if M.done then return end
  local start = ctx.start_frame or 0
  if (not M.fixed_done) and frame >= (start + 45) then
    run_t02_t04(ctx)
    run_t05_t06()
    M.fixed_done = true
  end
  -- T07 readiness-gated independently (poll every 30 frames, limit 3600 from start_frame)
  if frame >= (start + 30) or M.t07_phase ~= "wait_ready" then
    run_t07_readiness(ctx, frame)
  end
  M.done = M.fixed_done and (M.t07_phase == "done")
end

return M
