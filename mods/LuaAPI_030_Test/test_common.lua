local M = {}

M.MOD_ID = "LuaAPI_030_Test"
M.LOG_PREFIX = "[LuaAPI_030_Test]"

local STATUS = {
  PASS = "PASS",
  FAIL = "FAIL",
  INCONCLUSIVE = "INCONCLUSIVE",
  NOT_TESTED = "NOT_TESTED",
  RUNNING = "RUNNING",
}
M.STATUS = STATUS

M.results = {}
M.order = {}

function M.log(msg)
  local line = string.format("%s %s", M.LOG_PREFIX, tostring(msg))
  if Engine and Engine.PrintMessage then
    pcall(Engine.PrintMessage, line)
  end
  print(line)
end

function M.ensure(id, api, feature)
  if not M.results[id] then
    M.results[id] = {
      id = id,
      api = api or "",
      feature = feature or "",
      status = STATUS.NOT_TESTED,
      evidence = {},
      notes = "",
      started = false,
      finished = false,
    }
    table.insert(M.order, id)
  end
  return M.results[id]
end

function M.add_evidence(id, msg)
  local r = M.results[id]
  if not r then return end
  r.evidence[#r.evidence + 1] = tostring(msg)
  M.log(string.format("[%s][EVIDENCE] %s", id, tostring(msg)))
end

function M.start(id, api, feature)
  local r = M.ensure(id, api, feature)
  r.api = api or r.api
  r.feature = feature or r.feature
  if r.finished then return r end
  if not r.started then
    r.started = true
    r.status = STATUS.RUNNING
    M.log(string.format("[%s] START api=%s feature=%s", id, r.api, r.feature))
  end
  return r
end

function M.finish(id, status, notes)
  local r = M.results[id]
  if not r then return end
  r.finished = true
  r.status = status or STATUS.INCONCLUSIVE
  if notes and notes ~= "" then
    r.notes = tostring(notes)
  end
  M.log(string.format("[%s] RESULT=%s notes=%s", id, r.status, r.notes))
  return r
end

function M.fail(id, notes) return M.finish(id, STATUS.FAIL, notes) end
function M.pass(id, notes) return M.finish(id, STATUS.PASS, notes) end
function M.inconclusive(id, notes) return M.finish(id, STATUS.INCONCLUSIVE, notes) end

function M.safe_call(id, fn)
  local ok, err = pcall(fn)
  if not ok then
    M.add_evidence(id, "Lua error: " .. tostring(err))
    M.fail(id, "Lua error during test execution")
    return false, err
  end
  return true
end

function M.summary()
  local counts = { PASS=0, FAIL=0, INCONCLUSIVE=0, NOT_TESTED=0, RUNNING=0 }
  for _, id in ipairs(M.order) do
    local s = M.results[id].status
    counts[s] = (counts[s] or 0) + 1
  end
  M.log(string.format("[SUMMARY] PASS=%d FAIL=%d INCONCLUSIVE=%d RUNNING=%d NOT_TESTED=%d",
    counts.PASS or 0, counts.FAIL or 0, counts.INCONCLUSIVE or 0, counts.RUNNING or 0, counts.NOT_TESTED or 0))
  for _, id in ipairs(M.order) do
    local r = M.results[id]
    M.log(string.format("[SUMMARY][%s] status=%s notes=%s", r.id, r.status, r.notes or ""))
  end
end

function M.get_player_house()
  if not House or not House.GetPlayer then return nil end
  local ok, h = pcall(function() return House.GetPlayer() end)
  if not ok then return nil end
  return h
end

function M.cell_of(obj)
  if not obj or not obj.GetPosition then return nil end
  local ok, pos = pcall(function() return obj:GetPosition() end)
  if not ok or type(pos) ~= "table" then return nil end
  return pos.x, pos.y, pos.z
end

function M.is_valid_techno(obj)
  if not obj then return false end
  local ok, alive = pcall(function() return obj.IsAlive and obj:IsAlive() end)
  if ok and alive then return true end
  -- limboed passengers are expected to report IsAlive false but still be usable for reads
  local ok2, tn = pcall(function() return obj.GetTypeName and obj:GetTypeName() end)
  return ok2 and type(tn) == "string"
end

function M.find_anchor_cell()
  local player = M.get_player_house()
  if not player then return nil, "no player house" end
  -- Prefer a player-owned unit position, then building/techno scan fallback.
  if World and World.GetUnits then
    local ok, units = pcall(function() return World.GetUnits() end)
    if ok and type(units) == "table" then
      for _, u in ipairs(units) do
        local ok2, owner = pcall(function() return u:GetOwner() end)
        if ok2 and owner == player then
          local x,y = M.cell_of(u)
          if x and y then return x, y, "player unit" end
        end
      end
    end
  end
  if World and World.GetBuildings then
    local ok, blds = pcall(function() return World.GetBuildings() end)
    if ok and type(blds) == "table" then
      for _, b in ipairs(blds) do
        local ok2, owner = pcall(function() return b:GetOwner() end)
        if ok2 and owner == player then
          local x,y = M.cell_of(b)
          if x and y then return x, y, "player building" end
        end
      end
    end
  end
  return nil, "no player-owned object with position found"
end

-- Readiness probe for T01/T07/T10: find a player-owned unit with readable GetPosition().
-- Returns ready_data, info where ready_data = {unit,x,y,type} or nil.
function M.probe_player_unit_with_position()
  local info = {
    player_ok = false,
    units_total = 0,
    player_units = 0,
    pos_ok = nil,
    pos_raw_type = "n/a",
    pos_sample = "n/a",
  }
  local player = M.get_player_house()
  info.player_ok = player ~= nil
  if not player then
    info.pos_sample = "House.GetPlayer()=nil"
    return nil, info
  end
  if not (World and World.GetUnits) then
    info.pos_sample = "World.GetUnits unavailable"
    return nil, info
  end
  local ok, units = pcall(function() return World.GetUnits() end)
  if not ok or type(units) ~= "table" then
    info.pos_sample = "World.GetUnits failed"
    return nil, info
  end
  info.units_total = #units
  for _, u in ipairs(units) do
    local okOwner, owner = pcall(function() return u:GetOwner() end)
    if okOwner and owner == player then
      info.player_units = info.player_units + 1
      local okPos, pos = pcall(function() return u:GetPosition() end)
      info.pos_ok = okPos
      info.pos_raw_type = type(pos)
      if okPos and type(pos) == "table" then
        info.pos_sample = string.format("ok table x=%s y=%s z=%s", tostring(pos.x), tostring(pos.y), tostring(pos.z))
        if pos.x and pos.y then
          local tname = "?"
          pcall(function() tname = u:GetTypeName() or "?" end)
          return { unit = u, x = pos.x, y = pos.y, type = tname }, info
        end
      elseif not okPos then
        info.pos_sample = "pcall error: " .. tostring(pos)
      else
        info.pos_sample = "returned " .. tostring(pos) .. " (type=" .. type(pos) .. ")"
      end
    end
  end
  if info.player_units == 0 then
    info.pos_sample = info.pos_sample .. "; no player-owned units found"
  end
  return nil, info
end

function M.readiness_not_ready_evidence(info)
  return string.format(
    "units_visible=%s player_units=%s GetPosition ok=%s type=%s sample=%s",
    tostring(info and info.units_total),
    tostring(info and info.player_units),
    tostring(info and info.pos_ok),
    tostring(info and info.pos_raw_type),
    tostring(info and info.pos_sample)
  )
end

return M
