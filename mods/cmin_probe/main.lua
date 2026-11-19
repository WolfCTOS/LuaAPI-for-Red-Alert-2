local M = {}

local PREFIX = "[cmin_probe]"

-- Auto-monitor mode (no hotkeys, no unit orders): logs CMIN behavior so you can
-- observe what happens when a miner is sent to enemy territory / contested ore
-- and gets attacked (does it return to refinery / find another harvest spot on its own?).

local REFINERY_TYPES = { GAREFN = true, NAREFN = true, YAREFN = true }

-- Tuning constants
local SCAN_EVERY = 10          -- frames between status checks
local PULSE_EVERY = 120        -- frames between periodic status logs per CMIN
local ENEMY_RADIUS = 10        -- cells: nearby enemy scan radius
local MOVE_LOG_CELLS = 2       -- min position change (cells) to log a move event between pulses
local MAX_LINE_LEN = 200
local MAX_ENEMIES_IN_LOG = 5

local state = {
  initialized = false,
  last_scan_frame = -1,
  cmins = {}, -- [id] = tracker
}

local function truncate_line(s)
  s = tostring(s)
  if #s > MAX_LINE_LEN then
    return s:sub(1, MAX_LINE_LEN - 3) .. "..."
  end
  return s
end

local function emit_evidence(msg)
  print(truncate_line(PREFIX .. " EVIDENCE " .. tostring(msg)))
end

local function emit_start(tag, msg)
  local line = truncate_line(PREFIX .. " START " .. tostring(tag) .. " " .. tostring(msg))
  print(line)
  if Engine and Engine.PrintMessage then pcall(Engine.PrintMessage, line) end
end

local function emit_result(tag, msg)
  local line = truncate_line(PREFIX .. " RESULT " .. tostring(tag) .. " " .. tostring(msg))
  print(line)
  if Engine and Engine.PrintMessage then pcall(Engine.PrintMessage, line) end
end

local function safe_pos(obj)
  if not obj then return nil, "nil object" end
  local ok, pos = pcall(function() return obj:GetPosition() end)
  if not ok then return nil, "GetPosition error: " .. tostring(pos) end
  if type(pos) ~= "table" or pos.x == nil or pos.y == nil then
    return nil, "GetPosition invalid: " .. type(pos)
  end
  return { x = pos.x, y = pos.y, z = pos.z or 0 }, nil
end

local function fmt_pos(p)
  if not p then return "nil" end
  return string.format("(%s,%s)", tostring(p.x), tostring(p.y))
end

local function dist_cells(p1, p2)
  if not p1 or not p2 then return nil end
  local dx = (p1.x or 0) - (p2.x or 0)
  local dy = (p1.y or 0) - (p2.y or 0)
  return math.sqrt(dx * dx + dy * dy)
end

local function get_player()
  if not House or not House.GetPlayer then return nil, "House.GetPlayer unavailable" end
  local ok, h = pcall(House.GetPlayer)
  if not ok then return nil, "House.GetPlayer error: " .. tostring(h) end
  return h, nil
end

local function get_type_name(obj)
  if not obj or not obj.GetTypeName then return nil end
  local ok, tn = pcall(function() return obj:GetTypeName() end)
  if not ok then return nil end
  return tn
end

local function get_id(obj)
  if not obj or not obj.GetId then return nil end
  local ok, id = pcall(function() return obj:GetId() end)
  if not ok then return nil end
  return id
end

local function get_owner(obj)
  if not obj or not obj.GetOwner then return nil end
  local ok, o = pcall(function() return obj:GetOwner() end)
  if not ok then return nil end
  return o
end

local function same_house(a, b)
  if not a or not b then return false end
  if a == b then return true end
  local ida, idb = get_id(a), get_id(b)
  if ida and idb and ida == idb then return true end
  return false
end

local function is_alive_techno(obj)
  if not obj then return false end
  local ok, alive = pcall(function() return obj.IsAlive and obj:IsAlive() end)
  if ok and alive == true then return true end
  local tn = get_type_name(obj)
  return type(tn) == "string"
end

