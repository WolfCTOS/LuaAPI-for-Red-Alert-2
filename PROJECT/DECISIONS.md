# Decisions

> Lightweight architectural decision log. Record a decision only once it is actually made.
> Do not duplicate decisions already documented in `PROJECT/ROADMAP.md`, `PROJECT/CHANGELOG.md`, or `docs/ENGINEERING_LESSONS.md` — reference them instead.

## Decision format

### [DATE] — [TITLE]

Status: PROPOSED / ACCEPTED / REJECTED / SUPERSEDED

Context:
Why the decision was considered.

Decision:
What was decided.

Reason:
Why.

Alternatives considered:
What else was considered.

Consequences:
What this decision changes or constrains.

---

### 2026-09-20 — Repository is the source of truth; feature freeze until Gate 1 items close

Status: ACCEPTED

Context:
Several recent results existed only in conversational context (assistant chat
history), not in repository documents. The project workflow
(`idea → documentation → gate → source audit → implementation → harness →
live verification → evidence → showcase`) requires the repository itself to
answer what is implemented, verified, experimental, blocked, and gated. A
project-level Gate 1-3 plan did not exist anywhere in the tree.

Decision:
1. Temporary feature freeze: no new features until Gate 1 documentation
   open items in `PROJECT/GATES.md` are closed.
2. `PROJECT/GATES.md` is created as the single source of truth for the
   Gate 1 (Foundation/Reliability) → Gate 2 (Runtime Capability) →
   Gate 3 (Alpha Showcase) lifecycle, with pass/fail criteria and honest
   current statuses. Milestone sub-gates remain in `PROJECT/ROADMAP.md`;
   experiment gates stay with their experiments.
3. The next research direction — Dynamic Unit Behavior (existing units,
   runtime decisions, no new intrinsic abilities) — is documented as a
   hypothesis with a stress-tested candidate matrix and DU-1..DU-4 research
   gates in `FSM/DYNAMIC_UNIT_BEHAVIOR.md`. No implementation before the
   DU-1 capability audit.
4. Conversation-only findings must be moved into the appropriate repository
   document at session end (standing rule; first instance: the 20–30-Rhino
   attribution recorded in `FSM/VERIFICATION.md`).

Reason:
Evidence discipline degraded when the operative plan lived in chat context:
statuses could not be re-derived from the tree, and the next session could
not distinguish verified claims from in-flight ones.

Alternatives considered:
- Continue as-is with assistant context as the plan (rejected: not durable,
  not reviewable, not shareable).
