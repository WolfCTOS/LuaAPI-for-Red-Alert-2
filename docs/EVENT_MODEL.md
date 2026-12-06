# Event Model in LuaAPI 0.3.0

> **Last updated:** 2026-12-06
> **Status:** Accurate for 0.3.0 (commit `87aaad8`)

## Overview

LuaAPI 0.3.0 uses a simplified event model. Only a subset of callbacks are
actually invoked by the engine. This document clarifies which events work and
which do not.

Two naming rules matter:

- `Update(frame)` is a **method on the table returned by `main.lua`**.
- `OnScenarioStart` and `OnDebugCommand` are looked up as **globals**.
  Defining `MOD.OnScenarioStart` never fires.

## Called Events

These callbacks are invoked by the engine:

### `Update(frame)`

- **Frequency:** every logical frame (once per `Unsorted::CurrentFrame` change)
- **Purpose:** main game loop callback for mods
- **Usage:** polling, state tracking, AI logic
- **Example:**

  ```lua
  function MOD.Update(frame)
      for _, unit in ipairs(World.GetUnits()) do
          if unit:IsAlive() then
              -- Check unit state every logical frame
          end
      end
  end
  ```

### `OnTick(frame)`

- **Frequency:** every logical frame
- **Purpose:** loader-owned frame dispatcher (`scripts/init.lua`)
- **Usage:** do not override; reserved for the loader. It fans out to each
  mod's `Update(frame)` inside per-mod `pcall` error isolation. A mod-defined
  global `OnTick` is overwritten by the loader and breaks dispatch for every
  mod.

### `OnScenarioStart()`

- **Frequency:** once at logical frame 1
- **Purpose:** initialization when a scenario begins
- **Usage:** setup, logging, initial state. Must be a **global** function.
- **Example:**

  ```lua
  function OnScenarioStart()
      Engine.PrintMessage("Scenario started")
  end
  ```

### `OnDebugCommand(text)`

- **Frequency:** manual trigger (debug only)
- **Purpose:** debug/testing callback
- **Usage:** trigger debug actions from the console. Global function.

## NOT Called Events

These callbacks are also looked up as **globals**, but they are **collected
and never invoked** due to missing invocation sites in the current build:

### `OnPreDamage`

- **Status:** collected but never called
- **Reason:** no invocation site is wired in this build (no `ReceiveDamage`
  hook reaches Lua)
- **Workaround:** poll `unit:GetHealth()` in `Update()` and detect health
  changes manually

**Example workaround:**

```lua
local lastHealth = {}

function MOD.Update(frame)
    for _, unit in ipairs(World.GetUnits()) do
        if unit:IsAlive() then
            local id = unit:GetId()
            local currentHealth = unit:GetHealth()

            if lastHealth[id] and currentHealth < lastHealth[id] then
                local damage = lastHealth[id] - currentHealth
                -- Handle damage event manually
                Engine.PrintMessage(
                    "Unit " .. id .. " took " .. damage .. " damage")
            end

            lastHealth[id] = currentHealth
        end
    end
end
```

### `OnUnitDestroyed`

- **Status:** never dispatched
- **Reason:** unreachable branch; nothing queues this event
- **Workaround:** keep an ID set and diff it every frame in `Update()`

**Example workaround:**

```lua
local trackedUnits = {}

function OnScenarioStart()
    for _, unit in ipairs(World.GetAllUnits()) do
        trackedUnits[unit:GetId()] = true
    end
end

function MOD.Update(frame)
    local currentUnits = {}
    for _, unit in ipairs(World.GetAllUnits()) do
        if unit:IsAlive() then
            currentUnits[unit:GetId()] = true
        end
    end

    for id in pairs(trackedUnits) do
        if not currentUnits[id] then
            -- Unit was destroyed
            Engine.PrintMessage("Unit " .. id .. " was destroyed")
            trackedUnits[id] = nil
        end
    end
end
```

## Savegames

`OnScenarioStart()` does **not** fire when a savegame is loaded, and a savegame
load inside one scenario does not reset the Lua VM. Keep a frame-backwards
guard and restore your runtime state yourself if the mod needs it.

## Design Rationale

Why are some events not called?

1. **No invocation site:** the current build has no dispatch path wired for
   these events. This is an implementation state, not a claim that the engine
   can never support them.
2. **Predictability:** polling in `Update()` is deterministic and easy to
   reason about.
3. **Simplicity:** fewer callbacks = smaller API surface = easier to maintain.

## Best Practices

1. **Use `Update(frame)` for all reactive logic** — it is the only reliably
   dispatched mod-table callback.
2. **Cache state between frames** — use tables to track changes.
3. **Avoid heavy computation in `Update()`** — it runs every logical frame.
4. **Use `OnScenarioStart()` for initialization** — runs once per match, but
   not on savegame load.

## Migration from 0.2.x

If your 0.2.x mod relied on damage or death callbacks, see the
[Migration Guide](MIGRATION_0.2_to_0.3.md#event-model-changes) for detailed
examples.

## Related Documentation

- [API Reference](../API.md) — full callback signatures
- [Migration Guide](MIGRATION_0.2_to_0.3.md) — upgrade path from 0.2.x
- [Tutorial](TUTORIAL.md) — how to write mods
