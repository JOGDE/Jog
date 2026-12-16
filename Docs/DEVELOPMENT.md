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
- Dedicated servers need a **source build of Unreal** (the launcher build can't build server targets). How to build, package, host and register one: `Docs/online-server.md`.
- Steam: the game uses OnlineSubsystemSteam + Steam Sockets (dev App ID 480). Steam switches itself off in the editor, so PIE falls back to the Null subsystem (LAN) and IP networking. Friends and parties only work in a packaged/Standalone game with Steam running; `-nosteam` forces LAN mode.

## Code layout (`Source/Vectra`)

| Folder | What it does |
| --- | --- |
| `Movement/` | `UVectraMovementComponent`: Apex-style sprint, slide, slide-jump, mantle; walkable 48°, step 50 |
| `Variant_Shooter/` | Player character (`AShooterCharacter`), controller, game mode, weapons and projectiles (from the UE template, heavily extended) |
| `Variant_Shooter/Weapons/` | `AShooterWeapon` (patterned recoil, inventory ammo, reload), projectiles |
| `Inventory/` | Items, `UVectraInventoryComponent` (36 slots, hotbar = 0-5), loot containers (crates, barrels, locked cargo crates), tiered loot tables (`VectraLootTables`), interact interface. Roster: `Docs/ITEMS.md` |
| `Building/` | Rust-style building: pieces, snapping, stability, tool cupboard privilege, build/hammer component |
| `Inventory/VectraHeldItem*` | Every non-gun item in the hands: grip data per item (`VectraHeldItemTypes`), placeholder models on `HandGrip_R` for the arms and the body (replicated), pistol/rifle arm poses while held, use motions, `ArtOverrides` slot per item for real meshes |
| `Animation/` | `UVectraAnimInstance`: C++ parent for the anim Blueprints (speed, direction, eased sprint blend, lean, bob, sway, landing, grip style, left-hand IK target, use alpha). Read-only on movement |
| `Gathering/` | Tools, resource nodes (trees, ores, hemp) spawned per biome from `WorldGen/Vectra_BiomeGrid.txt` |
| `Crafting/` | Recipes, crafting queue, blueprints (monthly save), workbench, furnace, deployable interface, prop kit (code-built models) |
| `UI/` | Slate HUD (`SVectraGameHUD`): hotbar, inventory, loot, crafting, prompts, Esc menu. Main menu (`SVectraMainMenu`) |
| `Combat/` | Gun stats + recoil patterns, armor, raiding charges (`AVectraCharge`), the 5 characters (`UVectraAbilityComponent`) and their deployed abilities (`AVectraAbilityActor`) |
| `Defense/` | Raid set placeables: `AVectraDefenseDeployable` (Slab-Bastion High Wall, Gantry Siege-Gate, Slag-Spike Mat, Jaw-Snare, Shock-Cap Mine, Resonance Impact Alarm), `AVectraAutoSentry` (Sentinel Auto-Sentry and Trip-Trigger Scatter: gun + that gun's ammo only), `AVectraPhantomCache` (decoy box). Item/recipe rows and thrown explosives in `Combat/VectraRaidTypes` + `Combat/VectraThrownCharge` |
| `Menu/` | Main menu: `AVectraMenuGameMode` / controller, `UVectraServerBrowserSubsystem` (find / join / host / advertise via online sessions), `UVectraProfileSubsystem` (local coins, owned + equipped skins, name, mouse), `UVectraPartySubsystem` (Steam friends, party = Steam lobby, follow the leader, `?Party=` login option) |
| `Cosmetics/` | Skin catalog (`FVectraSkinRow` data table + placeholder list), `UVectraCosmeticsComponent` (wears the skin, replicated) |
| `World/` | POI markers + access-chip vaults (`AVectraVault`), server events (`AVectraEventManager`, `AVectraCargoAirship`), `AVectraWorldState` (teams, characters picked, wipe timer), `UVectraSaveSubsystem` (world save + weekly wipe) |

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
- Guns use inventory ammo with reload; blueprints learned with Flux-Core (item id `scrap`), saved per month

**Written, not compiled yet (PR #14 into `wip/survival-locks-teams-chars`)**
- Health/healing: bandages, syringes, food, water; health/food/water bars; downed + revive (see DESIGN.md "Downed and revive": bleed-out 30/20/10 s, hold-E revive 5 s, hold-E finish 3 s, Quantum Suture Kit self-revive, team-wipe rule)
- More guns with their own recoil patterns, shotgun pellets in a fixed pattern, headshots ×2, armor (head/chest/legs), Workbench 2 and 3
- Storage boxes, sleeping bags + death screen to pick a bag, tool cupboard upkeep (10% of build cost/day) and decay
- Teams (T to invite, team TC access), key locks and code locks with a keypad (L)
- The 5 characters (H to pick, Q tactical, Z ultimate, passives), one of each per team
- World save (bases, boxes, bags, players who log off, teams), autosave every 5 min, weekly wipe (Thursday 19:00 UTC by default, `DefaultGame.ini`), per-map biome grid, `Vectra.SaveNow` / `Vectra.WipeNow` console commands
- New map each wipe: wipes cycle through `WipeMaps` (`Lvl_Vectra`, `_W2`, `_W3`). W2/W3 are the island rotated 120°/240° around the volcano, made in the editor with `Tools/WorldGen/vectra_make_wipe_maps.py`; their biome grids come from `Tools/WorldGen/vectra_rotate_grid.py`. Maps that don't exist yet are skipped
- Loot and farmable respawns (`World/VectraRespawnRules`): every timer in DefaultGame.ini `[/Script/Vectra.VectraRespawnSettings]`. Crates 10 min wild / 15 outpost / 20 military / 30 vault-tier, half-looted crates vanish after 5 min; ore, trees and plants regrow 10-20 min after use, mostly near the old spot. Nothing respawns within 30 m of a player, in a player's view within 150 m, or within 8 m of a base. Event loot stays event-only
- Sleepers: logging off alive leaves your body asleep where you stood (can be killed and looted; saved across restarts; you wake up in it when you rejoin). Art hook: `AShooterCharacter::BP_OnSleepingChanged`
- Compass strip at the top of the HUD (degrees, north = top of the map = world -Y) and a map on M (`UI/SVectraMapPanel`): biomes from the map's biome grid, A-H/1-8 squares, outposts, you and visible teammates. Left click pings, right click marks the team base (one per team), click a ping to remove it. Pings are shared with your team (owner-only replication), show on the compass with distance, and are saved
- Progression: Workbench (1), The Rig-Bench (2) and the Kinetic Forge (3) gate crafting; the higher benches cost Flux-Core plus rare parts. Each bench has a tech tree (E on the bench): one branch per recipe category, cheapest blueprint first, each needs the one above it (`VectraCrafting::GetPrerequisite`, built from the recipe list). Arc-Shredder (`Crafting/VectraArcShredder`) at every outpost only: top row in, bottom row out, half the recipe back plus Flux-Core for guns/armor; loot-only parts have their own table
- Raiding (2026-12-15, working names are Jonah's, art refs `Docs/Reference/Raid/`): thrown Slag-Flask / Blast-Pack / Pyre-Shaft (fire, wood only) and the Apex-Breacher launcher + rocket. Doors upgrade wood -> sheet metal -> Ironclad Bulwark (armored); Twin-Hinged Bastion Doors and Roll-Rig Shutter go in a Wall Frame, Grate-Guard bars in a Window. Damage states Intact / Fractured (<75%) / Critical (<35%) on every piece (`DamageState`, `BP_OnDamageStateChanged` for Astra). Core Registry raid log on the tool cupboard (`RaidLog`, shown in the TC window). Traps and defenses treat the placer, their team and anyone on the cupboard as friends.
- No-build zones: POI radius + 20 m (`UVectraBuildingSubsystem::IsInPOIBuildZone`), blocks building pieces and deployables, red rings on the map
- `VectraServer.Target.cs`, MaxPlayers 300, net tick/bandwidth settings, net cull distances and dormancy on building pieces
- Main menu (`Lvl_MainMenu`, made with `Tools/Menu/vectra_make_menu_map.py`): Play = server browser (Steam internet list, LAN in the editor, direct connect, played before, host a game), party (Steam friends: invite, follow the leader, auto-team on the server), skin shop, settings (name, mouse sensitivity, video), quit. Esc (F10 in the editor) in game: resume / leave server / quit. Skins per character bought with coins earned by playing (25 per 10 min, 150 per wipe played an hour; `VectraGiveCoins` dev command); saved on the player's PC for now

**Written, not compiled yet (loot/POI/event PR on `claude/project-thread-w005xx`)**
- Original item roster (`Docs/ITEMS.md`): Vectra names for everything, Junk Scattergun, Ember LMG, Obsidian Helm, Ferro Greaves, Trauma Kit, Field Ration, new components, access chips
- Tiered loot tables: barrel, supply, food, med, military, vault, cargo; breakable barrels at outposts and in the wild
- Access-chip vaults at tier 2 outposts and the volcano (Mk1/Mk2/Mk3)
- Breach Charge and Shaped Charge (raiding)
- Cargo airship event every 2 hours (`DefaultGame.ini`), `VectraCargoEvent` console command to test

**Still to do**
- Compile + 2-player test of all of the above
- Art (Astra): terrain textures, trees, grass, rocks, real models for workbench/furnace/boxes, real outpost buildings
- Run `vectra_make_wipe_maps.py` in the editor to make `Lvl_Vectra_W2`/`_W3` (check the landscape material: a world-space colour map won't rotate with the land)
- Steam: test friends/parties on two PCs; own App ID + Steamworks server registration (Jonah, see `Docs/online-server.md`); server-side skin ownership; menu styling and skin art (Astra)
- Sleeping pose/animation (Astra), Replication Graph or Iris for 300 players, load testing on a real server