- Invent a new generic process model (rejected: the workflow above is the
  project's real lifecycle; gates must represent it, not an abstract one).

Consequences:
- Gate statuses are now checkable in-tree; PASS states must not be invented.
- New experiments (including DU-2+) enter only after the Gate 1 documentation
  reset plus their own gate artifacts.
- Per-candidate Ares/Phobos stress tests are mandatory before any DU
  implementation selection.

---

### 2026-09-20 — Gate 1 item 2: bounty_hunter removed from the default active stack; archived in place as a historical reference mod

Status: ACCEPTED

Context:
`bounty_hunter` ships in `scripts/active_mods.txt` but cannot function in the
current build, for three independent reasons (all source-verified):
(1) it defines `OnPreDamage` as a mod-table method, while the current build
dispatches engine event callbacks via global lookup only (`API.md`, Callback
Model); (2) `OnPreDamage` itself is not wired (collected, never invoked —
`FSM/CAPABILITIES.md` conflict note); (3) its credit call
`house_AddCredits(ownerHouse, 50)` matches no binding (the API is the method
`house:AddCredits`), and `lastDamagedTechno.Owner` is not a Lua-exposed field.
The mod is silent in-game while being presented in-tree as the combat-economy
demo (the `+$50` README/Case-Study-2 recipe derives from it).

Decision:
1. Remove `bounty_hunter` from `scripts/active_mods.txt` (config-only; no
   behavior change — it had none).
2. Keep the mod source in the tree, marked INERT via a header disclaimer that
   records all three failure reasons and the disposition. No logic edit, no
   rewrite, no deletion.
3. Repairing it is a candidate future cleanup task (global callback +
   aftermath-polling bounty, per the proven Command Authority pattern) —
   explicitly NOT done during the Gate 1 documentation reset, since the fix
   is a code change and the reset is documentation-only.

Reason:
Criterion 1.2 (every default-stack entry functions or is documented inert with
a decision). Keeping it enabled presented a non-working mod as a feature;
keeping it in the tree preserves initial-release history without pretending it
works.

Alternatives considered:
- Fix the mod now (rejected: code change during a documentation-only reset;
  also `OnPreDamage` remains unwired, so only the aftermath-polling variant
  would work — that is a new feature, not a doc fix).
- Delete the mod (rejected: destroys the historical record the FSM archive
  references; the mod documents an era of the callback model).
- Leave enabled with only a header (rejected: criterion 1.2 wants the default
  stack to be functional or explicitly decided; a silently loaded inert mod
  fails that).

Consequences:
- The default stack is now `barrel_elevation_diag`, `command_authority`,
  `target_reselect` — all with live evidence on record.
- Case Study 2 (`PROJECT/CAPABILITIES.md`) already carries the inert/stale
  caveat; the recipe remains marked non-functional.
- If `OnPreDamage` wiring lands (post-Gate-3 decision), revisit this mod
  before any shield/bounty showcase work.

---

### 2026-09-20 — Gate 1 item 5: undocumented extras documented in API.md as an "Implemented Extras" section, graded UNVERIFIED LIVE where no consumer exists

Status: ACCEPTED

Context:
Source sweep found implemented capabilities absent from `API.md`:
`Engine.WeaponExists` (`src/lua_engine.cpp:394`), `Engine.SetHudMuted`/
`Engine.IsHudMuted` (`src/lua_engine.cpp:355/368`), the global `WeaponOverride`
table with Set/Get/Clear plus the `GetPrimaryWeapon` hook
(`src/weapon_override.cpp:163-286`), `World.GetAircraft` and
`World.GetSelectedUnits`/`GetSelectedTechnos` (`src/bindings_techno.cpp:1541/
1574/1602`). Only `World.GetSelectedUnits` has a live consumer on record
(`dynamic_objective_defense`, Gate 12.2). `Game.GetDebugHudText` was already
documented. Per the no-fake-verification rule, existence in source does not
make a capability VERIFIED.

Decision:
1. Add an "Implemented Extras (undocumented until 2026-09-20)" section to
   `API.md` covering exactly the bounded list above — the sweep is closed with
   this list, not left open-ended.
2. Grade each entry: implemented + source-verified; UNVERIFIED LIVE unless a
   live consumer exists on record; flagged as dev/diagnostic helpers first.
3. Do not promote any of them to the marketing feature list; do not build
   showcases on them before live verification.

Reason:
Criterion 1.1 (docs vs source: undocumented-but-implemented surface is a
contradiction class). A bounded, honestly-graded section closes the known gap
without pretending unknown behavior is known.

Alternatives considered:
- Mark them dev-only and leave undocumented (rejected: the contradiction
  remains — a binding that exists but is invisible is worse than one that is
  documented with an honest grade).
- Full per-binding live verification now (rejected: runtime work, out of
  scope for the doc reset; each needs its own live probe like the QueueUnit
  gate).

Consequences:
- `API.md` now matches the binding surface for the known-extras class.
- Any future consumer of `WeaponOverride`/HUD-mute/`GetAircraft` must first
  produce live evidence before claiming behavior.
- The extras section carries a "record, don't rely silently" note for future
  undocumented bindings.

### 2026-12-28 - SemVer with patch releases; milestone and mod versions are independent

Status: ACCEPTED (owner decision; extracted and updated from the
2026-11-10 draft in PR #23, whose then-canonical `2.0.0` line was
superseded by the December 0.3.0 reset)

Context:
The project/API version has a single source of truth:
`project(LuaAPI VERSION 0.3.0)` in `CMakeLists.txt` generates
`LuaAPI/version.hpp`; `Engine.version`, the GUI watermark, README,
`PROJECT/CHANGELOG.md` and `API.md` all read the version from it. The
injector/manager (`src/injector_gui.cpp`) carries its own UI version
string (`v1.3` chip) - that is an internal launcher label, not a LuaAPI
release line. Historical pre-reset numbering (Alpha milestones,
`v0.1.0`/`1.0.0`/`2.0.0` era tags) remains as history; those tags were
never pushed to GitHub and are not part of the current line. Beta is the
lifecycle stage, tracked separately from the numeric version.

Decision:
1. Public LuaAPI versions follow SemVer `MAJOR.MINOR.PATCH`:
   MAJOR for incompatible public API changes, MINOR for
   backward-compatible public API additions, PATCH (`x.y.1`, e.g.
   `0.3.1`) for backward-compatible bug fixes. Patch releases are a
   supported, expected release vehicle - the next fix release on the
   current line is `0.3.1`, not a MINOR bump.
2. The current line is `0.3.x` (released `0.3.0`, December 2026).
   A version changes only when a release is cut; day-to-day commits on
   `main` do not bump the version, and `main` ahead of the last release
   is unreleased development, not a released version.
3. Milestone numbers (historical Alpha M1-M16, Beta milestones) and
   mod/showcase versions (Smart AI, LMM, Yuri's Echo) are independent
   counters. Completing a milestone, or releasing a mod, does not by
   itself increment the LuaAPI version.
4. Git tags and GitHub Releases are created only for actual releases
   (`vX.Y.Z`), plus `archive/*` preservation tags (next decision).
   Local-only tags from superseded numbering lines are deleted, not
   pushed.

Reason:
Single-version truth prevents the recurring confusion between
milestone numbers, internal UI strings, mod versions and release
versions. Explicit PATCH releases make small bug fixes shippable
without pretending an API milestone happened.

Alternatives considered:
- Minor-only releases (fixes batched into the next `x.y.0`; the
  de-facto model through 0.3.0) - rejected by owner decision
  2026-12-28: batched fixes delay known fixes behind unrelated work.
- Renumbering historical tags into the current line - rejected:
  history stays history.

Consequences:
- Bug-fix work on the 0.3 line targets `0.3.1` (tag + GitHub Release +
  ModDB file update at release time, not before).
- README/API must distinguish the released build from unreleased
  `main` development; unreleased `main` API is never advertised as
  part of the last release.

### 2026-12-28 - GitHub branch hygiene: archive tags before deletion, one frozen topic branch

Status: ACCEPTED (owner decision, GitHub tidy-up 2026-12-28)

Context:
By Dec 2026 the remote carried 11 branches: merged web-editor branches,
the active development branch ahead of `main`, two stale November
docs PR branches (#23 SemVer, #24 FSM migration), a pre-0.3.0 archive
branch, an in-repo `Yuris-Echo` dev branch, the intentionally unshipped
`feature/yrpp-bindings` surface, and the finished `lmm-0.4.1` packaging
branch. `main` no longer reflected current development.

Decision:
1. `main` is the default, released-line branch. Development lands by
   PR to `main`, then the topic branch is deleted.
2. No unmerged branch is deleted before an annotated `archive/*` tag
   pointing at its tip is pushed. Merged branches (already ancestors
   of `main`) may be deleted directly.
3. Exception, kept frozen: `feature/yrpp-bindings` stays as a
   long-term topic branch (full generated YRpp surface, intentionally
   not shipped; individual bindings are ported from it by separate
   decisions). It is not merged wholesale.
4. Applied 2026-12-28: PR #36 merged
   `feat/smart-ai-production-control` (`917d9af`) to `main` as branch
   hygiene only - no new release, no ModDB update. Archive tags were
   pushed for `lmm-0.4.1`, `docs/0.3.0-release-prep`,
   `docs/semver-alignment` (PR #23), `docs/fsm-principles-migration`
   (PR #24), `Yuris-Echo` and `archive/main-pre-0.3.0`; those branches
   and the merged `WolfCTOS-patch-1/2` and `feat/...` branches were
   then deleted. Local never-pushed tags `v0.1.0-alpha`, `v1.0.0`,
   `v2.0.0` were deleted locally.

Reason:
GitHub must show one obvious default line. Archive tags preserve every
deleted tip (re-creatable as a branch in one command) without keeping
11-way branch clutter that misstates what is current.

Alternatives considered:
- Keep stale branches as-is - rejected: `main` stopped being truthful.
- Delete without archive tags - rejected: unmerged tips would be
  recoverable only via PR refs/reflog, which is fragile.

Consequences:
- Branch deletion is safe and boring: check for an `archive/*` tag
  first, always.
- Forsaken work (e.g. the docs restructure in
  `archive/docs-0.3.0-release-prep`) remains reachable by tag and can
  be revived by branching from it.

### 2026-12-28 - FSM/Gate docs migration (PR #24) reviewed and not adopted wholesale

Status: ACCEPTED (review outcome; supersedes the PR #24 proposal)

Context:
PR #24 (2026-11-10, tip `5be2824`, preserved as
`archive/docs-fsm-principles-migration`) proposed migrating gameplay
engineering principles from FSM into AGENTS and removing obsolete
Gate-based tracking (deleting `PROJECT/GATES.md` and
`FSM/BOUNTY_HUNTER_GATE.md`, reconciling the FSM mod catalog with the
active stack). Through the December 0.3.0 line, `main` kept
`PROJECT/GATES.md` and the FSM/PROJECT document structure; the
parallel docs restructure in `archive/docs-0.3.0-release-prep`
(archive moves, new docs pages) likewise never landed on `main`.

Decision:
1. Do not merge PR #24 as-is. Close it with a pointer to its archive
   tag; branch deleted after tagging.
2. Current `main` documents remain operative: `PROJECT/GATES.md`,
   `PROJECT/CURRENT_TASK.md`, `docs/AGENTS.md` and the FSM files in
   place. No gate-tracking removal happens by the back door of a
   tidy-up PR.
3. Any future FSM/Gate/docs restructure is a dedicated docs change
   revived from the archive tags, reviewed on its own merits.

Reason:
The November proposal predates the 0.3.0 release line that shipped
with the existing structure. Adopting it silently inside a branch
hygiene pass would rewrite project tracking without a deliberate
docs decision.

Alternatives considered:
- Merge PR #24 after rebase - rejected: stale (13 behind `main` at
  review), and its central deletion contradicts the structure the
  0.3.0 release shipped with.
- Delete without archive - rejected: see branch hygiene decision.

Consequences:
- PR #24 closed 2026-12-28; content preserved in
  `archive/docs-fsm-principles-migration`.
- `PROJECT/ROADMAP.md` still contains September `v2.0.0`-era status
  lines; reconciling it with the 0.3.x line is separate documentation
  work, not part of this tidy-up.
