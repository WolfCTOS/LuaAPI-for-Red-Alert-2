# Spawn-mode Russian mojibake is a missing `cncnet.fnt`, not an encoding conversion

## Summary

In spawn launches (`gamemd-spawn.exe` + `CnCNet-Spawner.dll`, used by the
CnCNet client for multiplayer and by Yuri's Echo for skirmish/campaign/save
loading), Russian in-game text rendered as Latin-1 accents — `Îáúåêò` for
`Объект` — while the same install rendered clean Russian in a plain
`gamemd.exe` launch.

The cause is not a CP1251→CP1252 conversion in the spawner. The spawner
patches the game's font filename from `GAME.FNT` to `cncnet.fnt`. When no
`cncnet.fnt` file exists in the game folder, the spawned game cannot load the
intended font and falls back to a Latin font, rendering the Russian CSF
strings (which address glyphs U+00C0–U+00FF) as Latin-1 characters.

Fix: mirror the current `game.fnt` into `cncnet.fnt` before every spawn
launch. Yuri's Echo does this in `LauncherCore.EnsureCnCNetFont()`, called at
the start of `LaunchSpawnedGame` (skirmish, campaign and save loading alike).

## Environment

| | |
|---|---|
| Game | Yuri's Revenge 1.001, Russian localization (Siberian GRemlin / 1C): Russian `game.fnt`, CP1251 `ra2.csf` / `ra2md.csf` |
| Spawner | `CnCNet-Spawner.dll` ("Initialized YRpp Spawner (CnCNet YR, hardened)"), injected by `Syringe.exe` |
| Process | `gamemd-spawn.exe -SPAWN` with `spawn.ini` / `spawnmap.ini` |
| Clean path for comparison | `gamemd.exe -CD` (Syringe + Ares/Phobos/LuaAPI), also used by the CnCNet client's direct game launch |

## Symptom

- Clean `gamemd.exe` launch: loading screen, sidebar and pause text are
  correct Russian.
- Spawn launch: the same text is `Îáúåêò`-style mojibake. Byte-for-byte this
  is CP1251 read as Latin-1: `Объект` = `CE E1 FA E5 EA F2` (CP1251) →
  `U+00CE U+00E1 U+00FA U+00E5 U+00EA U+00F2` = `Îáúåêò`.
- The same spawn chain on an English install shows nothing wrong, because
  CP1252/Latin-1 rendering is correct there.

Ruled out earlier, in order: the CSF/font files themselves (correct Russian,
verified structurally), `Translation=`/`Language=` settings (inert for the
game binary), LuaAPI/Ares/Phobos (clean launches with them are correct),
system codepage (ACP=1251 throughout), and launcher UI language.

## Evidence

### 1. The spawner patches the font filename

`CnCNet-Spawner.dll` carries a Syringe `.patch` section. One record
(triples are `destination address in game`, `size`, `source in DLL`) reads:

```
destination = 0x00818B98   size = 11 (0x0B = strlen("cncnet.fnt") + NUL)
source      = "cncnet.fnt" (in the DLL)
```

At `0x00818B98` in both `gamemd.exe` and `gamemd-spawn.exe` sits the string
`GAME.FNT`. Syringe applies the record at injection time, so the spawned
game goes looking for `cncnet.fnt` — in our install, a file that does not
exist. (The CnCNet client ships/applies its own `cncnet.fnt` together with
its English CSF set, which is why its own spawn matches never hit this.)

### 2. The Russian font addresses Cyrillic through U+00C0–U+00FF

Parsing `game.fnt` (`fonT` header at `0x00`, Unicode table at `0x1C`,
symbol data at `0x2001C`):

- `U+00CE` bitmap is a Cyrillic О oval; `U+00C1` is Б; `U+00E1` is б.
- `U+041E` / `U+0411` (proper Cyrillic codepoints) have **no glyphs** —
  the Russian font puts Cyrillic on the Latin-1 slots.
- `U+00E0` reuses the `a` glyph (Cyrillic а).

So a Russian CSF string, whose decoded codepoints are the CP1251 bytes at
U+00C0–U+00FF, renders correctly **iff** the Russian font is the one loaded.
With `cncnet.fnt` missing, the fallback Latin font draws those same
codepoints as `Î`, `á`, `ú`… — the observed mojibake. No transcoding of the
strings is involved at any point.

## Fix

`LauncherCore.EnsureCnCNetFont()` runs before every spawn launch:

```csharp
var source = Path.Combine(Root, "game.fnt");
var target = Path.Combine(Root, "cncnet.fnt");
if (File.Exists(source) && (!File.Exists(target) || !SameBytes(source, target)))
{
    File.Copy(source, target, overwrite: true);
    LauncherLog.Step("launch", "cncnet.fnt synced from game.fnt for spawn font loading");
}
```

Mirroring (rather than copying once by hand) matters: the CnCNet client may
replace or remove `cncnet.fnt` during its own launches, and the sync makes
Yuri's Echo self-healing. The font file is rendering-only — it does not
participate in game sync, so mirroring the active `game.fnt` is safe for
multiplayer as well; English installs simply mirror their English font.

Interim workaround that led here: providing `cncnet.fnt` as a copy of the
Russian `game.fnt` in the game folder (one file copy) made spawn launches
render Russian correctly with no code change.

## Verification

2026-12-08, Russian install, Yuri's Echo skirmish button:

- Match autostarts from `spawn.ini` exactly as before (map, players,
  credits, speed, superweapons from the launcher UI applied).
- Loading screen, sidebar and pause text are clean Russian — no mojibake.
- `launcher.log` shows the spawn exec line; `cncnet.fnt` in the game folder
  is byte-identical to `game.fnt`.

## Notes

- Do not delete `cncnet.fnt` from a working install; if it disappears, the
  launcher recreates it on the next spawn launch, but a CnCNet-online
  session in between would render with the Latin fallback until then.
- The clean (non-spawn) launch path never had this bug: `gamemd.exe` loads
  `game.fnt` directly, with no filename patch.
- Rejected explanations that cost time earlier: `Translation=ru` in
  `ra2md.ini`, launcher `Language`, replacing the font/CSF pair, system
  ANSI codepage, and blaming LuaAPI's `StringTable` detour (transparent;
  clean launches with LuaAPI injected are correct).
