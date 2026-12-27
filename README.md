# RDR Animal Tracker (`RDR.AnimalTracker.asi`)

Standalone `.asi` plugin (no ScriptHookRDR dependency) for **Red Dead Redemption (PC - Singleplayer)** that displays native colored dots for live wildlife directly on the **minimap and pause world map** (just like Survivalist Map herb blips), paired with an interactive in-game overlay to filter exactly which animals you want to track.

## Features

- **Native Minimap & World Map Blips**:
  - Uses RDR1's own native blip system (`ADD_BLIP_FOR_ACTOR`, `SET_BLIP_COLOR`, `SET_BLIP_SCALE`) so tracked animals rotate naturally with your minimap and appear on the full pause map.
  - **Colored Dot (`BLIP_WHITE`)** by default tinted in a single high-contrast Cyan (`#22E5FF`) never used by singleplayer events, plus selectable `Animal`, `Target`, `Star`, and `Plant` icons right inside the `F7` -> `Options` tab!
  - **Custom Unified Color or Category Colors**: defaults to a single high-contrast Cyan (`#22E5FF`) never used by singleplayer events, with instant presets (`Cyan`, `Lime Green`, `Magenta`, `Gold`, `Orange`, `White`), full `#RRGGBB` custom hex support in `RDR.AnimalTracker.ini`, or per-category coloring.
  - Never overwrites or removes existing mission, quest, or player-horse blips.
- **Interactive Filter & Options Overlay (`F7`)**:
  - **100% controllable with just Arrow Keys (`↑/↓/←/→`) + `Enter/Space`** — including `Select All` / `Deselect All` rows on every category tab and a dedicated **`Options`** tab to toggle map blips, nearby HUD, dead carcasses, wild horses only, blip icon style, color mode, custom color, and wild preset live in-game!
  - Displays live nearby counts next to every species currently spawned in your area (optional `O` hotkey isolates a single species instantly).
  - Saves your filter and appearance settings automatically to `RDR.AnimalTracker.ini`.
- **Live Area Spawn Detector (Native Engine PopZones)**:
  - Reads RDR1's live `gohPopZone` 3D volumes and `PopSet` tables in real time (`IS_ACTOR_IN_VOLUME`) to display every animal species that can spawn at your exact current location — updating automatically as you walk or ride across regions, riverbanks, and Undead Nightmare zones.
  - Shown both as a compact **"Can spawn here"** section inside the on-screen HUD (toggleable via checkbox in `F7` -> `Options`) and as a dedicated **`Here`** tab plus `HERE` badges inside the `F7` filter menu.
- **Compact Nearby Animals HUD**:
  - Lists the closest matching animals with distance in meters and 8-way compass direction (`NE`, `SW`, etc.) — especially helpful for flying birds and small game hidden in tall grass.
- **Single-Hotkey Design (`F7` Only)**:
  - Uses only `F7` to open/close the Filter & Options menu (avoiding conflicts with other mods like `RDR.EasyGambling.asi`). Map blips, the on-screen HUD, area spawns, dead carcasses, wild horses, icons, and colors are all toggled cleanly with checkboxes right inside `F7` -> `Options`.

## Installation

1. Make sure you have an **ASI Loader** installed in your game folder (e.g. `bink2w64.dll` ASI Loader or `dinput8.dll` from Ultimate ASI Loader).
2. Copy `RDR.AnimalTracker.asi`, `RDR.AnimalTracker.ini`, and the `RDR.AnimalTracker\` folder (`lang\` and `themes\`) directly into your Red Dead Redemption root directory alongside `RDR.exe`.
3. Launch the game and ride into the wilderness! Press `F7` to pick which animals to track and toggle map blips, HUD visibility, area spawns, icons, and colors via checkboxes.

## Building from Source

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
.\build\Release\test_animal_tracker.exe
```
