#pragma once

struct lua_State;

namespace LuaAPI {
namespace CellLabels {

// Draw-only, client-local text labels anchored to map cells.
//
// Motivation: crates are CellClass overlays, not TechnoClass objects, so the
// existing DrawHealthBar / DrawAsVXL hooks cannot reach them. This module
// hooks CellClass::DrawOverlay (0x47F6A0) and, after the engine draws the
// overlay, paints a short label above it (e.g. a crate countdown).
//
// Nothing here writes simulation state; labels are cosmetic and per client, so
// the feature is CnCNet-safe.
//
// Extends the existing Engine table:
//   Engine.SetCellLabel(x, y, text [, color [, dy]]) -> boolean
//   Engine.ClearCellLabel(x, y)                      -> boolean
//   Engine.ClearCellLabels()                         -> integer (0)
//   Engine.GetCellLabelCount()                       -> integer
//
// `color` is a 0xRRGGBB value (default white). `dy` is the vertical offset in
// pixels from the engine-provided overlay anchor (default -30, i.e. above).
bool Install();

// Drops every label. Called on session reset so cell pointers from the
// previous match never leak into the next one.
void ClearAll();

void RegisterBindings(lua_State* L);

} // namespace CellLabels
} // namespace LuaAPI
