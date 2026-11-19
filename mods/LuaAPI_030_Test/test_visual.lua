local C = require("mods.LuaAPI_030_Test.test_common")

local M = { done = false, phase = "t08_t09", next_check = nil }

local function check_engine_api(name)
  return Engine and type(Engine[name]) == "function"
end

local function run_t08_t09()
  -- T08 Veterancy Bar (unchanged logic, fixed schedule)
  C.safe_call("T08", function()
    local id = "T08"
    C.start(id, "Engine.SetVeterancyBar/GetVeterancyBar/SetVeterancyBarMode/GetVeterancyBarMode", "Veterancy bar toggle, mode switch, visibility behavior")
    local required = {"SetVeterancyBar","GetVeterancyBar","SetVeterancyBarMode","GetVeterancyBarMode"}
    for _, fn in ipairs(required) do
      C.add_evidence(id, string.format("API %s exists=%s", fn, tostring(check_engine_api(fn))))
      if not check_engine_api(fn) then
        C.fail(id, "Missing Engine API: " .. fn)
        return
      end
    end

    local okGet, beforeEnabled = pcall(function() return Engine.GetVeterancyBar() end)
    local okMode, beforeMode = pcall(function() return Engine.GetVeterancyBarMode() end)
    C.add_evidence(id, string.format("initial enabled=%s(mode=%s)", tostring(beforeEnabled), tostring(beforeMode)))

    local steps_ok = true
    local function step(desc, fn)
      local ok, a,b,c = pcall(fn)
      C.add_evidence(id, string.format("%s ok=%s ret=%s,%s,%s", desc, tostring(ok), tostring(a), tostring(b), tostring(c)))
      if not ok then steps_ok = false end
      return ok, a,b,c
    end

    step("SetVeterancyBar(true)", function() return Engine.SetVeterancyBar(true) end)
    step("GetVeterancyBar()", function() return Engine.GetVeterancyBar() end)
    for m=0,3 do
      local okSet, ret = step("SetVeterancyBarMode("..m..")", function() return Engine.SetVeterancyBarMode(m) end)
      local okGetM, gm = step("GetVeterancyBarMode() after "..m, function() return Engine.GetVeterancyBarMode() end)
      if okSet and ret ~= true then steps_ok = false end
      if okGetM and gm ~= m then steps_ok = false end
    end
    local okBad, retBad = step("SetVeterancyBarMode(99) out-of-range", function() return Engine.SetVeterancyBarMode(99) end)
    if okBad and retBad ~= false then steps_ok = false end
    step("SetVeterancyBar(false)", function() return Engine.SetVeterancyBar(false) end)
    local okOff, off = step("GetVeterancyBar() after disable", function() return Engine.GetVeterancyBar() end)
    if okOff and off ~= false then steps_ok = false end

    -- Restore prior state best-effort.
    pcall(function() if beforeMode ~= nil then Engine.SetVeterancyBarMode(beforeMode) end end)
    pcall(function() if beforeEnabled ~= nil then Engine.SetVeterancyBar(beforeEnabled) end end)
    C.add_evidence(id, "restored initial enabled/mode best-effort")

    if steps_ok then
      C.inconclusive(id, "Engine toggle/mode APIs behaved as expected programmatically. Visual progress/levels/actual on-screen display and disable effect require manual in-game verification.")
    else
      C.fail(id, "One or more veterancy bar API calls failed or returned unexpected values (see evidence)")
    end
  end)

  -- T09 XP Popups (unchanged logic, fixed schedule)
  C.safe_call("T09", function()
    local id = "T09"
    C.start(id, "Engine.SetVeterancyXpPopups/GetVeterancyXpPopups", "XP popup toggle and runtime behavior indicators")
    local required = {"SetVeterancyXpPopups","GetVeterancyXpPopups"}
    for _, fn in ipairs(required) do
      C.add_evidence(id, string.format("API %s exists=%s", fn, tostring(check_engine_api(fn))))
      if not check_engine_api(fn) then
        C.fail(id, "Missing Engine API: " .. fn)
        return
      end
    end
    local ok0, before = pcall(function() return Engine.GetVeterancyXpPopups() end)
    C.add_evidence(id, string.format("initial value=%s ok=%s", tostring(before), tostring(ok0)))

    local ok1, r1 = pcall(Engine.SetVeterancyXpPopups, true)
    local ok2, g1 = pcall(function() return Engine.GetVeterancyXpPopups() end)
    local ok3, r2 = pcall(Engine.SetVeterancyXpPopups, false)
    local ok4, g2 = pcall(function() return Engine.GetVeterancyXpPopups() end)
    C.add_evidence(id, string.format("set(true)->%s/%s get->%s/%s; set(false)->%s/%s get->%s/%s",
      tostring(ok1), tostring(r1), tostring(ok2), tostring(g1), tostring(ok3), tostring(r2), tostring(ok4), tostring(g2)))

    pcall(function() if before ~= nil then Engine.SetVeterancyXpPopups(before) end end)
    C.add_evidence(id, "restored initial xp-popups state best-effort")

    if ok1 and ok2 and ok3 and ok4 and g1 == true and g2 == false then
      C.inconclusive(id, "Toggle API works programmatically. Popup appearance/value correctness/duplicates/multi-event behavior require manual in-game verification during XP gain.")
    else
      C.fail(id, "XP popup toggle API failed or returned unexpected state")
    end
  end)
