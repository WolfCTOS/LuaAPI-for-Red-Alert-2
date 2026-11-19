local C = require("mods.LuaAPI_030_Test.test_common")

local M = {}
M.done = false
M.state = "wait_ready" -- wait_ready -> done
M.next_check = nil

local function count_player_infantry_near(player, typeName, cx, cy, radius, seenIds)
  if not World or not World.GetUnits then return 0, {} end
  local ok, units = pcall(function() return World.GetUnits() end)
  if not ok or type(units) ~= "table" then return 0, {} end
  local found = {}
  local n = 0
  for _, u in ipairs(units) do
    local okUse = pcall(function()
      if u.GetKind and u:GetKind() ~= "infantry" then return end
      local tn = u.GetTypeName and u:GetTypeName() or nil
      if tn ~= typeName then return end
      local owner = u.GetOwner and u:GetOwner() or nil
      if owner ~= player then return end
      local id = u.GetId and u:GetId() or nil
      if id and seenIds and seenIds[id] then return end
      local pos = u.GetPosition and u:GetPosition() or nil
      if type(pos) ~= "table" then return end
      local dx = (pos.x or 0) - cx
      local dy = (pos.y or 0) - cy
      if dx*dx + dy*dy <= radius*radius then
        n = n + 1
        if id then found[id] = true end
      end
    end)
    if not okUse then end
  end
  return n, found
end

local function run_t01(frame, ready)
  local id = "T01"
  local r = C.start(id, "house:SpawnInfantry(typeId, count?, x, y)", "Spawn infantry: count/coords/owner/error behavior")
  C.add_evidence(id, "launch_frame=" .. tostring(frame))
  if r.finished then M.done = true; return end

  C.safe_call(id, function()
    local player = C.get_player_house()
    if not player then
      C.inconclusive(id, "House.GetPlayer() unavailable; cannot verify owner/creation")
      M.done = true; return
    end

    local ax, ay, asrc = ready.x, ready.y, "player unit (readiness): " .. tostring(ready.type)
    C.add_evidence(id, string.format("anchor=(%s,%s) source=%s", tostring(ax), tostring(ay), tostring(asrc)))

    -- Offset away from anchor to reduce collisions with existing units/buildings.
    local baseX, baseY = ax + 3, ay + 3
    C.add_evidence(id, string.format("spawn_base=(%d,%d)", baseX, baseY))

    if type(player.SpawnInfantry) ~= "function" then
      C.fail(id, "house:SpawnInfantry method not found on player house userdata")
      M.done = true; return
    end

    local typeId = "E1"
    local before1 = count_player_infantry_near(player, typeId, baseX, baseY, 6, nil)
    C.add_evidence(id, string.format("before_case1 matching E1 near base: %d", before1))

    local ok1, created1 = pcall(function() return player:SpawnInfantry(typeId, 1, baseX, baseY) end)
    C.add_evidence(id, string.format("case1 call ok=%s returned=%s", tostring(ok1), tostring(created1)))
    if not ok1 then
      C.fail(id, "SpawnInfantry(1) raised Lua error")
      M.done = true; return
    end

    -- Multi-spawn case at nearby offset.
    local mx, my = baseX + 4, baseY
    local okN, createdN = pcall(function() return player:SpawnInfantry(typeId, 3, mx, my) end)
    C.add_evidence(id, string.format("case2 call ok=%s returned=%s at (%d,%d)", tostring(okN), tostring(createdN), mx, my))
    if not okN then
      C.fail(id, "SpawnInfantry(3) raised Lua error")
      M.done = true; return
    end

    -- Invalid typeId behavior (safe call). Expected by source: returns 0 and logs warning.
    local okBad, createdBad = pcall(function() return player:SpawnInfantry("___NOT_A_REAL_INF___", 1, baseX, baseY + 4) end)
    C.add_evidence(id, string.format("invalid_type call ok=%s returned=%s", tostring(okBad), tostring(createdBad)))
    if not okBad then
      C.fail(id, "SpawnInfantry(invalid type) raised Lua error")
      M.done = true; return
    end

    -- Post-check scan (same tick). Engine may not reflect objects identically in all contexts; treat as evidence not sole truth.
    local after1 = count_player_infantry_near(player, typeId, baseX, baseY, 6, nil)
    local afterN = count_player_infantry_near(player, typeId, mx, my, 6, nil)
    C.add_evidence(id, string.format("after scan matching E1 near case1=%d near case2=%d", after1, afterN))

    local checks_ok = true
    local reasons = {}
    if tonumber(created1) ~= 1 then checks_ok = false; reasons[#reasons+1] = "case1 returned ~= 1" end
    if tonumber(createdN) ~= 3 then checks_ok = false; reasons[#reasons+1] = "case2 returned ~= 3" end
    if tonumber(createdBad) ~= 0 then checks_ok = false; reasons[#reasons+1] = "invalid typeId returned ~= 0" end

    if checks_ok then
      local note = string.format("Returned counts match (1,3,0). Post-scan counts near areas: %d/%d (best-effort, same tick). Owner assumed by house call; verify in-game visually/logs.", after1, afterN)
      C.pass(id, note)
    else
      C.fail(id, table.concat(reasons, "; "))
    end
  end)

  M.done = true
end

function M.run(ctx, frame)
  if M.done then return end
  if M.state ~= "wait_ready" then M.done = true; return end

  local start = ctx.start_frame or 0
  local limit = 3600
  if M.next_check == nil then M.next_check = frame end
  if frame < M.next_check and frame <= (start + limit) then return end
  M.next_check = frame + 30

  local ready, info = C.probe_player_unit_with_position()
  if ready then
    run_t01(frame, ready)
    M.state = "done"
    return
  end

  if frame >= (start + limit) then
    local id = "T01"
    C.start(id, "house:SpawnInfantry(typeId, count?, x, y)", "Spawn infantry: count/coords/owner/error behavior")
    C.add_evidence(id, "launch_frame=" .. tostring(frame))
    C.add_evidence(id, C.readiness_not_ready_evidence(info))
    C.inconclusive(id, "world not ready after " .. tostring(limit) .. " frames")
    M.done = true
    M.state = "done"
  end
end

return M
