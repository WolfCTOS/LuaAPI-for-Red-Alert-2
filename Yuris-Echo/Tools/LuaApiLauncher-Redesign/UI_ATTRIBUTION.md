# Yuri's Echo launcher — UI attribution and de-copying record

This folder is a **working copy** of `../LuaApiLauncher` created for a visual
experiment. The original stays untouched and remains the shipped launcher.
Its build deploys into `../deploy/` on purpose, never into `Yuris-Echo/`, so it
cannot overwrite the shipped `Yuri's Echo.exe` / `YurisEcho.dll`.

## What was borrowed

The main menu was written after **RED ECLIPSE / Rise of the Third Power**
(“Soviet Directorate” menu), which is another mod's launcher, not this project:

- three-zone composition: title block on the left, dark menu panel on the right,
  full-bleed art behind;
- caps menu entries, one row per action;
- a footer row inside the panel.

At the time of writing the author has been shown the result. **Permission
status: pending — record the answer here before shipping.**

```text
Inspired by: RED ECLIPSE / Rise of the Third Power (Soviet Directorate main menu)
Contact:     <author> — shown on <date>, answer: <pending / allowed / declined>
Credit line: UI direction inspired by RED ECLIPSE, used with permission.
```

## What was deliberately changed (and why)

The point is to keep the part that was worth copying — the hierarchy — and drop
the part that only identifies the other project.

| Copied artifact | Change in this copy |
|---|---|
| `CnCNet online` + `N/A` footer, verbatim | Footer reports the real state: `CnCNet` → `client found` / `no client`, with the reason in a tooltip |
| Diamond chevron on every menu row | Removed; the row keeps its own left accent underline |
| `YURI'S ECHO` / `MAIN MENU` panel header (system chrome) | `ШТАБ ЮРИЯ` / `ДИРЕКТИВЫ` — in-fiction, and not the other mod's `HIGH COMMAND` / `OPERATIONS` |
| `CAMPAIGN MOD / LUAAPI ENGINE` under the title (engine vocabulary on a player-facing screen) | `ПСИОНИЧЕСКИЙ ЛЕГИОН · КАМПАНИЯ`; the engine name moved to the footer status line |
| All nine rows at equal weight | `SKIRMISH` is a primary action: taller filled plate, SemiBold label |
| `EXIT` | `Закрыть лаунчер` — it closes the launcher, not the game, and it no longer matches the other mod's wording |
| Mod count printed as a headline on the skirmish screen | Only shown when it is not zero |

Everything else — palette, hard-edged panel, typography, art, `MOD MANAGER` —
was already this project's own and is unchanged.

## Additional changes in this copy

1. **OPTIONS no longer jumps to VIDEO & SOUND after SAVE.** The save handler re-reads
   `RA2MD.INI` by calling `ShowOptions()`, which ended with `SwitchTab(0)`. The active
   tab is now remembered (`_optionsTab`) and restored on that reload; opening OPTIONS
   from the main menu still starts on the first tab.

2. **Player table: "Random" fits.** The START column was 48 px, and a combo box spends
   34 px on its own chrome, so "Random"/"Случайно" was clipped to "R…". START is 96 px,
   DIFFICULTY 92, FACTION 104, COLOR 80; the maps column lost 28 px and the settings
   column 32 px to pay for it.

3. **Map previews are sharp.** The stored preview is 138x72 ... 178x97, so it is always
   upscaled; the Image now uses `BitmapScalingMode="NearestNeighbor"`, which keeps the
   pixel art crisp instead of blurring it. A genuinely high-resolution preview is a
   different feature: it has to be *rendered* from `IsoMapPack5` plus the tileset art
   and palette, which is what the CnCNet client does. The stored preview cannot be
   made sharper than it is.

