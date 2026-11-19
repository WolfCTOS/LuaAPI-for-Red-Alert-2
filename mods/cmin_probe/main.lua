local M = {}

local PREFIX = "[cmin_probe]"

-- Key bindings (virtual-key codes). Source: D:\Games\Red Alert 2 LuaAPI\KeyboardMD.ini, [Hotkey]
-- lists assigned game hotkeys (e.g. Taunt_5=120 / F9). I(0x49), J(0x4A), O(0x4F) are not
-- present in that [Hotkey] value list, so they are used here to avoid those mapped actions.
-- F9 (0x78) is also used by mods/radiation in this repo, so it is not used.
-- If a key does not respond in your setup, change the constants below.
local VK_A1_MOVE = 0x4A -- J: Action 1 (MoveTo near refinery probe)
local VK_A2_HARV = 0x4F -- O: Action 2 (HarvestAt probe)
local VK_A3_DANGER = 0x49 -- I: Action 3 (danger probe toggle, no orders)

local REFINERY_TYPES = { GAREFN = true, NAREFN = true, YAREFN = true }

-- Probe tuning
local MIN_REFINERY_DIST_WARN = 15 -- cells: warn if CMIN is closer (teleport may be indistinguishable)
local TELEPORT_JUMP_THRESHOLD_CELLS = 8 -- max displacement within one sample window => "teleport-like jump"
local SAMPLE_STEP = 10     -- frames between position samples
local SAMPLE_DURATION = 600 -- total frames to sample after issuing action
local HARVEST_DISTANCE = 16
local DANGER_RADIUS = 10
local DANGER_PULSE_EVERY = 120
local MAX_LINE_LEN = 200
local MAX_ENEMIES_IN_LOG = 5

