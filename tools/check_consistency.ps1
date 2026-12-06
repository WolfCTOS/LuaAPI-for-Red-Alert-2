# Repo-wide consistency checks for LuaAPI 0.3.0.
# Usage: powershell -File tools/check_consistency.ps1
# Requires ripgrep (rg) on PATH. Informational: historical matches are expected.

$ErrorActionPreference = "Continue"

function Section($name) { Write-Host "`n=== $name ===" }

Section "Lifecycle"
rg -n "std::call_once|ResetSession.*(dead|zero callers|no callers)" --glob "*.md" -g "!archive/*"

Section "Active mods"
rg -n "default stack|active mods" --glob "*.md" -g "!archive/*"

Section "Removed API"
rg -n "SetAmmo|SetHealthRatio|TakeDamage|Disable" --glob "*.md" -g "!archive/*" -g "!MIGRATION*" -g "!FAQ*" -g "!STABILITY_TIERS*"

Section "Events"
rg -n "OnPreDamage|OnUnitDestroyed" --glob "*.md" -g "!archive/*" -g "!EVENT_MODEL*" -g "!MIGRATION*" -g "!FAQ*"

Section "Versions"
rg -n "v2\.0\.0|v1\.1\.0|pre-public Alpha" --glob "*.md" -g "!archive/*" -g "!CHANGELOG*"

Write-Host "`nDone. Classify every match as historical, removal context, or correct current text."