local function collect_own_cmins(player)
  local out = {}
  if not (World and World.GetUnits) then return out, "World.GetUnits unavailable" end
  local ok, units = pcall(World.GetUnits)
  if not ok or type(units) ~= "table" then return out, "World.GetUnits error: " .. tostring(units) end
  for _, u in ipairs(units) do
    local tn = get_type_name(u)
    if tn == "CMIN" then
      local owner = get_owner(u)
      if same_house(owner, player) and is_alive_techno(u) then
        out[#out + 1] = u
      end
    end
  end
  return out, nil
end

local function collect_own_refineries(player)
  local out = {}
  if not (World and World.GetBuildings) then return out, "World.GetBuildings unavailable" end
  local ok, blds = pcall(World.GetBuildings)
  if not ok or type(blds) ~= "table" then return out, "World.GetBuildings error: " .. tostring(blds) end
  for _, b in ipairs(blds) do
    local tn = get_type_name(b)
    if tn and REFINERY_TYPES[tn] then
      local owner = get_owner(b)
      if same_house(owner, player) and is_alive_techno(b) then
        out[#out + 1] = b
      end
    end
  end
  return out, nil
end

local function find_nearest_refinery(player, from_pos)
  local refs, err = collect_own_refineries(player)
  if err then return nil, nil, err end
  local best_d, best_tn = nil, nil
  for _, b in ipairs(refs) do
    local p = safe_pos(b)
    if p then
      local d = dist_cells(from_pos, p)
      if d and (not best_d or d < best_d) then
        best_d, best_tn = d, get_type_name(b)
      end
    end
  end
  if not best_d then return nil, nil, "no own refinery (GAREFN/NAREFN/YAREFN) found" end
  return best_d, best_tn, nil
end

local function harvest_loc_str(cmin)
  local ok, hl = pcall(function() return cmin:GetHarvestLocation() end)
  if not ok then return "err:" .. tostring(hl) end
  if type(hl) == "table" then return fmt_pos(hl) end
  return tostring(hl)
end

local function get_health(cmin)
  local ok, hv = pcall(function() return cmin:GetHealth() end)
  if not ok then return nil, tostring(hv) end
  return hv, nil
end

local function get_mission(cmin)
  local ok, mv = pcall(function() return cmin:GetMission() end)
  if not ok then return "err" end
  return tostring(mv)
end

local function scan_enemies(player, cmin, cpos, cid)
  local enemies = {}
  local targeters = 0
  local scan_err = nil
  if cpos and World and World.GetUnitsInRadius then
    local okR, list = pcall(function() return World.GetUnitsInRadius(cpos.x, cpos.y, ENEMY_RADIUS) end)
    if okR and type(list) == "table" then
      for _, u in ipairs(list) do
        local uid = get_id(u)
        if uid and uid ~= cid and is_alive_techno(u) then
          local owner = get_owner(u)
          local is_enemy = false
          if owner and player and owner ~= player then
            local okAl, allied = pcall(function() return player:IsAlliedWith(owner) end)
            if okAl then is_enemy = (allied == false) else is_enemy = true end
          elseif owner == nil and player ~= nil then
            is_enemy = false
          end
          if is_enemy then
            local tn = get_type_name(u) or "?"
            local targets_cmin = false
            local okT, tgt = pcall(function() return u:GetTarget() end)
            if okT and tgt and get_id(tgt) == cid then
              targets_cmin = true
              targeters = targeters + 1
            end
            enemies[#enemies + 1] = tn .. "#" .. tostring(uid) .. (targets_cmin and "!" or "")
          end
        end
      end
    else
      scan_err = tostring(list)
    end
  elseif not cpos then
    scan_err = "no pos"
  else
    scan_err = "GetUnitsInRadius unavailable"
  end
  return enemies, targeters, scan_err
end

local function fmt_enemies(enemies)
  local shown = {}
  for i = 1, math.min(#enemies, MAX_ENEMIES_IN_LOG) do shown[#shown + 1] = enemies[i] end
  local s = (#shown > 0) and table.concat(shown, ",") or "none"
  if #enemies > MAX_ENEMIES_IN_LOG then s = s .. ",+" .. tostring(#enemies - MAX_ENEMIES_IN_LOG) end
  return s
end

local function ensure_tracker(id, frame, pos, hp, hl, ref_d, enemies_n, targeters)
  local t = {
    id = id,
    last_pos = pos,
    last_hp = hp,
    last_hl = hl,
    last_ref_d = ref_d,
    last_enemies_n = enemies_n or 0,
    last_targeters = targeters or 0,
    last_pulse = frame,
    last_move_log_pos = pos,
    under_attack = false,
  }
  state.cmins[id] = t
  return t
end

local function handle_cmin(frame, player, cmin)
  local cid = get_id(cmin)
  if not cid then return end
  local pos = select(1, safe_pos(cmin))
  local hp = select(1, get_health(cmin))
  local hl = harvest_loc_str(cmin)
  local mission = get_mission(cmin)
  local ref_d, ref_tn = nil, nil
  if pos then ref_d, ref_tn = find_nearest_refinery(player, pos) end
  local enemies, targeters, scan_err = scan_enemies(player, cmin, pos, cid)

  local t = state.cmins[cid]
  if not t then
    t = ensure_tracker(cid, frame, pos, hp, hl, ref_d, #enemies, targeters)
    emit_evidence(string.format("TRACK id=%s seen f=%d pos=%s hp=%s hl=%s ref=%s d_ref=%s mis=%s en=%d tgt=%d",
      tostring(cid), frame, fmt_pos(pos), tostring(hp), tostring(hl),
      tostring(ref_tn), ref_d and string.format("%.1f", ref_d) or "?", tostring(mission), #enemies, targeters))
    return
  end

  local reasons = {}
  if hp ~= nil and t.last_hp ~= nil and hp < t.last_hp then
    reasons[#reasons + 1] = "hp_down:" .. tostring(t.last_hp) .. "->" .. tostring(hp)
    t.under_attack = true
  elseif hp ~= nil and t.last_hp ~= nil and hp > t.last_hp then
    reasons[#reasons + 1] = "hp_up:" .. tostring(t.last_hp) .. "->" .. tostring(hp)
  end
  if targeters > 0 and (t.last_targeters or 0) == 0 then
    reasons[#reasons + 1] = "targeted"
    t.under_attack = true
  elseif targeters == 0 and (t.last_targeters or 0) > 0 then
    reasons[#reasons + 1] = "not_targeted"
  end
  if #enemies > 0 and (t.last_enemies_n or 0) == 0 then
    reasons[#reasons + 1] = "enemies_near"
  elseif #enemies == 0 and (t.last_enemies_n or 0) > 0 then
    reasons[#reasons + 1] = "enemies_clear"
    if targeters == 0 then t.under_attack = false end
  end
  if hl ~= t.last_hl then
    reasons[#reasons + 1] = "hl:" .. tostring(t.last_hl) .. "->" .. tostring(hl)
  end

  local moved = dist_cells(pos, t.last_move_log_pos)
  if moved and moved >= MOVE_LOG_CELLS then
    reasons[#reasons + 1] = string.format("moved:%.1f", moved)
    t.last_move_log_pos = pos
  end

  local pulse = (frame - t.last_pulse) >= PULSE_EVERY
  if pulse then reasons[#reasons + 1] = "pulse" end

  if #reasons > 0 then
    if pulse and #reasons > 1 then
      for i = #reasons, 1, -1 do if reasons[i] == "pulse" then table.remove(reasons, i) end end
    end
    local reason_str = table.concat(reasons, ",")
    local errpart = scan_err and (" scan_err=" .. tostring(scan_err)) or ""
    emit_evidence(string.format("CMIN id=%s f=%d pos=%s hp=%s hl=%s ref=%s d_ref=%s mis=%s en=%d[%s] tgt=%d r=%s%s",
      tostring(cid), frame, fmt_pos(pos), tostring(hp), tostring(hl),
      tostring(ref_tn), ref_d and string.format("%.1f", ref_d) or "?", tostring(mission),
      #enemies, fmt_enemies(enemies), targeters, reason_str, errpart))
    t.last_pulse = frame
  end

  t.last_pos = pos
  t.last_hp = hp
  t.last_hl = hl
  t.last_ref_d = ref_d
  t.last_enemies_n = #enemies
  t.last_targeters = targeters
end

local function mark_missing(frame, seen)
  for id, _ in pairs(state.cmins) do
    if not seen[id] then
      emit_evidence(string.format("CMIN id=%s f=%d missing (dead/left/unknown)", tostring(id), frame))
      state.cmins[id] = nil
    end
  end
end

function M.Update(frame)
  local ok, err = pcall(function()
    if not state.initialized then
      state.initialized = true
      emit_start("INIT", "auto-monitor f=" .. tostring(frame) .. " (no hotkeys, no orders)")
      emit_evidence("INIT mode=auto scan_every=" .. tostring(SCAN_EVERY) .. "f pulse=" .. tostring(PULSE_EVERY) .. "f radius=" .. tostring(ENEMY_RADIUS))
      emit_result("INIT", "OK monitoring owned CMIN; send CMIN to mine and watch log")
    end

    if state.last_scan_frame >= 0 and (frame - state.last_scan_frame) < SCAN_EVERY then
      return
    end
    state.last_scan_frame = frame

    local player = get_player()
    if not player then
      if (frame % (PULSE_EVERY * 5)) == 0 then
        emit_evidence("SCAN f=" .. tostring(frame) .. " no player")
      end
      return
    end

    local cmins = collect_own_cmins(player)
    local seen = {}
    for _, c in ipairs(cmins) do
      local cid = get_id(c)
      if cid then
        seen[cid] = true
        handle_cmin(frame, player, c)
      end
    end
    mark_missing(frame, seen)
  end)
  if not ok then
    emit_result("ERR", "lua error: " .. tostring(err))
  end
end

return M