local state = {
  initialized = false,
  a1 = nil, -- sampling session
  a2 = nil, -- sampling session
  danger = nil, -- { cmin_id, last_health, last_pulse_frame, last_log_frame }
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

local function find_selected_or_first_cmin(player)
  local own, err = collect_own_cmins(player)
  if err then return nil, err end
  local own_ids = {}
  for _, u in ipairs(own) do
    local id = get_id(u)
    if id then own_ids[id] = u end
  end
  if World and World.GetSelectedUnits then
    local ok, sel = pcall(World.GetSelectedUnits)
    if ok and type(sel) == "table" then
      for _, u in ipairs(sel) do
        local tn = get_type_name(u)
        local id = get_id(u)
        if tn == "CMIN" and id and own_ids[id] then
          return u, "selected"
        end
      end
    end
  end
  if #own > 0 then return own[1], "first_found" end
  return nil, "no own CMIN found"
end

local function find_cmin_by_id(player, wanted_id)
  if not wanted_id then return nil end
  local own = collect_own_cmins(player)
  for _, u in ipairs(own) do
    if get_id(u) == wanted_id then return u end
  end
  return nil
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
  if err then return nil, err end
  local best, best_d, best_tn, best_pos = nil, nil, nil, nil
  for _, b in ipairs(refs) do
    local p = safe_pos(b)
    if p then
      local d = dist_cells(from_pos, p)
      if d and (not best_d or d < best_d) then
        best, best_d, best_tn, best_pos = b, d, get_type_name(b), p
      end
    end
  end
  if not best then return nil, "no own refinery (GAREFN/NAREFN/YAREFN) found" end
  return { pos = best_pos, dist = best_d, type = best_tn }, nil
end

local function get_harvest_loc(cmin)
  local ok, hl = pcall(function() return cmin:GetHarvestLocation() end)
  if not ok then return "err:" .. tostring(hl) end
  if type(hl) == "table" then return fmt_pos(hl) end
  return tostring(hl)
end

local function start_sampling_session(kind, tag, frame, cmin_id, extra)
  return {
    kind = kind, tag = tag, cmin_id = cmin_id,
    start_frame = frame, end_frame = frame + SAMPLE_DURATION,
    next_sample = frame + SAMPLE_STEP,
    last_pos = extra.pos0, last_frame = frame,
    max_window_d = 0, max_window_frame = frame,
    pos0 = extra.pos0,
    extra = extra or {},
    samples = 0,
  }
end

local function finish_sampling(session, frame, final_pos, classification, extra_note)
  local note = extra_note or ""
  emit_result(session.tag, string.format(
    "DONE %s max_window_d=%.2f@f%d classification=%s final_pos=%s%s",
    session.kind, session.max_window_d or 0, session.max_window_frame or session.start_frame,
    classification, fmt_pos(final_pos), note ~= "" and (" " .. note) or ""
  ))
end

local function sample_session(session, frame, player)
  if not session or frame < session.next_sample then return session end
  local cmin = player and find_cmin_by_id(player, session.cmin_id) or nil
  if not cmin then
    emit_evidence(session.tag .. string.format(" sample f=%d cmin_id=%s missing", frame, tostring(session.cmin_id)))
    emit_result(session.tag, "INCONCLUSIVE cmin missing during sampling")
    return nil
  end
  local pos, perr = safe_pos(cmin)
  session.samples = session.samples + 1
  if not pos then
    emit_evidence(session.tag .. string.format(" sample f=%d pos_err=%s", frame, tostring(perr)))
  else
    local dwin = dist_cells(session.last_pos, pos) or 0
    local d0 = dist_cells(session.pos0, pos) or 0
    if dwin > session.max_window_d then
      session.max_window_d = dwin
      session.max_window_frame = frame
    end
    emit_evidence(string.format("%s f=%d +%df pos=%s d_win=%.2f d0=%.2f max=%.2f@%d",
      session.tag, frame, frame - session.start_frame, fmt_pos(pos), dwin, d0,
      session.max_window_d, session.max_window_frame))
    session.last_pos = pos
    session.last_frame = frame
  end
  session.next_sample = session.next_sample + SAMPLE_STEP

  if frame >= session.end_frame then
    local final_pos = session.last_pos
    local classification = (session.max_window_d > TELEPORT_JUMP_THRESHOLD_CELLS) and "teleport-like jump" or "driving"
    local extra_note = ""
    if session.kind == "harvest" then
      local hl_end = get_harvest_loc(cmin)
      local hl0 = session.extra.hl_before or "?"
      local hl1 = session.extra.hl_after or "?"
      local moved = (dist_cells(session.pos0, final_pos) or 0) > 0.5
      local hl_changed = (hl1 ~= hl0) or (hl_end ~= hl1) or (hl_end ~= hl0)
      local digging = hl_changed or moved
      emit_evidence(string.format("A2 harvest_loc before=%s after=%s end=%s digging=%s (hl_changed=%s moved=%s)",
        tostring(hl0), tostring(hl1), tostring(hl_end), tostring(digging), tostring(hl_changed), tostring(moved)))
      extra_note = "digging=" .. tostring(digging)
    end
    finish_sampling(session, frame, final_pos, classification, extra_note)
    return nil
  end
  return session
end

local function do_action1(frame)
  local tag = "A1"
  state.a1 = nil
  emit_start(tag, "frame=" .. tostring(frame) .. " MoveTo-near-refinery (J)")

  local player, perr = get_player()
  if not player then emit_result(tag, "INCONCLUSIVE " .. tostring(perr)); return end
  local cmin, pick = find_selected_or_first_cmin(player)
  if not cmin then emit_result(tag, "INCONCLUSIVE " .. tostring(pick)); return end
  local cpos, cerr = safe_pos(cmin)
  if not cpos then emit_result(tag, "INCONCLUSIVE " .. tostring(cerr)); return end
  local cid = get_id(cmin)

  local ref, rerr = find_nearest_refinery(player, cpos)
  if not ref then
    emit_evidence(string.format("A1 cmin_id=%s pos=%s no_refinery=%s", tostring(cid), fmt_pos(cpos), tostring(rerr)))
    emit_result(tag, "INCONCLUSIVE " .. tostring(rerr)); return
  end

  local dref = ref.dist or dist_cells(cpos, ref.pos) or -1
  emit_evidence(string.format("A1 cmin_id=%s pick=%s pos=%s ref=%s ref_pos=%s dist_to_ref=%.2f",
    tostring(cid), tostring(pick), fmt_pos(cpos), tostring(ref.type), fmt_pos(ref.pos), dref))
  if dref < MIN_REFINERY_DIST_WARN then
    emit_evidence(string.format("A1 WARNING: слишком близко к refinery (%.2f < %d клеток), проба может не отличить телепорт от езды", dref, MIN_REFINERY_DIST_WARN))
  end

  local tx, ty = ref.pos.x + 3, ref.pos.y + 1
  local okMove, retMove = pcall(function() return cmin:MoveTo(tx, ty) end)
  emit_evidence(string.format("A1 MoveTo(%d,%d) ok=%s ret=%s sampling=%df step=%df jump_thr>%d",
    tx, ty, tostring(okMove), tostring(retMove), SAMPLE_DURATION, SAMPLE_STEP, TELEPORT_JUMP_THRESHOLD_CELLS))

  state.a1 = start_sampling_session("move", tag, frame, cid, { pos0 = cpos, tx = tx, ty = ty })
  emit_result(tag, "RUNNING sampling every 10f up to 600f")
end

local function do_action2(frame)
  local tag = "A2"
  state.a2 = nil
  emit_start(tag, "frame=" .. tostring(frame) .. " HarvestAt-far (O)")

  local player, perr = get_player()
  if not player then emit_result(tag, "INCONCLUSIVE " .. tostring(perr)); return end
  local cmin, pick = find_selected_or_first_cmin(player)
  if not cmin then emit_result(tag, "INCONCLUSIVE " .. tostring(pick)); return end
  local cpos, cerr = safe_pos(cmin)
  if not cpos then emit_result(tag, "INCONCLUSIVE " .. tostring(cerr)); return end
  local cid = get_id(cmin)

  local hx, hy = cpos.x + HARVEST_DISTANCE, cpos.y
  local hl_before = get_harvest_loc(cmin)
  emit_evidence(string.format("A2 cmin_id=%s pick=%s pos=%s target=(%d,%d) dist=%d hl_before=%s",
    tostring(cid), tostring(pick), fmt_pos(cpos), hx, hy, HARVEST_DISTANCE, tostring(hl_before)))

  local okH, retH = pcall(function() return cmin:HarvestAt(hx, hy) end)
  local hl_after = get_harvest_loc(cmin)
  emit_evidence(string.format("A2 HarvestAt(%d,%d) ok=%s ret=%s hl_after=%s sampling=%df step=%df",
    hx, hy, tostring(okH), tostring(retH), tostring(hl_after), SAMPLE_DURATION, SAMPLE_STEP))

  state.a2 = start_sampling_session("harvest", tag, frame, cid, { pos0 = cpos, tx = hx, ty = hy, hl_before = hl_before, hl_after = hl_after })
  emit_result(tag, "RUNNING sampling every 10f up to 600f")
end

local function toggle_action3(frame)
  local tag = "A3"
  if state.danger then
    emit_start(tag, "frame=" .. tostring(frame) .. " danger probe OFF (I)")
    state.danger = nil
    emit_result(tag, "OK danger probe stopped")
    return
  end
  emit_start(tag, "frame=" .. tostring(frame) .. " danger probe ON (I), no orders")
  local player, perr = get_player()
  if not player then emit_result(tag, "INCONCLUSIVE " .. tostring(perr)); return end
  local cmin, pick = find_selected_or_first_cmin(player)
  if not cmin then emit_result(tag, "INCONCLUSIVE " .. tostring(pick)); return end
  local cid = get_id(cmin)
  local cpos = safe_pos(cmin)
  local health = "?"
  local okH, hv = pcall(function() return cmin:GetHealth() end)
  if okH then health = hv end
  state.danger = { cmin_id = cid, last_health = health, last_pulse_frame = frame, pick = pick }
  emit_evidence(string.format("A3 cmin_id=%s pick=%s pos=%s health=%s radius=%d pulse=%df", tostring(cid), tostring(pick), fmt_pos(cpos), tostring(health), DANGER_RADIUS, DANGER_PULSE_EVERY))
  emit_result(tag, "RUNNING monitoring (no unit orders); toggle off with I")
end

local function handle_danger(frame)
  local d = state.danger
  if not d then return end
  local player = get_player()
  local cmin = player and find_cmin_by_id(player, d.cmin_id) or nil
  if not cmin then
    emit_evidence(string.format("A3 f=%d cmin_id=%s missing; stop", frame, tostring(d.cmin_id)))
    emit_result("A3", "INCONCLUSIVE cmin missing; danger probe stopped")
    state.danger = nil
    return
  end

  local cpos, perr = safe_pos(cmin)
  local health = d.last_health
  local okH, hv = pcall(function() return cmin:GetHealth() end)
  if okH then health = hv end
  local health_changed = (health ~= d.last_health)

  local enemies = {}
  local targeters = 0
  local scan_err = nil
  if cpos and World and World.GetUnitsInRadius then
    local okR, list = pcall(function() return World.GetUnitsInRadius(cpos.x, cpos.y, DANGER_RADIUS) end)
    if okR and type(list) == "table" then
      for _, u in ipairs(list) do
        local uid = get_id(u)
        if uid and uid ~= d.cmin_id and is_alive_techno(u) then
          local owner = get_owner(u)
          local is_enemy = false
          if owner and player and owner ~= player then
            local okAl, allied = pcall(function() return player:IsAlliedWith(owner) end)
            if okAl then is_enemy = (allied == false) else is_enemy = true end
          end
          if is_enemy then
            local tn = get_type_name(u) or "?"
            local targets_cmin = false
            local okT, tgt = pcall(function() return u:GetTarget() end)
            if okT and tgt and get_id(tgt) == d.cmin_id then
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
    scan_err = tostring(perr)
  else
    scan_err = "GetUnitsInRadius unavailable"
  end

  local pulse = (frame - d.last_pulse_frame) >= DANGER_PULSE_EVERY
  local should_log = (#enemies > 0) or health_changed or pulse
  if not should_log then
    d.last_health = health
    return
  end
  d.last_pulse_frame = frame
  d.last_health = health

  local shown = {}
  for i = 1, math.min(#enemies, MAX_ENEMIES_IN_LOG) do shown[#shown + 1] = enemies[i] end
  local enemy_str = (#shown > 0) and table.concat(shown, ",") or "none"
  if #enemies > MAX_ENEMIES_IN_LOG then enemy_str = enemy_str .. ",+" .. tostring(#enemies - MAX_ENEMIES_IN_LOG) end
  local reason = pulse and "pulse" or (health_changed and "health_change" or "enemies")
  local errpart = scan_err and (" scan_err=" .. tostring(scan_err)) or ""
  emit_evidence(string.format("A3 f=%d id=%s hp=%s pos=%s en=%d[%s] tgt=%d r=%s%s",
    frame, tostring(d.cmin_id), tostring(health), fmt_pos(cpos), #enemies, enemy_str, targeters, reason, errpart))
end

function M.Update(frame)
  if not state.initialized then
    state.initialized = true
    emit_start("INIT", "loaded f=" .. tostring(frame) .. " keys J(A1) O(A2) I(A3)")
    emit_evidence("INIT keys from KeyboardMD.ini [Hotkey]: I/J/O not listed as assigned hotkeys; F9/Taunt_5(120) and radiation mod avoid; A3 toggles only by I, no orders")
  end

  local player = nil
  if state.a1 or state.a2 or state.danger then
    player = select(1, get_player())
  end
  if state.a1 then state.a1 = sample_session(state.a1, frame, player) end
  if state.a2 then state.a2 = sample_session(state.a2, frame, player) end
  if state.danger then handle_danger(frame) end

  local function pressed(vk)
    if not (Input and Input.WasKeyPressed) then return false end
    local ok, v = pcall(function() return Input.WasKeyPressed(vk) end)
    return ok and v == true
  end

  if pressed(VK_A1_MOVE) then
    local ok, err = pcall(do_action1, frame)
    if not ok then emit_result("A1", "FAIL lua error: " .. tostring(err)) end
  end
  if pressed(VK_A2_HARV) then
    local ok, err = pcall(do_action2, frame)
    if not ok then emit_result("A2", "FAIL lua error: " .. tostring(err)) end
  end
  if pressed(VK_A3_DANGER) then
    local ok, err = pcall(toggle_action3, frame)
    if not ok then emit_result("A3", "FAIL lua error: " .. tostring(err)) end
  end
end

return M
