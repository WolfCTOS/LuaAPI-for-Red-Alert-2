-- yrpp_bindings_test - smoke test for the generated read-only YRpp surface.
-- Enable by adding "yrpp_bindings_test" to mods/active_mods.txt (LMM does it).
-- Self-contained: does not use mods/pilot_trigger_tag or any other mod.
--
-- For every class in the YRpp table it prints the number of live objects and
-- reads every field/method of the first element. Every call is wrapped in
-- pcall, so a single bad offset reports as FAIL instead of aborting the run.
-- Results go to LuaAPI.log.

local M = {}

local state = { started = false, run_at = nil, done = false }

local function log(fmt, ...)
  print("[yrpp_bindings_test] " .. string.format(fmt, ...))
end

local function describe(value)
  local t = type(value)
  if t == "number" or t == "boolean" or t == "string" then
    return t .. "=" .. tostring(value)
  end
  if t == "userdata" then return "userdata" end
  return t or "nil"
end

local function sorted_class_names(yrpp)
  local names = {}
  for name, entry in pairs(yrpp) do
    if type(entry) == "table" then names[#names + 1] = name end
  end
  table.sort(names)
  return names
end

local counts = { classes = 0, enumerated = 0, objects = 0, reads = 0, fails = 0 }

local function read_members(class_name, object, entry)
  local members = entry.Members
  if type(members) ~= "table" then
    log("%s: no Members list (generator regression?)", class_name)
    counts.fails = counts.fails + 1
    return
  end
  local parts = {}
  for i = 1, #members do
    local name = members[i]
    local ok, value = pcall(function() return object[name](object) end)
    counts.reads = counts.reads + 1
    if ok then
      parts[#parts + 1] = string.format("%s=%s", name, describe(value))
    else
      counts.fails = counts.fails + 1
      parts[#parts + 1] = string.format("%s=ERR(%s)", name, tostring(value))
    end
  end
  log("%s[0] %d reads: %s", class_name, #members, table.concat(parts, " "))
end

local function run_tests()
  local yrpp = YRpp
  if type(yrpp) ~= "table" then
    log("FAIL YRpp global missing - generated bindings did not register")
    counts.fails = counts.fails + 1
    return
  end

  local names = sorted_class_names(yrpp)
  log("classes registered: %d", #names)

  for _, class_name in ipairs(names) do
    counts.classes = counts.classes + 1
    local entry = yrpp[class_name]
    if type(entry.GetCount) == "function" then
      local ok, count = pcall(entry.GetCount)
      if not ok then
        counts.fails = counts.fails + 1
        log("%s: GetCount FAIL (%s)", class_name, tostring(count))
      else
        counts.enumerated = counts.enumerated + 1
        counts.objects = counts.objects + count
        log("%s: %s objects", class_name, tostring(count))
        if count > 0 then
          local ok2, object = pcall(entry.GetByIndex, 0)
          if not ok2 or object == nil then
            counts.fails = counts.fails + 1
            log("%s: GetByIndex(0) FAIL (%s)", class_name, tostring(object))
          else
            read_members(class_name, object, entry)
          end
        end
      end
    else
      -- No engine array: the class is only reachable through a pointer field of
      -- another class, so there is nothing to enumerate here.
      log("%s: no enumeration array (reachable only through fields)", class_name)
    end
  end

  log("SUMMARY classes=%d enumerated=%d objects=%d reads=%d fails=%d",
      counts.classes, counts.enumerated, counts.objects, counts.reads, counts.fails)
end

function M.Update(frame)
  if not state.started then
    state.started = true
    state.run_at = frame + 30
    log("loaded; read-only YRpp walk scheduled at frame %d", state.run_at)
    return
  end
  if not state.done and frame >= state.run_at then
    state.done = true
    local ok, err = pcall(run_tests)
    if not ok then
      log("FAIL run aborted: %s", tostring(err))
    end
  end
end

return M
