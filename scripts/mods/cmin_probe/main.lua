local M = {}

local PREFIX = "[cmin_probe]"

-- Auto mode (no hotkeys, no manual commands):
-- - Monitors owned Chrono Miner(s) (CMIN)
-- - When attacked, automatically orders retreat to own refinery (ChronoWarpTo if available, else MoveTo)
-- - After retreat, automatically orders harvest to a different location (best-effort, no ore map in API)
-- - Logs [cmin_probe] START/EVIDENCE/RESULT for observation

local REFINERY_TYPES = { GAREFN = true, NAREFN = true, YAREFN = true }

-- Tuning constants
local SCAN_EVERY = 10            -- frames between status checks
local PULSE_EVERY = 120          -- frames between periodic status logs per CMIN
local ENEMY_RADIUS = 10          -- cells: nearby enemy scan radius
local MOVE_LOG_CELLS = 2         -- min position change (cells) to log a move event between pulses
local ATTACK_COOLDOWN = 45       -- frames: min gap before reacting again to attack
local RETREAT_NEAR_REFINERY = 8  -- cells: considered "back near refinery"
local HARVEST_AFTER_RETREAT = 60 -- frames after retreat order before trying new harvest
local HARVEST_RETRY_EVERY = 180  -- frames between alternate harvest attempts while searching
local SAFE_RADIUS = 12           -- cells: old mining place considered safe if no enemies within this radius
local STUCK_FRAMES = 300         -- frames without movement toward old place while targeted there -> try unstick
local STUCK_DIST = 6             -- cells: consider "far from old place" for stuck detection
local WORK_RADIUS = 12           -- cells: within this distance of old place, allow normal harvesting (don't fight hl drift)
local ENFORCE_RETRY_EVERY = 60   -- frames: min gap between enforce/unstick attempts (avoid per-tick spam)
local MAX_LINE_LEN = 200
local MAX_ENEMIES_IN_LOG = 5

local HARVEST_OFFSETS = {
  {16, 0}, {-16, 0}, {0, 16}, {0, -16},
  {12, 12}, {-12, 12}, {12, -12}, {-12, -12},
  {24, 0}, {0, 24}, {-24, 0}, {0, -24},
}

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

local function pos_key(p)
  if not p then return "nil" end
  return tostring(p.x) .. "," .. tostring(p.y)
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

local function find_nearest_refinery_info(player, from_pos)
  local refs, err = collect_own_refineries(player)
  if err then return nil, err end
  local best_d, best_tn, best_pos = nil, nil, nil
  for _, b in ipairs(refs) do
    local p = safe_pos(b)
    if p then
      local d = dist_cells(from_pos, p)
      if d and (not best_d or d < best_d) then
        best_d, best_tn, best_pos = d, get_type_name(b), p
      end
    end
  end
  if not best_d then return nil, "no own refinery (GAREFN/NAREFN/YAREFN) found" end
  return { dist = best_d, type = best_tn, pos = best_pos }, nil
end

local function harvest_loc_value(cmin)
  local ok, hl = pcall(function() return cmin:GetHarvestLocation() end)
  if not ok then return nil, "err:" .. tostring(hl) end
  return hl, nil
end

local function harvest_to(cmin, x, y)
  if cmin and cmin.ForceHarvestAt then
    local ok, ret = pcall(function() return cmin:ForceHarvestAt(x, y) end)
    return ok, ret, "ForceHarvestAt"
  end
  local ok, ret = pcall(function() return cmin:HarvestAt(x, y) end)
  return ok, ret, "HarvestAt"
end

local function harvest_loc_str(cmin)
  local hl, err = harvest_loc_value(cmin)
  if err then return err end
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
            local threat = true
            local okName, hname = pcall(function() return owner:GetName() end)
            if okName and type(hname) == "string" then
              local hn = string.upper(hname)
              if hn == "NEUTRAL" or hn == "SPECIAL" or hn == "CIVILIAN" then
                threat = false
              end
            end
            local tn = get_type_name(u) or "?"
            local targets_cmin = false
            local okT, tgt = pcall(function() return u:GetTarget() end)
            if okT and tgt and get_id(tgt) == cid then
              targets_cmin = true
              targeters = targeters + 1
              threat = true
            end
            if threat then
              enemies[#enemies + 1] = tn .. "#" .. tostring(uid) .. (targets_cmin and "!" or "")
            end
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

local function is_place_safe(player, pos, cid)
  if not pos then return false, 0, "no pos" end
  if not (World and World.GetUnitsInRadius) then return false, 0, "GetUnitsInRadius unavailable" end
  local okR, list = pcall(function() return World.GetUnitsInRadius(pos.x, pos.y, SAFE_RADIUS) end)
  if not okR or type(list) ~= "table" then
    return false, 0, "scan error: " .. tostring(list)
  end
  local enemies = 0
  local names = {}
  for _, u in ipairs(list) do
    local uid = get_id(u)
    if uid and uid ~= cid and is_alive_techno(u) then
      local owner = get_owner(u)
      local is_enemy = false
      if owner and player and owner ~= player then
        local okAl, allied = pcall(function() return player:IsAlliedWith(owner) end)
        if okAl then is_enemy = (allied == false) else is_enemy = true end
      end
      if is_enemy then
        local threat = true
        local okName, hname = pcall(function() return owner:GetName() end)
        if okName and type(hname) == "string" then
          local hn = string.upper(hname)
          if hn == "NEUTRAL" or hn == "SPECIAL" or hn == "CIVILIAN" then
            threat = false
          end
        end
        if threat then
          enemies = enemies + 1
          if #names < MAX_ENEMIES_IN_LOG then
            names[#names + 1] = (get_type_name(u) or "?") .. "#" .. tostring(uid)
          end
        end
      end
    end
  end
  local summary = (#names > 0) and table.concat(names, ",") or "none"
  if enemies > #names then summary = summary .. ",+" .. tostring(enemies - #names) end
  return enemies == 0, enemies, summary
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
    last_progress_pos = pos,
    last_progress_frame = frame,
    last_d_to_return = nil,
    under_attack = false,
    last_attack_frame = -100000,
    last_react_frame = -100000,
    retreat_ordered_frame = -100000,
    pending_harvest = false,
    pending_harvest_since = 0,
    last_harvest_order_frame = -100000,
    harvest_offset_idx = 0,
    last_harvest_target = nil,
    return_target = nil,        -- old mining place to go back to when safe
    awaiting_safe_return = false,
    last_return_order_frame = -100000,
    last_safety_log_frame = -100000,
  }
  state.cmins[id] = t
  return t
end

local function order_retreat(frame, cmin, t, ref_info)
  if not ref_info or not ref_info.pos then
    emit_evidence(string.format("REACT id=%s f=%d retreat skipped: no refinery", tostring(t.id), frame))
    return false
  end
  local rx = (ref_info.pos.x or 0) + 3
  local ry = (ref_info.pos.y or 0) + 1

  local did = false
  local method = "none"
  local okC, retC = pcall(function()
    if cmin.ChronoWarpTo then return cmin:ChronoWarpTo(rx, ry) end
    return nil
  end)
  if okC and retC ~= nil then
    method = "ChronoWarpTo"
    did = (retC == true)
    emit_evidence(string.format("REACT id=%s f=%d %s(%d,%d) ok=%s ret=%s ref=%s ref_pos=%s",
      tostring(t.id), frame, method, rx, ry, tostring(okC), tostring(retC), tostring(ref_info.type), fmt_pos(ref_info.pos)))
  end
  if not did then
    local okM, retM = pcall(function() return cmin:MoveTo(rx, ry) end)
    method = "MoveTo"
    did = okM and (retM == true)
    emit_evidence(string.format("REACT id=%s f=%d %s(%d,%d) ok=%s ret=%s ref=%s ref_pos=%s",
      tostring(t.id), frame, method, rx, ry, tostring(okM), tostring(retM), tostring(ref_info.type), fmt_pos(ref_info.pos)))
  end

  t.retreat_ordered_frame = frame
  t.pending_harvest = false
  t.pending_harvest_since = 0
  t.last_react_frame = frame
  return did
end

local function remember_return_target(t, frame, hl_val, pos)
  if t.awaiting_safe_return and t.return_target then
    return false
  end
  local target = nil
  if type(hl_val) == "table" and hl_val.x ~= nil and hl_val.y ~= nil then
    target = { x = hl_val.x, y = hl_val.y }
  elseif pos then
    target = { x = pos.x, y = pos.y }
  end
  if target then
    t.return_target = target
    t.awaiting_safe_return = true
    t.last_d_to_return = dist_cells(pos, target)
    t.last_progress_frame = frame
    emit_evidence(string.format("RETURN id=%s f=%d remember old_place=%s (ask safety every tick)", tostring(t.id), frame, fmt_pos(target)))
    return true
  end
  return false
end

local function is_unloading_mission(mission)
  return mission == "Enter" or mission == "Unload"
end

local function check_return_to_old_place(frame, player, cmin, t, targeters)
  if not t.awaiting_safe_return or not t.return_target then return end
  if targeters > 0 then return end
  if t.pending_harvest then return end
  local safe, enemy_count, _ = is_place_safe(player, t.return_target, t.id)
  if safe then
    local mission = get_mission(cmin)
    if is_unloading_mission(mission) then
      return
    end
    local hl_val = select(1, harvest_loc_value(cmin))
    local cur_pos = select(1, safe_pos(cmin))
    local d_to_target = dist_cells(cur_pos, t.return_target)
    local in_area = d_to_target and d_to_target <= WORK_RADIUS
    local drifted = (pos_key(hl_val) ~= pos_key(t.return_target))
    local stuck = (not drifted)
      and d_to_target and d_to_target > STUCK_DIST
      and (frame - (t.last_progress_frame or frame)) >= STUCK_FRAMES
    local retry_due = (frame - (t.last_return_order_frame or -100000)) >= ENFORCE_RETRY_EVERY
    if not in_area and (drifted or stuck) and retry_due then
      pcall(function() if cmin.Stop then cmin:Stop() end end)
      local okH, retH, method = harvest_to(cmin, t.return_target.x, t.return_target.y)
      local tag = drifted and "enforce" or "unstick"
      emit_result("RETURN", string.format("id=%s f=%d old_place=%s safe -> %s %s ok=%s ret=%s",
        tostring(t.id), frame, fmt_pos(t.return_target), tag, tostring(method), tostring(okH), tostring(retH)))
      emit_evidence(string.format("RETURN id=%s f=%d safe=true en=%s %s %s(%d,%d) ok=%s ret=%s hl=%s pos=%s d=%s",
        tostring(t.id), frame, tostring(enemy_count), tag, tostring(method), t.return_target.x, t.return_target.y, tostring(okH), tostring(retH), fmt_pos(type(hl_val) == "table" and hl_val or nil), fmt_pos(cur_pos), d_to_target and string.format("%.1f", d_to_target) or "?"))
      t.last_return_order_frame = frame
      t.last_progress_frame = frame
      t.pending_harvest = false
      t.pending_harvest_since = 0
    end
  end
end

local function pick_new_harvest_target(t, pos, ref_info, current_hl)
  local base = nil
  if ref_info and ref_info.pos then base = ref_info.pos
  elseif pos then base = pos end
  if not base then return nil end

  local avoid = current_hl
  for i = 1, #HARVEST_OFFSETS do
    t.harvest_offset_idx = (t.harvest_offset_idx % #HARVEST_OFFSETS) + 1
    local off = HARVEST_OFFSETS[t.harvest_offset_idx]
    local cand = { x = (base.x or 0) + off[1], y = (base.y or 0) + off[2] }
    if pos_key(cand) ~= pos_key(avoid) and pos_key(cand) ~= pos_key(t.last_harvest_target) then
      return cand
    end
  end
  -- fallback
  t.harvest_offset_idx = (t.harvest_offset_idx % #HARVEST_OFFSETS) + 1
  local off = HARVEST_OFFSETS[t.harvest_offset_idx]
  return { x = (base.x or 0) + off[1], y = (base.y or 0) + off[2] }
end

local function maybe_order_new_harvest(frame, cmin, t, pos, ref_info, current_hl_str, current_hl_val, enemies_n, targeters)
  if not t.pending_harvest then return end
  if (frame - t.pending_harvest_since) < HARVEST_AFTER_RETREAT then return end
  if (frame - t.last_harvest_order_frame) < HARVEST_RETRY_EVERY then return end
  if targeters > 0 or enemies_n > 2 then return end

  local target = pick_new_harvest_target(t, pos, ref_info, current_hl_val)
  if not target then
    emit_evidence(string.format("REACT id=%s f=%d new harvest skipped: no target base", tostring(t.id), frame))
    t.pending_harvest = false
    return
  end

  local okH, retH, method = harvest_to(cmin, target.x, target.y)
  local hl_after = harvest_loc_str(cmin)
  emit_evidence(string.format("REACT id=%s f=%d %s(%d,%d) ok=%s ret=%s hl_before=%s hl_after=%s",
    tostring(t.id), frame, tostring(method), target.x, target.y, tostring(okH), tostring(retH), tostring(current_hl_str), tostring(hl_after)))

  t.last_harvest_target = target
  t.last_harvest_order_frame = frame
  t.pending_harvest = false
end

local function handle_cmin(frame, player, cmin)
  local cid = get_id(cmin)
  if not cid then return end
  local pos = select(1, safe_pos(cmin))
  local hp = select(1, get_health(cmin))
  local hl_val = select(1, harvest_loc_value(cmin))
  local hl_str = harvest_loc_str(cmin)
  local mission = get_mission(cmin)
  local ref_info = nil
  if pos then ref_info = select(1, find_nearest_refinery_info(player, pos)) end
  local ref_d = ref_info and ref_info.dist or nil
  local ref_tn = ref_info and ref_info.type or nil
  local enemies, targeters, scan_err = scan_enemies(player, cmin, pos, cid)

  local t = state.cmins[cid]
  local fresh_track = false
  if not t then
    t = ensure_tracker(cid, frame, pos, hp, hl_str, ref_d, #enemies, targeters)
    fresh_track = true
    emit_evidence(string.format("TRACK id=%s seen f=%d pos=%s hp=%s hl=%s ref=%s d_ref=%s mis=%s en=%d tgt=%d",
      tostring(cid), frame, fmt_pos(pos), tostring(hp), tostring(hl_str),
      tostring(ref_tn), ref_d and string.format("%.1f", ref_d) or "?", tostring(mission), #enemies, targeters))
  end

  local reasons = {}
  local attacked = false
  if not fresh_track then
    if hp ~= nil and t.last_hp ~= nil and hp < t.last_hp then
      reasons[#reasons + 1] = "hp_down:" .. tostring(t.last_hp) .. "->" .. tostring(hp)
      attacked = true
    elseif hp ~= nil and t.last_hp ~= nil and hp > t.last_hp then
      reasons[#reasons + 1] = "hp_up:" .. tostring(t.last_hp) .. "->" .. tostring(hp)
    end
    if targeters > 0 and (t.last_targeters or 0) == 0 then
      reasons[#reasons + 1] = "targeted"
      attacked = true
    elseif targeters == 0 and (t.last_targeters or 0) > 0 then
      reasons[#reasons + 1] = "not_targeted"
    end
  else
    if targeters > 0 then
      reasons[#reasons + 1] = "targeted_on_track"
      attacked = true
    elseif #enemies > 0 then
      reasons[#reasons + 1] = "enemies_on_track"
    end
  end
  if targeters > 0 then attacked = true end

  if #enemies > 0 and (t.last_enemies_n or 0) == 0 then
    reasons[#reasons + 1] = "enemies_near"
  elseif #enemies == 0 and (t.last_enemies_n or 0) > 0 then
    reasons[#reasons + 1] = "enemies_clear"
  end
  if hl_str ~= t.last_hl then
    reasons[#reasons + 1] = "hl:" .. tostring(t.last_hl) .. "->" .. tostring(hl_str)
  end

  local moved = dist_cells(pos, t.last_move_log_pos)
  if moved and moved >= MOVE_LOG_CELLS then
    reasons[#reasons + 1] = string.format("moved:%.1f", moved)
    t.last_move_log_pos = pos
    t.last_progress_pos = pos
    if t.awaiting_safe_return and t.return_target then
      local d_to = dist_cells(pos, t.return_target)
      local prev_d = t.last_d_to_return
      if d_to and ((not prev_d) or d_to <= (prev_d - MOVE_LOG_CELLS) or d_to <= STUCK_DIST) then
        t.last_progress_frame = frame
        t.last_d_to_return = d_to
      elseif d_to and prev_d and d_to < prev_d then
        t.last_d_to_return = d_to
      elseif d_to and not prev_d then
        t.last_d_to_return = d_to
      end
    else
      t.last_progress_frame = frame
    end
  elseif pos and not t.last_progress_pos then
    t.last_progress_pos = pos
    t.last_progress_frame = frame
    if t.awaiting_safe_return and t.return_target then
      t.last_d_to_return = dist_cells(pos, t.return_target)
    end
  elseif pos and t.awaiting_safe_return and t.return_target and not t.last_d_to_return then
    t.last_d_to_return = dist_cells(pos, t.return_target)
  end

  local pulse = (frame - t.last_pulse) >= PULSE_EVERY
  if pulse then reasons[#reasons + 1] = "pulse" end

  -- log status on events/pulse
  if #reasons > 0 then
    if pulse and #reasons > 1 then
      for i = #reasons, 1, -1 do if reasons[i] == "pulse" then table.remove(reasons, i) end end
    end
    local reason_str = table.concat(reasons, ",")
    local errpart = scan_err and (" scan_err=" .. tostring(scan_err)) or ""
    emit_evidence(string.format("CMIN id=%s f=%d pos=%s hp=%s hl=%s ref=%s d_ref=%s mis=%s en=%d[%s] tgt=%d r=%s%s",
      tostring(cid), frame, fmt_pos(pos), tostring(hp), tostring(hl_str),
      tostring(ref_tn), ref_d and string.format("%.1f", ref_d) or "?", tostring(mission),
      #enemies, fmt_enemies(enemies), targeters, reason_str, errpart))
    t.last_pulse = frame
  end

  -- react to attack: retreat to own refinery and wait there until old place is safe (auto, no user command)
  if attacked then
    t.under_attack = true
    t.last_attack_frame = frame
    remember_return_target(t, frame, hl_val, pos)
    if (frame - t.last_react_frame) >= ATTACK_COOLDOWN then
      emit_result("AUTO", string.format("id=%s f=%d attacked -> retreat to refinery and wait until old place safe", tostring(cid), frame))
      order_retreat(frame, cmin, t, ref_info)
    else
      t.last_react_frame = frame
    end
  else
    if #enemies == 0 and targeters == 0 then
      t.under_attack = false
    end
  end

  -- while displaced: ask every tick if old mining place is safe, return when it is
  -- if safe, reissue harvest order to old place when harvest target drifts away (no forced alternate mining while waiting)
  check_return_to_old_place(frame, player, cmin, t, targeters)

  t.last_pos = pos
  t.last_hp = hp
  t.last_hl = hl_str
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
      emit_start("INIT", "auto f=" .. tostring(frame) .. " (no hotkeys): monitor+auto-react")
      emit_evidence("INIT scan=" .. tostring(SCAN_EVERY) .. "f pulse=" .. tostring(PULSE_EVERY) .. "f radius=" .. tostring(ENEMY_RADIUS) .. " react: retreat to refinery, wait, return to old place when safe and keep it there")
      emit_result("INIT", "OK auto mode: on attack retreat to refinery, wait, every tick check if old place safe, return and stay while safe")
    end

    if state.last_scan_frame >= 0 and frame < state.last_scan_frame then
      state.cmins = {}
      state.last_scan_frame = -1
      emit_evidence("STATE reset (frame rollback/load) f=" .. tostring(frame))
    end

    local player = get_player()
    if not player then
      if (frame % (PULSE_EVERY * 5)) == 0 then
        emit_evidence("SCAN f=" .. tostring(frame) .. " no player")
      end
      return
    end

    -- every tick: for displaced miners waiting to return, check if old place is safe now
    -- while safe, enforce staying/returning to old place (reissue harvest order if harvest target drifts)
    for id, t in pairs(state.cmins) do
      if t.awaiting_safe_return and t.return_target then
        local safe, enemy_count, enemy_info = is_place_safe(player, t.return_target, id)
        if safe then
          local obj = nil
          if World and World.GetUnits then
            local okU, units = pcall(World.GetUnits)
            if okU and type(units) == "table" then
              for _, u in ipairs(units) do
                if get_id(u) == id then obj = u break end
              end
            end
          end
          if obj and is_alive_techno(obj) then
            local _, cur_targeters = scan_enemies(player, obj, select(1, safe_pos(obj)), id)
            if (cur_targeters or 0) == 0 then
              local mission = get_mission(obj)
              if not is_unloading_mission(mission) then
                local hl_val = select(1, harvest_loc_value(obj))
                local cur_pos = select(1, safe_pos(obj))
                local d_to_target = dist_cells(cur_pos, t.return_target)
                local in_area = d_to_target and d_to_target <= WORK_RADIUS
                local drifted = (pos_key(hl_val) ~= pos_key(t.return_target))
                local stuck = (not drifted)
                  and d_to_target and d_to_target > STUCK_DIST
                  and (frame - (t.last_progress_frame or frame)) >= STUCK_FRAMES
                local retry_due = (frame - (t.last_return_order_frame or -100000)) >= ENFORCE_RETRY_EVERY
                if not in_area and (drifted or stuck) and retry_due then
                  pcall(function() if obj.Stop then obj:Stop() end end)
                  local okH, retH, method = harvest_to(obj, t.return_target.x, t.return_target.y)
                  local tag = drifted and "enforce" or "unstick"
                  emit_result("RETURN", string.format("id=%s f=%d old_place=%s safe -> %s %s ok=%s ret=%s",
                    tostring(id), frame, fmt_pos(t.return_target), tag, tostring(method), tostring(okH), tostring(retH)))
                  emit_evidence(string.format("RETURN id=%s f=%d safe=true en=%s %s %s(%d,%d) ok=%s ret=%s hl=%s pos=%s d=%s",
                    tostring(id), frame, tostring(enemy_count), tag, tostring(method), t.return_target.x, t.return_target.y, tostring(okH), tostring(retH), fmt_pos(type(hl_val) == "table" and hl_val or nil), fmt_pos(cur_pos), d_to_target and string.format("%.1f", d_to_target) or "?"))
                  t.last_return_order_frame = frame
                  t.last_progress_frame = frame
                  t.pending_harvest = false
                  t.pending_harvest_since = 0
                end
              end
            end
          end
        else
          if (frame - (t.last_safety_log_frame or -100000)) >= PULSE_EVERY then
            emit_evidence(string.format("RETURN id=%s f=%d old_place=%s not safe (enemies=%s: %s)",
              tostring(id), frame, fmt_pos(t.return_target), tostring(enemy_count), tostring(enemy_info)))
            t.last_safety_log_frame = frame
          end
        end
      end
    end

    if state.last_scan_frame >= 0 and (frame - state.last_scan_frame) < SCAN_EVERY then
      return
    end
    state.last_scan_frame = frame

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
