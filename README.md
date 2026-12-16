# Vectra

A multiplayer survival game in **Unreal Engine 5.7 (C++)**: Rust-style survival and base building, Apex-style movement and characters, and fixed recoil patterns on every gun (no random bloom).

- Target: 300-player servers, teams of up to 5-6
- Weekly wipes (biomes can move each wipe, the volcano stays in the centre); blueprints last the month
- Five playable characters, one of each per team

See **[Docs/DESIGN.md](Docs/DESIGN.md)** for the full game design and **[Docs/DEVELOPMENT.md](Docs/DEVELOPMENT.md)** for how the code is laid out and how to work on it.

## Getting it running

1. Install **Unreal Engine 5.7** from the Epic Games Launcher, plus **Visual Studio 2022** with the "Game development with C++" workload.
2. Clone this repo.
3. Right-click `Vectra.uproject` → **Generate Visual Studio project files** (optional, for editing code).
4. Double-click `Vectra.uproject`. When it asks to rebuild the Vectra module, click **Yes** (the first build takes a few minutes).
5. Open the map `Content/Vectra/Maps/Lvl_Vectra` and press **Play**. For multiplayer testing set Play → Number of Players to 2 with Net Mode "Play as Listen Server".

## Controls (current)

| Key | Action |
| --- | --- |
| WASD / Space / Shift / Ctrl | Move, jump, sprint, crouch / slide (slide-jump keeps momentum) |
| LMB | Shoot / swing tool / place building piece or deployable |
| R | Reload, or rotate a building piece / deployable |
| Hold RMB (building plan) | Piece wheel: move the mouse to a piece, release or left click to pick it |
| E | Interact (loot, open doors, pick hemp, use workbench) |
| Tab / I | Inventory and crafting |
| 1-6 | Hotbar |

Cheat for testing (in the ` console): `VectraGiveResources`

## Repo layout

| Folder | What's in it |
| --- | --- |
| `Source/Vectra` | All game C++ code |
| `Content` | Unreal assets: maps, Blueprints, meshes, materials |
| `Config` | Engine, game and input settings |
| `WorldGen` | Generated heightmap, biome grid and map data used by the terrain and resource spawning |
| `Tools/WorldGen` | Python scripts that generate the terrain and populate the map |
| `Docs` | Design and development notes |
