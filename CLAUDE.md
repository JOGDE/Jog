# Vectra: notes for Claude Code (and Astra)

Read this first. It carries over everything from the original chat where Vectra was built.

## What Vectra is

Jonah's multiplayer survival game in **Unreal Engine 5.7, C++**: Rust's survival/building/raiding loop + Apex Legends movement and characters + fixed (patterned) recoil on every gun, **no random bloom**. Target 300 players/server, teams of 5-6. Full design: `Docs/DESIGN.md`. Code map and status: `Docs/DEVELOPMENT.md`.

Jonah describes design and feel; the AI does the building. Ask him before changing a design decision. Things he has decided:
- One of each character per team. **No auto turrets.** Forge's ultimate is the Ferro Wall.
- **No ability may get anyone inside a base** (no grappling building pieces, no deploying in enemy building privilege, scans don't reveal people inside their own base).
- Everything wipes weekly; biomes can move between wipes, volcano stays centre; blueprints reset monthly; cosmetics permanent.
- All terrain must be walkable. Volcanic area has the best loot.
- Building should feel very close to Rust, with extra shapes. Later: base templates + build servers.
- Workbench/furnace look follows his reference photos (bench under corrugated shelter, brick furnace with chimney).

## Where things are

- Jonah's PC (Windows, user `jogde`): `C:\Users\jogde\Documents\Unreal Projects\Vectra` (that's the working Unreal project; UE 5.7 at `C:\Program Files\Epic Games\UE_5.7`).
- GitHub: this repo. `main` = last version that builds and plays. `wip/survival-locks-teams-chars` = unfinished work (doesn't compile yet).

## How to work

- Branch per feature, PR into `main`. Never two people editing the same `.uasset`/`.umap` at once (binary, can't merge).
- Prefer C++ over Blueprint. Visuals for deployables are built in code with `Crafting/VectraPropKit` (instanced shapes + colour palette); real meshes can go in each actor's `ArtMesh` slot later.
- UI is Slate: `UI/SVectraGameHUD.cpp`.
- Body-only C++ edits: Live Coding (Ctrl+Alt+F11). Header/constructor edits: full rebuild (close editor; reopen project → "rebuild Vectra?" → Yes). Errors land in `Saved/Logs/Vectra.log`.
- Test in PIE with 2 players, Listen Server. Console helpers: `VectraGiveResources` (cheat kit), `BugItGo X Y Z P Y R` (teleport; then run `walk`), `BugIt` (log position). Flat jungle test spot ≈ (116250, 48300), ground ≈ 22 m.
- Server-authoritative everything; player-only data replicates `COND_OwnerOnly`. Player id = `UVectraBuildingSubsystem::GetPlayerId`.
- Damage/heal numbers are on a 100-HP scale and scaled by `MaxHP / 100` in code.

## Current task: finish Jonah's 8-item list (on the WIP branch)

1. **Health & healing**: done in WIP (`Survival/VectraSurvivalComponent`: bandage, syringe, food, water, berries, cactus flesh; hunger/thirst drain, starve damage, regen). Still needs HUD bars and a compile.
2. **Saving & wipes**: not started. Plan: `UVectraWorldSave` (pieces, deployables + inventories via `IVectraDeployable::WriteSaveExtra/ReadSaveExtra`, players by id, sleeping bags, teams), autosave 5 min + on logout/shutdown, weekly wipe (wipe index → map rotation `Lvl_Vectra_W{n}` from different world-gen seeds), `AVectraWorldState::WipeEndUnix` drives the HUD countdown.
3. **Locks & teams**: `World/VectraWorldState` (replicated teams, invites, heroes, wipe timer) and `Building/VectraLock` (key + code locks, `IVectraLockable`) are written. Still needed: wire locks into doors (unlocked doors open for anyone, Rust-style) and boxes, a keypad panel in the HUD, `L` key lock menu, `T` invite, accept/leave buttons in the inventory, team access to TCs in `UVectraBuildingSubsystem::IsBuildingBlocked`.
4. **TC upkeep/decay, storage boxes, sleeping bags**: item/recipe/deployable entries exist; classes `AVectraStorageBox` (small 12 / large 30 slots, lockable) and `AVectraSleepingBag` (respawn point, 5 min cooldown) still need writing. TC gets a 24-slot storage inventory; upkeep per piece per day by grade, decay when unpaid or without a TC. Generalise looting from `AVectraLootContainer*` to any actor with an inventory.
5. **Guns, armor, WB2/3**: tables done (`Combat/VectraGunTypes`: 9 guns with their own recoil patterns, 7 armor pieces; items/recipes; workbench 2/3 visuals). Still needed: weapon identity by item id (replicated `GunItem` on `AShooterWeapon`, `ApplyGunStats`), shotgun pellets, projectile damage override + headshots, 3 wear slots + armor reduction in `AShooterCharacter::ModifyIncomingDamage`.
6. **Characters**: `Combat/VectraHeroTypes` done. Still needed: `UVectraAbilityComponent` (Q tactical, Z ultimate, passives), ability actors (grapple, jump pad, heat scan + HUD markers, recon drone, smoke, shield wall, heal drone, respawn beacon, barricade, Ferro Wall), character-select screen, downed/revive state.
7. **Art**: blocked on Jonah adding asset packs (Fab/Megascans for terrain textures, trees, grass, rocks; real models for workbench/furnace; outpost buildings).
8. **Dedicated server / 300 players**: add `VectraServer.Target.cs`, `MaxPlayers=300`, net dormancy + cull distances on pieces/nodes/containers, update rates. Building a dedicated server needs a source build of Unreal.

When the batch is done, tell Jonah what else needs doing.