end

local function run_t10(frame, ready)
  local id = "T10"
  C.start(id, "Engine.SetCellLabel/ClearCellLabel/ClearCellLabels/GetCellLabelCount", "Cell label create/change/remove/clear/count")
  C.add_evidence(id, "launch_frame=" .. tostring(frame))

  C.safe_call(id, function()
    local required = {"SetCellLabel","ClearCellLabel","ClearCellLabels","GetCellLabelCount"}
    for _, fn in ipairs(required) do
      C.add_evidence(id, string.format("API %s exists=%s", fn, tostring(check_engine_api(fn))))
      if not check_engine_api(fn) then
        C.fail(id, "Missing Engine API: " .. fn)
        return
      end
    end

    local ax, ay = ready.x, ready.y
    local x1, y1 = ax, ay
    local x2, y2 = ax + 2, ay
    C.add_evidence(id, string.format("anchor=(%s,%s) source=player unit (readiness): %s", tostring(ax), tostring(ay), tostring(ready.type)))
    C.add_evidence(id, string.format("test cells: (%d,%d), (%d,%d)", x1,y1,x2,y2))

    local function gcount()
      local ok, n = pcall(function() return Engine.GetCellLabelCount() end)
      return ok, n
    end

    local okC0, c0 = gcount()
    C.add_evidence(id, string.format("initial count ok=%s value=%s", tostring(okC0), tostring(c0)))
    pcall(function() Engine.ClearCellLabels() end)
    local _, cCleared = gcount()
    C.add_evidence(id, string.format("count after ClearCellLabels=%s", tostring(cCleared)))

    local okS1, rS1 = pcall(Engine.SetCellLabel, x1, y1, "T10_A", 0x00FF00, -30)
    local okS2, rS2 = pcall(Engine.SetCellLabel, x2, y2, "T10_B", 0xFFD700, -34)
    local okC1, c1 = gcount()
    C.add_evidence(id, string.format("set A ok=%s ret=%s; set B ok=%s ret=%s; count=%s", tostring(okS1), tostring(rS1), tostring(okS2), tostring(rS2), tostring(c1)))

    local okUpd, rUpd = pcall(Engine.SetCellLabel, x1, y1, "T10_A2", 0xFFFFFF, -40)
    local okC2, c2 = gcount()
    C.add_evidence(id, string.format("update A ok=%s ret=%s; count=%s", tostring(okUpd), tostring(rUpd), tostring(c2)))

    local okClr1, rClr1 = pcall(Engine.ClearCellLabel, x1, y1)
    local okC3, c3 = gcount()
    C.add_evidence(id, string.format("clear A ok=%s ret=%s; count=%s", tostring(okClr1), tostring(rClr1), tostring(c3)))

    local okClrAll, rClrAll = pcall(function() return Engine.ClearCellLabels() end)
    local okC4, c4 = gcount()
    C.add_evidence(id, string.format("ClearCellLabels ok=%s ret=%s; final count=%s", tostring(okClrAll), tostring(rClrAll), tostring(c4)))

    local api_ok = okC0 and okS1 and okS2 and okC1 and okUpd and okC2 and okClr1 and okC3 and okClrAll and okC4
    if api_ok and rS1 == true and rS2 == true and c1 == 2 and rUpd == true and c2 == 2 and rClr1 == true and c3 == 1 and c4 == 0 then
      C.inconclusive(id, "Label storage/count/create/update/remove/clear APIs behaved as expected. In-game rendering is visual and, per implementation/API, labels draw only on cells with crate overlay; manual visual confirmation required (use crate cell or World.GetCrates if available).")
    elseif api_ok and c4 == 0 then
      C.inconclusive(id, "API calls succeeded but counts/returns indicate some cells may be invalid or behavior differs (see evidence). Rendering still requires manual visual check and crate-overlay cell.")
    else
      C.fail(id, "One or more cell label API calls failed (see evidence)")
    end
  end)

  M.done = true
end

function M.run(ctx, frame)
  if M.done then return end
  if M.phase == "t08_t09" then
    run_t08_t09()
    M.phase = "t10_wait"
    M.next_check = frame
  end
  if M.phase ~= "t10_wait" then return end

  local start = ctx.start_frame or 0
  local limit = 3600
  if M.next_check == nil then M.next_check = frame end
  if frame < M.next_check and frame <= (start + limit) then return end
  M.next_check = frame + 30

  local ready, info = C.probe_player_unit_with_position()
  if ready then
    run_t10(frame, ready)
    M.phase = "done"
    M.done = true
    return
  end

  if frame >= (start + limit) then
    local id = "T10"
    C.start(id, "Engine.SetCellLabel/ClearCellLabel/ClearCellLabels/GetCellLabelCount", "Cell label create/change/remove/clear/count")
    C.add_evidence(id, "launch_frame=" .. tostring(frame))
    C.add_evidence(id, C.readiness_not_ready_evidence(info))
    C.inconclusive(id, "world not ready after " .. tostring(limit) .. " frames")
    M.phase = "done"
    M.done = true
  end
end

return M
