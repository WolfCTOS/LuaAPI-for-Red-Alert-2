local M = {}

local PREFIX = "[cmin_probe]"
local VK_F9 = 0x78 -- F9; if this key does not respond or conflicts in your game/mod setup, try F8 (0x77) or F10 (0x79)

local REFINERY_TYPES = { GAREFN = true, NAREFN = true, YAREFN = true }

local CHRONO_JUMP_CELLS = 8      -- heuristic: position delta larger than this in one observation window suggests chrono jump
local ACTION1_CHECKS = { 120, 300 }
local ACTION2_CHECKS = { 120, 300 }
local HARVEST_DISTANCE = 16
local DANGER_RADIUS = 10
local DANGER_EVERY = 15

local state = {
  initialized = false,
  action_count = 0,
  pending = {},       -- { {at=frame, kind="a1"/"a2", label="120f", ...}, ... }
  danger = nil,       -- { cmin_id=number, started_frame=number, last_log_frame=number } or nil
}

local function log(msg)
  local line = PREFIX .. " " .. tostring(msg)
  print(line)
  if Engine and Engine.PrintMessage then
    pcall(Engine.PrintMessage, line)
  end
end

local function log_start(tag, msg) log("START " .. tag .. " " .. tostring(msg)) end
local function log_evidence(tag, msg) log("EVIDENCE " .. tag .. " " .. tostring(msg)) end
local function log_result(tag, msg) log("RESULT " .. tag .. " " .. tostring(msg)) end

local function safe(fn)
  local ok, a, b, c, d = pcall(fn)
  if not ok then return false, a end
  return true, a, b, c, d
end

local function safe_pos(obj)
  if not obj then return nil, "nil object" end
  local ok, pos = pcall(function() return obj:GetPosition() end)
  if not ok then return nil, "GetPosition pcall error: " .. tostring(pos) end
  if type(pos) ~= "table" then return nil, "GetPosition returned " .. type(pos) end
  if pos.x == nil or pos.y == nil then return nil, "GetPosition missing x/y" end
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
  -- fallback: readable type name suggests object still usable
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
  if #own > 0 then
    return own[1], "first_found"
  end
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
  return { obj = best, pos = best_pos, dist = best_d, type = best_tn }, nil
end

