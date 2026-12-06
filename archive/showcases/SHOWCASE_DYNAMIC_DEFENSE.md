> ⚠️ **HISTORICAL** — API changed in 0.3.0
> This document describes features that were removed in version 0.3.0.
> For current API reference, see [API.md](../../API.md).

# Showcase: Dynamic Objective Defense

> **Current-status note (doc sync 2026-09-20):** `dynamic_objective_defense/`
> is not present in the source tree. The record below stands as history
> (Gate 12.2); re-create and re-verify before presenting as current.

**One Lua file. No INI. No TeamTypes. No Triggers. No C++.**

## The Task

Build an autonomous AI defender that protects an oil derrick.

The defender must:

- find the objective automatically;
- receive a manually selected combat unit;
- patrol the objective's flanks;
- detect approaching enemies;
- engage them dynamically;
- return to patrol after the threat is eliminated.

All of this is implemented in a single Lua script.

## How It Works

The mod runs a simple real-time state machine from `Update()`:

1. **Find the objective**  
   Scans `World.GetBuildings()` for an oil derrick (`CAOILD`).

2. **Assign a defender**  
   The defender is assigned manually by the player: select a combat unit and press **Numpad1**. The mod then takes that selected unit as the defender. If no suitable unit is selected, the showcase can spawn an LTNK next to the derrick using `house:SpawnUnit`.

3. **Patrol**  
   The defender continuously moves between two positions on opposite sides of the objective.

4. **Detect and engage**  
   When an enemy enters the defense radius, the defender switches from patrol to combat and issues `unit:Attack`.

   Neutral and civilian units are ignored.

5. **Return to patrol**  
   After the target is destroyed, the defender calls `unit:Stop` and resumes its patrol route.

### Combat Cycle — Runtime Verified

The complete **detect → attack → target eliminated → stop → return to patrol** cycle has been verified in live gameplay against the current LuaAPI build.

The showcase therefore demonstrates a complete closed-loop tactical behavior rather than a scripted sequence: the Lua state observes the current game state, reacts to an approaching hostile unit, issues a native attack command, detects the end of the engagement, and resumes the defensive patrol.

The entire decision loop runs from `Update()` on every logic frame.

**No event hooks are required.**

## API Used

```text
World.GetBuildings
World.GetUnitsInRadius
House.GetPlayer
World.GetSelectedUnits
Input.WasKeyPressed
house:SpawnUnit
house:GetName
house:IsAlliedWith
unit:GetOwner
unit:GetTypeName
unit:GetId
unit:Attack
unit:MoveTo
unit:Stop
unit:IsIdle
```

## The Same Task Without LuaAPI

| Aspect | Ares / Phobos | LuaAPI |
|---|---|---|
| Bind AI to an objective | Waypoints + Triggers | `World.GetBuildings` scan |
| Select the defender at runtime | Player selection + command plumbing | `World.GetSelectedUnits` + `Input.WasKeyPressed` |
| Patrol / attack / return transitions | TeamTypes + ScriptTypes + Triggers | Lua state machine in `Update()` |
| Pick a target at runtime | Limited, workaround-heavy | `GetUnitsInRadius` + `Attack` |
| Change the behavior | Edit INI, rebuild triggers, or ship a DLL | Edit one Lua file and reload |

The important difference is not that Lua replaces every existing RA2 modding technique.

It is that **runtime gameplay logic can now be expressed directly as code**.

## Run It (historical)

The `dynamic_objective_defense` mod is absent from the 0.3.0 tree. This
section is kept only as a record; do not use it as a setup guide.

The original run logged:

```text
[OBJECTIVE]
```
