# Contributing to LuaAPI for Red Alert 2

> **Last updated:** 2026-12-06
> **Target:** Developers wanting to add mods, fix bugs, or improve documentation.

## Overview

Thank you for your interest in contributing! This project enforces strict
audit discipline and a clear "see + decide + command" paradigm. Please read
this guide before submitting a Pull Request.

## 1. Adding a New Mod

If you want to add a new mod to the repository:

1. **Create the mod folder:** `scripts/mods/<your_mod_name>/`
2. **Required files:**
   - `main.lua` (entry point for the mod logic; must return a table)
   - `mod.json` (metadata: name, description, version, dependencies)
3. **Activation:** add `<your_mod_name>` to `scripts/active_mods.txt` to test
   it locally.
4. **API Compliance:**
   - Do **not** use removed APIs (e.g., `SetAmmo`, `TakeDamage`,
     `SetHealthRatio`).
   - Refer to the [Stability Tiers](docs/STABILITY_TIERS.md) and use only
     Stable or Experimental functions.
   - Do not attempt to mutate unit/house state directly; use commands
     (`MoveTo`, `Attack`, `ChronoWarpTo`) or let game mechanics resolve.

## 2. Testing Your Mod

Before submitting a PR, ensure your mod passes basic validation:

1. **Syntax Check:** run `luac -p scripts/mods/<your_mod_name>/main.lua` to
   ensure there are no syntax errors.
2. **In-Game Test:** inject the DLL (`injector.exe` → **Launch**) and run a
   skirmish match. Verify that the mod loads without errors.
3. **Log Check:** check `LuaAPI.log` (next to `LuaAPI.dll`). There should be no
   `[-] Failed to load mod` or `Update error` messages.
4. **Multiplayer Check:** if your mod uses `Update()`, ensure it does not use
   non-deterministic functions (`os.time`, `os.clock`, unseeded
   `math.random`, file I/O). See
   [Troubleshooting §5](docs/TROUBLESHOOTING.md#5-multiplayer-desyncs).

## 3. Documenting Your Mod

Every new mod must be documented:

1. Add a `README.md` or `HOW_TO_USE.txt` inside your mod's folder explaining
   its purpose and behavior.
2. If your mod introduces a new showcase pattern, add an entry to the
   [Showcases Index](docs/SHOWCASES_INDEX.md).
3. Update `scripts/mods/README.md` and/or the showcases index if your mod
   changes the active stack or adds a new category.

## 4. Contributing to C++ / API

If you are modifying the C++ bindings or the Lua engine:

1. **API Freeze:** new bindings must be reviewed against the current API
   freeze policy.
2. **Registration:** ensure the new function is added to the correct
   registration table (e.g., `kTechnoMethods`, `kHouseMethods`) in
   `src/bindings_*.cpp`.
3. **Documentation:** every new public function **must** be added to `API.md`
   with:
   - signature
   - description
   - example usage
   - stability tier (Stable, Experimental, or Internal)
4. **Changelog and archive:** record user-visible changes in
   `PROJECT/CHANGELOG.md`. Never present a removed API as current; historical
   records belong in `archive/`.
5. **Verification:** grep the registration tables to ensure no drift between
   C++ and `API.md`. An automated API coverage check is planned
   (`tools/check_api_coverage.js`, task 4.2).

## 5. Pull Request Checklist

Before opening a PR, verify:

- [ ] Code follows existing formatting and naming conventions.
- [ ] `luac -p` passes for all new/modified Lua files.
- [ ] No removed/deprecated APIs are used.
- [ ] Documentation (`API.md`, `CONTRIBUTING.md`, mod-specific docs) is
      updated.
- [ ] `node tools/check_links.js .` reports 0 broken links.
- [ ] `node tools/check_api_coverage.js .` passes (documented API matches the
      binding tables).
- [ ] `scripts/active_mods.txt` is updated if a new default mod is added.
- [ ] Commit messages are descriptive (e.g.,
      `scripts: add new patrol behavior to smart_ai`).

## 6. Reporting Issues

When reporting a bug or requesting a feature:

1. Search existing
   [GitHub Issues](https://github.com/WolfCTOS/LuaAPI-for-Red-Alert-2/issues)
   first.
2. Provide the LuaAPI version (e.g., `v0.3.0`).
3. Include relevant snippets from `LuaAPI.log`.
4. Provide a minimal, reproducible example of the issue.

## 7. Building from Source

MSVC only, 32-bit x86:

```text
git submodule update --init --recursive
cmake -S . -B build -A Win32
cmake --build build --config Release
```

The build auto-deploys `LuaAPI.dll` + `injector.exe` next to the game. Full
details: [`AGENTS.md`](AGENTS.md).

## 8. Evidence Rules

Keep these categories separate in code, docs and PR descriptions:

- **IMPLEMENTED** — present in source.
- **BUILT** — successfully compiled.
- **STATIC VERIFIED** — behavior supported by code inspection.
- **RUNTIME VERIFIED** — observed in an actual game run.
- **DOCUMENTED** — recorded in the repository.

Never treat one category as another. Code existing does not prove runtime
behavior; a previous log does not verify code written after it.

## Related Documentation

- [API Reference](API.md)
- [Stability Tiers](docs/STABILITY_TIERS.md)
- [Troubleshooting](docs/TROUBLESHOOTING.md)
- [Migration Guide](docs/MIGRATION_0.2_to_0.3.md)
- [Event Model](docs/EVENT_MODEL.md)
- [Agent engineering rules](AGENTS.md)
