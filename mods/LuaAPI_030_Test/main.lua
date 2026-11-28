-- Isolated smoke test for LuaAPI 0.3.0 P0 bindings.
-- Enable by adding "LuaAPI_030_Test" to mods/active_mods.txt.
-- Results are written to LuaAPI.log; absence of errors is NOT proof of
-- correct in-game values (grades remain STATIC VERIFIED / UNVERIFIED LIVE).

local M = {}

local state = {
  started = false,
  run_at = nil,
  done = false,
}

local results = {}

local function log(fmt, ...)
  print("[LuaAPI_030_Test] " .. string.format(fmt, ...))
end

local function record(id, name, ok, detail)
  results[id] = { name = name, ok = ok, detail = detail or "" }
  log("%s %s: %s | %s", ok and "PASS" or "FAIL", id, name, tostring(detail))
end

local function check_table_and_keys(tbl, keys)
  if type(tbl) ~= "table" then return false, "expected table, got " .. type(tbl) end
  for _, key in ipairs(keys) do
    if tbl[key] == nil then return false, "missing key " .. key end
  end
  return true, "keys present"
end

local function run_tests()
  -- T11: World.GetWeaponType
  local ok, err = pcall(function()
    local w = World.GetWeaponType("ApocAP")
    local good, detail = check_table_and_keys(w, {
      "Damage", "ROF", "Range", "RangeCells", "MinimumRange", "Burst",
      "Speed", "Projectile", "Warhead", "Flags",
    })
    if not good then error(detail) end
    if type(w.Damage) ~= "number" or type(w.RangeCells) ~= "number" then
      error("Damage/RangeCells must be numbers")
    end
    if type(w.Flags) ~= "table" or type(w.Flags.OmniFire) ~= "boolean" then
      error("Flags.OmniFire must be boolean")
    end
    if World.GetWeaponType("THIS_ID_DOES_NOT_EXIST") ~= nil then
      error("unknown weapon id must return nil")
    end
    if World.GetWeaponType("") ~= nil then error("empty weapon id must return nil") end
  end)
  record("T11", "World.GetWeaponType", ok, err)

  -- T12: World.GetWarheadType
  ok, err = pcall(function()
    local wh = World.GetWarheadType("NUKE")
    local good, detail = check_table_and_keys(wh, {
      "InfDeath", "ProneDamage", "CellSpread", "Verses", "Flags",
    })
    if not good then error(detail) end
    if type(wh.Verses) ~= "table" or #wh.Verses ~= 11 then
      error("Verses must contain 11 entries")
    end
    if type(wh.Flags) ~= "table" or type(wh.Flags.Radiation) ~= "boolean" then
      error("Flags.Radiation must be boolean")
    end
    if World.GetWarheadType("THIS_ID_DOES_NOT_EXIST") ~= nil then
      error("unknown warhead id must return nil")
    end
  end)
  record("T12", "World.GetWarheadType", ok, err)

  -- T13: extended World.GetTechnoType
  ok, err = pcall(function()
    local t = World.GetTechnoType("APOC")
    local good, detail = check_table_and_keys(t, {
      "Cost", "Strength", "Armor", "MovementZone", "SpeedType",
      "BuildTimeMultiplier", "OwnerFlags", "RequiredHouses",
      "ForbiddenHouses", "Cloakable", "Crusher", "OmniCrusher",
      "DetectDisguise", "ResourceGatherer", "OpenTopped",
      "ValidWeaponCount", "ValidEliteWeaponCount",
      "Weapons", "EliteWeapons", "Prerequisite",
      "VeteranAbilities", "EliteAbilities",
    })
    if not good then error(detail) end
    if #t.Weapons ~= t.ValidWeaponCount or #t.EliteWeapons ~= t.ValidEliteWeaponCount then
      error("Weapons/EliteWeapons must contain exactly Valid*WeaponCount entries")
    end
    if t.ValidWeaponCount > 18 or t.ValidEliteWeaponCount > 18 then
      error("vanilla arrays have at most 18 slots")
    end
    for _, w in ipairs(t.Weapons) do
      if type(w) ~= "string" or w == "" then error("empty weapon slot returned") end
    end
    if #t.VeteranAbilities ~= 18 or #t.EliteAbilities ~= 18 then
      error("VeteranAbilities/EliteAbilities must contain 18 bits")
    end
    if World.GetTechnoType("THIS_ID_DOES_NOT_EXIST") ~= nil then
      error("unknown techno id must return nil")
    end
  end)
  record("T13", "World.GetTechnoType (extended)", ok, err)

  -- T14: 100 deterministic invalid/empty IDs — no AV, no Lua error, all nil.
  -- Deterministic on purpose: math.random()/os.time() would break CnCNet sync.
  ok, err = pcall(function()
    for i = 1, 100 do
      local bad = string.format("LUAAPI_INVALID_ID_%03d", i)
      if World.GetWeaponType(bad) ~= nil then error("weapon " .. bad .. " not nil") end
      if World.GetWarheadType(bad) ~= nil then error("warhead " .. bad .. " not nil") end
      if World.GetTechnoType(bad) ~= nil then error("techno " .. bad .. " not nil") end
    end
    for _, f in ipairs({ World.GetWeaponType, World.GetWarheadType, World.GetTechnoType }) do
      if f("") ~= nil then error("empty id must return nil") end
    end
  end)
  record("T14", "100 invalid IDs (nil, no AV)", ok, err)

  -- T15: Verses are fractional multipliers (1.0 = 100%).
  ok, err = pcall(function()
    local wh = World.GetWarheadType("HollowPoint")
    if type(wh) ~= "table" or type(wh.Verses) ~= "table" or #wh.Verses ~= 11 then
      error("HollowPoint.Verses must have 11 entries")
    end
    if math.abs(wh.Verses[1] - 2.0) > 0.0001 then
      error("expected Verses[1] = 2.0 (200%), got " .. tostring(wh.Verses[1]))
    end
    if math.abs(wh.Verses[4] - 0.01) > 0.0001 then
      error("expected Verses[4] = 0.01 (1%), got " .. tostring(wh.Verses[4]))
    end
  end)
  record("T15", "Verses fractional format", ok, err)

  local pass, fail = 0, 0
  for _, r in pairs(results) do
    if r.ok then pass = pass + 1 else fail = fail + 1 end
  end
  log("SUMMARY PASS=%d FAIL=%d (static contract checks only)", pass, fail)
end

function M.Update(frame)
  if not state.started then
    state.started = true
    state.run_at = frame + 30
    log("loaded; P0 contract checks scheduled at frame %d", state.run_at)
    return
  end
  if not state.done and frame >= state.run_at then
    state.done = true
    run_tests()
  end
end

return M