local function schedule(frame, item)
  item.at = frame
  state.pending[#state.pending + 1] = item
end

local function clear_pending_for(kind)
  local keep = {}
  for _, p in ipairs(state.pending) do
    if p.kind ~= kind then keep[#keep + 1] = p end
  end
  state.pending = keep
end

local function chrono_result(p0, p120, p300)
  local d01 = dist_cells(p0, p120)
  local d12 = dist_cells(p120, p300)
  local d03 = dist_cells(p0, p300)
  local jumped = ((d01 and d01 > CHRONO_JUMP_CELLS) or (d12 and d12 > CHRONO_JUMP_CELLS))
  return {
    d01 = d01, d12 = d12, d03 = d03, jumped = jumped,
  }
end

local function do_action1(frame)
  local tag = "A1"
  log_start(tag, "frame=" .. tostring(frame) .. " action=MoveTo near own refinery")
  state.danger = nil
  clear_pending_for("a1")
  clear_pending_for("a2")

  local player, perr = get_player()
  if not player then log_result(tag, "INCONCLUSIVE reason=" .. tostring(perr)); return end

  local cmin, pick = find_selected_or_first_cmin(player)
  if not cmin then log_result(tag, "INCONCLUSIVE reason=" .. tostring(pick)); return end
  local cpos, cpos_err = safe_pos(cmin)
  if not cpos then log_result(tag, "INCONCLUSIVE reason=" .. tostring(cpos_err)); return end
  local cid = get_id(cmin)
  local ctype = get_type_name(cmin) or "?"

  local ref, rerr = find_nearest_refinery(player, cpos)
  if not ref then
    log_evidence(tag, string.format("cmin_id=%s type=%s pick=%s pos=%s", tostring(cid), ctype, tostring(pick), fmt_pos(cpos)))
    log_result(tag, "INCONCLUSIVE reason=" .. tostring(rerr))
    return
  end

  local tx, ty = ref.pos.x + 3, ref.pos.y + 1
  log_evidence(tag, string.format("cmin_id=%s type=%s pick=%s pos_before=%s", tostring(cid), ctype, tostring(pick), fmt_pos(cpos)))
  log_evidence(tag, string.format("refinery_type=%s refinery_pos=%s refinery_dist=%.2f target=%s", tostring(ref.type), fmt_pos(ref.pos), ref.dist or -1, fmt_pos({x=tx,y=ty})))

  local okMove, retMove = pcall(function() return cmin:MoveTo(tx, ty) end)
  log_evidence(tag, "MoveTo(" .. tx .. "," .. ty .. ") pcall_ok=" .. tostring(okMove) .. " returned=" .. tostring(retMove))

  local ctx = { kind = "a1", tag = tag, cmin_id = cid, pos0 = cpos, tx = tx, ty = ty, pos120 = nil, pos300 = nil }
  schedule(frame + 120, { kind = "a1", label = "120f", ctx = ctx })
  schedule(frame + 300, { kind = "a1", label = "300f", ctx = ctx })
  log_evidence(tag, "scheduled observations at +" .. ACTION1_CHECKS[1] .. " and +" .. ACTION1_CHECKS[2] .. " frames")
  log_result(tag, "RUNNING awaiting position checks")
end

local function do_action2(frame)
  local tag = "A2"
  log_start(tag, "frame=" .. tostring(frame) .. " action=HarvestAt far from current point")
  state.danger = nil
  clear_pending_for("a1")
  clear_pending_for("a2")

  local player, perr = get_player()
  if not player then log_result(tag, "INCONCLUSIVE reason=" .. tostring(perr)); return end
  local cmin, pick = find_selected_or_first_cmin(player)
  if not cmin then log_result(tag, "INCONCLUSIVE reason=" .. tostring(pick)); return end
  local cpos, cpos_err = safe_pos(cmin)
  if not cpos then log_result(tag, "INCONCLUSIVE reason=" .. tostring(cpos_err)); return end
  local cid = get_id(cmin)
  local ctype = get_type_name(cmin) or "?"

  local hx, hy = cpos.x + HARVEST_DISTANCE, cpos.y
  log_evidence(tag, string.format("cmin_id=%s type=%s pick=%s pos_before=%s harvest_target=%s distance=%d", tostring(cid), ctype, tostring(pick), fmt_pos(cpos), fmt_pos({x=hx,y=hy}), HARVEST_DISTANCE))

  local okHL, hl = pcall(function() return cmin:GetHarvestLocation() end)
  if okHL then
    if type(hl) == "table" then
      log_evidence(tag, "GetHarvestLocation() before=" .. fmt_pos(hl))
    else
      log_evidence(tag, "GetHarvestLocation() before=" .. tostring(hl) .. " type=" .. type(hl))
    end
  else
    log_evidence(tag, "GetHarvestLocation() before pcall_error=" .. tostring(hl))
  end

  local okH, retH = pcall(function() return cmin:HarvestAt(hx, hy) end)
  log_evidence(tag, "HarvestAt(" .. hx .. "," .. hy .. ") pcall_ok=" .. tostring(okH) .. " returned=" .. tostring(retH))

  local okHL2, hl2 = pcall(function() return cmin:GetHarvestLocation() end)
  if okHL2 then
    if type(hl2) == "table" then
      log_evidence(tag, "GetHarvestLocation() after=" .. fmt_pos(hl2))
    else
      log_evidence(tag, "GetHarvestLocation() after=" .. tostring(hl2) .. " type=" .. type(hl2))
    end
  else
    log_evidence(tag, "GetHarvestLocation() after pcall_error=" .. tostring(hl2))
  end

  local ctx = { kind = "a2", tag = tag, cmin_id = cid, pos0 = cpos, tx = hx, ty = hy, pos120 = nil, pos300 = nil }
  schedule(frame + 120, { kind = "a2", label = "120f", ctx = ctx })
  schedule(frame + 300, { kind = "a2", label = "300f", ctx = ctx })
  log_evidence(tag, "scheduled observations at +" .. ACTION2_CHECKS[1] .. " and +" .. ACTION2_CHECKS[2] .. " frames")
  log_result(tag, "RUNNING awaiting position checks")
end

local function do_action3(frame)
  local tag = "A3"
  clear_pending_for("a1")
  clear_pending_for("a2")
  if state.danger then
    log_start(tag, "frame=" .. tostring(frame) .. " action=danger probe toggle_off")
    state.danger = nil
    log_result(tag, "OK danger probe stopped")
    return
  end
  log_start(tag, "frame=" .. tostring(frame) .. " action=danger probe toggle_on")
  local player, perr = get_player()
  if not player then log_result(tag, "INCONCLUSIVE reason=" .. tostring(perr)); return end
  local cmin, pick = find_selected_or_first_cmin(player)
  if not cmin then log_result(tag, "INCONCLUSIVE reason=" .. tostring(pick)); return end
  local cid = get_id(cmin)
  local cpos = safe_pos(cmin)
  state.danger = { cmin_id = cid, started_frame = frame, last_log_frame = -9999 }
  log_evidence(tag, string.format("cmin_id=%s pick=%s pos=%s radius=%d every=%d frames", tostring(cid), tostring(pick), fmt_pos(cpos), DANGER_RADIUS, DANGER_EVERY))
  log_result(tag, "RUNNING danger probe active (press F9 to stop/cycle)")
end

local function handle_pending(frame)
  if #state.pending == 0 then return end
  local remain = {}
  local player = get_player()
  for _, p in ipairs(state.pending) do
    if frame < p.at then
      remain[#remain + 1] = p
    else
      local ctx = p.ctx
      local cmin = player and find_cmin_by_id(player, ctx.cmin_id) or nil
      if not cmin then
        log_evidence(ctx.tag, string.format("%s observation: cmin_id=%s not found (destroyed or not owned?)", p.label, tostring(ctx.cmin_id)))
        if p.label == "300f" then
          log_result(ctx.tag, "INCONCLUSIVE cmin missing at final observation")
        end
      else
        local pos, perr = safe_pos(cmin)
        if not pos then
          log_evidence(ctx.tag, string.format("%s observation: pos_error=%s", p.label, tostring(perr)))
        else
          if p.label == "120f" then ctx.pos120 = pos else ctx.pos300 = pos end
          local d0 = dist_cells(ctx.pos0, pos)
          log_evidence(ctx.tag, string.format("%s frame=%d cmin_id=%s pos=%s delta_from_start=%s", p.label, frame, tostring(ctx.cmin_id), fmt_pos(pos), d0 and string.format("%.2f", d0) or "nil"))
        end
        if p.label == "300f" then
          local cr = chrono_result(ctx.pos0, ctx.pos120, ctx.pos300)
          local jump_text = cr.jumped and "yes" or "no"
          log_evidence(ctx.tag, string.format("chrono_heuristic jumped=%s (threshold>%d cells in a window) d0_120=%s d120_300=%s d0_300=%s",
            jump_text, CHRONO_JUMP_CELLS,
            cr.d01 and string.format("%.2f", cr.d01) or "nil",
            cr.d12 and string.format("%.2f", cr.d12) or "nil",
            cr.d03 and string.format("%.2f", cr.d03) or "nil"))
          if ctx.kind == "a1" then
            log_result(ctx.tag, string.format("DONE move_near_refinery target=%s final_pos=%s chrono_jump=%s", fmt_pos({x=ctx.tx,y=ctx.ty}), fmt_pos(ctx.pos300 or ctx.pos120), jump_text))
          else
            log_result(ctx.tag, string.format("DONE harvest_at target=%s final_pos=%s chrono_jump=%s", fmt_pos({x=ctx.tx,y=ctx.ty}), fmt_pos(ctx.pos300 or ctx.pos120), jump_text))
          end
        end
      end
    end
  end
  state.pending = remain
end

local function handle_danger(frame)
  local d = state.danger
  if not d then return end
  if (frame - d.last_log_frame) < DANGER_EVERY then return end
  d.last_log_frame = frame

  local player = get_player()
  local cmin = player and find_cmin_by_id(player, d.cmin_id) or nil
  if not cmin then
    log_evidence("A3", string.format("frame=%d cmin_id=%s status=missing; stopping probe", frame, tostring(d.cmin_id)))
    log_result("A3", "INCONCLUSIVE cmin missing; danger probe stopped")
    state.danger = nil
    return
  end

  local cpos, perr = safe_pos(cmin)
  local health = "?"
  local okH, hv = pcall(function() return cmin:GetHealth() end)
  if okH then health = tostring(hv) else health = "err:" .. tostring(hv) end

  if not cpos then
    log_evidence("A3", string.format("frame=%d cmin_id=%s health=%s pos_error=%s enemies=? targeting=?", frame, tostring(d.cmin_id), health, tostring(perr)))
    return
  end

  local enemies = {}
  local targeters = {}
  if World and World.GetUnitsInRadius then
    local okR, list = pcall(function() return World.GetUnitsInRadius(cpos.x, cpos.y, DANGER_RADIUS) end)
    if okR and type(list) == "table" then
      for _, u in ipairs(list) do
        local uid = get_id(u)
        if uid and uid ~= d.cmin_id and is_alive_techno(u) then
          local owner = get_owner(u)
          local is_enemy = false
          if owner and player then
            if owner ~= player then
              local okAl, allied = pcall(function() return player:IsAlliedWith(owner) end)
              if okAl then is_enemy = (allied == false) else is_enemy = true end
            end
          elseif owner == nil then
            is_enemy = false
          end
          if is_enemy then
            local tn = get_type_name(u) or "?"
            local epos = safe_pos(u)
            enemies[#enemies + 1] = string.format("%s#%s@%s", tn, tostring(uid), fmt_pos(epos))
            local okT, tgt = pcall(function() return u:GetTarget() end)
            if okT and tgt then
              local tid = get_id(tgt)
              if tid == d.cmin_id then
                targeters[#targeters + 1] = string.format("%s#%s", tn, tostring(uid))
              end
            end
          end
        end
      end
    else
      enemies[#enemies + 1] = "GetUnitsInRadius_error=" .. tostring(list)
    end
  else
    enemies[#enemies + 1] = "GetUnitsInRadius_unavailable"
  end

  local enemies_s = (#enemies > 0) and table.concat(enemies, ",") or "none"
  local targeters_s = (#targeters > 0) and table.concat(targeters, ",") or "none"
  log_evidence("A3", string.format("frame=%d cmin_id=%s pos=%s health=%s radius=%d enemies=%d [%s] targeting_cmin=%d [%s]",
    frame, tostring(d.cmin_id), fmt_pos(cpos), health, DANGER_RADIUS, #enemies, enemies_s, #targeters, targeters_s))
end

function M.Update(frame)
  if not state.initialized then
    state.initialized = true
    log_start("INIT", "mod loaded frame=" .. tostring(frame) .. " key=F9(VK 0x78) actions=1:MoveTo-near-refinery 2:HarvestAt-far 3:danger-probe-toggle")
    log_evidence("INIT", "note: if F9 conflicts with another mod or does not respond in your setup, change VK_F9 in main.lua (e.g. F8=0x77, F10=0x79)")
  end

  handle_pending(frame)
  handle_danger(frame)

  local pressed = false
  if Input and Input.WasKeyPressed then
    local ok, v = pcall(function() return Input.WasKeyPressed(VK_F9) end)
    if ok and v == true then pressed = true end
  end

  if pressed then
    state.action_count = state.action_count + 1
    local step = ((state.action_count - 1) % 3) + 1
    log_evidence("KEY", "F9 pressed frame=" .. tostring(frame) .. " press_count=" .. tostring(state.action_count) .. " step=" .. tostring(step))
    if step == 1 then
      local ok, err = pcall(do_action1, frame)
      if not ok then log_result("A1", "FAIL lua error: " .. tostring(err)) end
    elseif step == 2 then
      local ok, err = pcall(do_action2, frame)
      if not ok then log_result("A2", "FAIL lua error: " .. tostring(err)) end
    else
      local ok, err = pcall(do_action3, frame)
      if not ok then log_result("A3", "FAIL lua error: " .. tostring(err)) end
    end
  end
end

return M
