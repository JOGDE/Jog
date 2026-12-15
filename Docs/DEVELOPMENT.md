# Vectra: development notes

## Working together

Two AI assistants (Claude and Astra) and Jonah work on this repo. To avoid stepping on each other:

1. **Never commit straight to `main`.** Make a branch (`feature/<name>`), push it, open a pull request, and merge when it builds and plays.
2. **Unreal assets (`.uasset`, `.umap`) can't be merged.** Before editing a map or Blueprint, say so (PR description or a note to Jonah) so nobody else edits the same file at the same time. Pull first, edit, push quickly.
3. **Prefer C++ over Blueprint for game logic.** Code merges cleanly; Blueprints don't. Most of Vectra's systems are pure C++ and build their visuals in code.
4. The editor must be **closed** before pulling changes that touch `Content/` on the PC.
5. Keep commits focused, with a message that says what changed and why.
6. Update the **Status** section below when you finish or start something big.

## Building

- UE 5.7, Visual Studio 2022. Open `Vectra.uproject`; it offers to rebuild the module.
- C++ body-only changes can use **Live Coding** (Ctrl+Alt+F11 in the editor). Header/constructor changes need a full rebuild (close the editor, then reopen the project, or build `VectraEditor` in Visual Studio).
- Logs: `Saved/Logs/Vectra.log`.
- Dedicated servers need a **source build of Unreal** (the launcher build can't build server targets).

## Code layout (`Source/Vectra`)

| Folder | What it does |
| --- | --- |
| `Movement/` | `UVectraMovementComponent`: Apex-style sprint, slide, slide-jump, mantle; walkable 48°, step 50 |
| `Variant_Shooter/` | Player character (`AShooterCharacter`), controller, game mode, weapons and projectiles (from the UE template, heavily extended) |
| `Variant_Shooter/Weapons/` | `AShooterWeapon` (patterned recoil, inventory ammo, reload), projectiles |
| `Inventory/` | Items, `UVectraInventoryComponent` (36 slots, hotbar = 0-5), loot containers, interact interface |
| `Building/` | Rust-style building: pieces, snapping, stability, tool cupboard privilege, build/hammer component |
| `Gathering/` | Tools, resource nodes (trees, ores, hemp) spawned per biome from `WorldGen/Vectra_BiomeGrid.txt` |
| `Crafting/` | Recipes, crafting queue, blueprints (monthly save), workbench, furnace, deployable interface, prop kit (code-built models) |
| `UI/` | Slate HUD (`SVectraGameHUD`): hotbar, inventory, loot, crafting, prompts |
| `World/` | POI markers |

## World generation

- `Tools/WorldGen/vectra_worldgen.py` makes the heightmap, biome map and `Vectra_BiomeGrid.txt` (256×256 grid, letters s/d/j/v/w). Slopes are limited with `slope_limit.c` (build: `gcc -O3 -shared -fPIC slope_limit.c -o slope_limit.so`).
- Landscape: 2017×2017, scale 150/150/100, min corner (-151200, -151200).
- Import the heightmap in Landscape mode → Manage → Import, then run `Tools/WorldGen/vectra_map_populate.py` from the editor's Python console to place spawns and POIs.

## Status

**Done and tested in game**
- Apex movement incl. slide-jump momentum
- Looting, inventory, hotbar, death bags
- 4-biome island terrain, walkable everywhere, extra desert/jungle hills, 38 beach spawns, 13 POIs (volcanic POI has the best loot)
- Rust-style building with extra shapes, grades, stability, tool cupboard, doors
- Gathering (rock, stone/metal tools, weak spots, hemp)
- Crafting with queue, workbench level 1, furnace (on/off, smelting, visible fire), deployable pickup/health/support
- Guns use inventory ammo with reload; blueprints learned with scrap, saved per month

**In progress (Claude, branch `wip/survival-locks-teams-chars`, does not compile yet)**
- Bandages, syringes, food, water, berry bushes
- More guns (revolver, SMG, semi rifle, LR-300, bolt action, pump shotgun) with their own recoil patterns; armor
- Workbench levels 2 and 3, storage boxes, sleeping bags
- Teams (invites, team TC access), key locks and code locks
- The 5 characters and their abilities

**Still to do**
- Saving bases/deployables/inventories, weekly wipe with biome reshuffle, wipe countdown
- Tool cupboard upkeep and decay
- Art: terrain textures, trees, grass, rocks, real models for workbench/furnace, real outpost buildings (needs asset packs from Fab/Megascans)
- Dedicated server target and network optimization toward 300 players
