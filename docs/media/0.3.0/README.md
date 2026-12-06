# Media Assets for LuaAPI 0.3.0

> **Last updated:** 2026-12-06
> **Status:** Structure created, awaiting actual screenshots

## Overview

This directory contains screenshots, GIFs, and other media assets
demonstrating LuaAPI 0.3.0 features. These assets are used in the README,
showcases, and external documentation.

## Required Assets

### Smart AI Showcase

- [ ] `smart_ai_overview.png` — general view of Smart AI units in action
  (Officer/Commander cycles)
- [ ] `smart_ai_retreat.gif` — animated GIF showing retreat logic under attack
- [ ] `smart_ai_target_reselect.png` — screenshot of dynamic target
  reassessment (Retarget Officer)

### CMIN Probe Showcase

- [ ] `cmin_probe_harvest.png` — Chrono Miner harvesting
- [ ] `cmin_probe_retreat.gif` — animated GIF showing retreat to refinery under
  attack
- [ ] `cmin_probe_return.png` — miner returning to the original harvest location

### General

- [ ] `luaapi_log_example.png` — screenshot of `LuaAPI.log` showing successful
  mod loading
- [ ] `active_mods_txt.png` — screenshot of `scripts/active_mods.txt` with the
  active mods listed

## Naming Convention

- Use lowercase with underscores: `smart_ai_overview.png`.
- Include alt text in Markdown when referencing. From the repository root:
  `![Smart AI Overview](docs/media/0.3.0/smart_ai_overview.png)`.
  From this directory: `![Smart AI Overview](smart_ai_overview.png)`.
- GIFs for animated behavior, PNG for static screenshots.

## Capture Protocol

- Use a clean 0.3.0 install whose DLL matches `BUILD_INFO.md`.
- No debug overlays or development HUD in the frame.
- 1920×1080, PNG for static shots, GIF for motion.
- Smart AI: run medium/hard difficulty so the Officer layer is active.
- CMIN Probe: `scripts/active_mods.txt` = `smart_ai` + `cmin_probe`.

## Where to Embed

- `README.md`: at most 3 images (installation, Smart AI overview, CMIN retreat).
- Showcase documents: the remaining assets.
- Never embed an asset captured from an unverified build.

## How to Add Assets

1. Capture the screenshot/GIF from the game.
2. Place it in this directory (`docs/media/0.3.0/`).
3. Update the checklist above (change `[ ]` to `[x]`).
4. Reference the asset in the appropriate documentation (README, showcases,
   etc.).

## Related Documentation

- [Showcases Index](../../SHOWCASES_INDEX.md)
- [README](../../../README.md)
- [Troubleshooting](../../TROUBLESHOOTING.md)