4. **Countries now come from the rules.** A retail install keeps `rulesmd.ini` inside
   a MIX, so the loose-file read always failed and the launcher fell back to
   `Resources\GameOptions.ini` (America, Russia). `MixArchive.cs` reads MIX archives
   with a plain index (identified by `10 + count*12 + bodySize == fileLength`), and
   `RulesCountries` takes the first entry whose payload contains `[Countries]`, in
   override order (`expandmd##` by descending number, then `ra2md.mix`). Verified on
   the installed mod: rules read from `expandmd01.mix` (743 215 bytes), 10 countries -
   America, Asian Alliance, France, Germany, Great Britain, African Empire, Arab Union,
   Latin Confederation, Russia, YuriCountry.

   Limitation: stock `ra2md.mix` has a **Blowfish-encrypted index**, which this reader
   skips instead of misreading. If a mod ships no rules of its own, the launcher keeps
   the old fallback list until `rulesmd.ini` is extracted next to the launcher (that
   path already worked and still takes priority).

5. **Map previews now come out of the map itself.** The launcher used to look for a
   `<map>.png` next to the file, which no real map package has, so the battle setup
   screen showed an empty box for every map. The engine's own data is now decoded:

   ```text
   [Preview]     Size=0,0,137,71        ; dimensions
   [PreviewPack] base64 lines           ; each line -> LZO1X chunk
                 uint16 compressed, uint16 uncompressed, bytes
                 -> raw 24-bit RGB, width*height*3 bytes
   ```

   Implemented in `MapPreviewLoader.cs` (container + size resolution) and `Lzo.cs`
   (LZO1X decompressor, ported from the miniLZO reference; bounds-checked).
   Verified against `Barrel.mmx` (138x72), `Deadman.mmx` (138x64),
   `Break.mmx` (178x97), `amazon.mmx` (138x89) - each decompresses to exactly
   `W*H*3` bytes and renders as a recognisable map with the start markers on top.
   The same decoder handles `[IsoMapPack5]` (checked: 11-byte tile records come out
   with a clean structure), so it is not a preview-only hack.

6. **Menu rows reduced.** 44 -> 32 px tall (primary 52 -> 40), panel 372 -> 344,
   button 312 -> 300. The previous size was reading heavier than the reference.

7. **Rules expanded from 4 to 8**: crates, MCV redeploy, build-off-ally and allies
   were already in the settings model and written to `spawn.ini`, but were never
   shown in the UI. The in-game dialog still has more (fog of war, stolen tech,
   naval combat, meteor storm, ...), which would need spawn keys this launcher does
   not own yet.

8. **Broken strings repaired.** `MainWindow.xaml.cs` carried five permanently mangled
   literals (the empty map list / "no preview" branch) that rendered as `????` / `♦♦♦♦`
   in the battle setup screen. They are pre-existing - the shipped source has the same
   bytes - and were replaced with correct text, with English entries added to
   `Localization.cs`. Also added the missing English keys `Скорость: {0}` and the
   speed-limit notes, which leaked Russian (`Скорость: 6`) into the English UI.

9. **Dev entry points**: `--open-skirmish`, `--shot <png>`, `--preview <map> <png>`,
   `--unpack <map> <section> <out>`. No effect on normal use.

## How to look at it

```powershell
dotnet build LuaApiLauncher/LuaApiLauncher.csproj -c Release
# artifacts land in ../deploy/, never in Yuris-Echo/
deploy\"Yuri's Echo.exe"                                  # main menu
deploy\"Yuri's Echo.exe" --open-skirmish                  # battle setup
deploy\"Yuri's Echo.exe" --shot screenshots\main-menu.png # headless screenshot
```

Rendered screenshots: `screenshots/main-menu.png`, `screenshots/battle-setup.png`.

`deploy\gamemd.exe` is a **0-byte placeholder** created only so the launcher can be
run outside a game installation (the launcher enables Skirmish on `File.Exists`).
Delete it if you copy this folder onto a real installation.

## Not done here

- **Rules parity with the in-game skirmish dialog** is still not reached: fog of war,
  stolen tech, naval combat, con-yard start, meteor storm, hide starts and effects
  would need spawn keys this launcher does not write yet.
- **Weather / time of day**: the in-game dialog sets them, the launcher does not.
