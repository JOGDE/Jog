# Vectra: game design

Owner: Jonah. This is the source of truth for what the game should be. If something here conflicts with the code, ask Jonah which is right.

## Core idea

- **Rust** survival loop: gather, craft, build a base, raid, wipe.
- **Apex Legends** movement: sprint, slide, slide-jump that keeps momentum, mantling, and character abilities.
- **Patterned recoil**: every gun has a fixed, learnable spray pattern. No random bloom anywhere (shotguns use a fixed pellet pattern too).
- Multiplayer from day one. Target **300 players per server**, teams of **up to 5-6**.

## Map

- One island, at least 4 biomes: **snow** (canyon outpost), **volcanic** (drilling rigs, in the centre), **desert** (red-rock mining camp), **jungle** (river docks). Jonah's reference images set the look for each.
- The map should feel **close and dense**, not spread out.
- **All terrain must be walkable**: no slope a player can't climb (generator caps slopes at 38°, the character can walk 48°).
- The **volcanic area has the best loot** and a volcanic-themed POI.
- Extra hills in desert and jungle; snow and volcanic keep their own shapes.

## Wipes

- **Everything resets every 7 days** (bases, deployables, inventories, teams).
- Biome locations **can switch** between wipes; the volcano stays in the centre.
- **Blueprints last the month** and reset at the start of each month.
- Cosmetics (future) are permanent.
- Players see a wipe countdown.

## Building (Rust-style)

- Building plan + hammer, twig → wood → stone → metal → HQ metal, stability, tool cupboard (building privilege), doors.
- Extra shapes beyond Rust's for more building freedom.
- Later: **base templates** players can upload and build on **build servers**.
- Tool cupboard upkeep and decay; team members get TC access.
- Code locks and key locks on doors and boxes.

## Characters (one of each per team)

| Character | Role | Tactical (Q) | Ultimate (Z) | Passive |
| --- | --- | --- | --- | --- |
| Vex | Movement | Grapple | Team jump pad | Faster mantle |
| Warden | Recon | Heat-signature scan pulse | Recon drone | Hears footsteps farther |
| Bulwark | Combat | Smoke canister | Shield wall | Less explosive damage |
| Patch | Support | Heal drone | Respawn beacon | Faster revives |
| Forge | Engineer | Quick barricade | Ferro Wall | Builds/repairs 25% faster |

- Optional 6th character (Phantom) for full 6-player teams.
- **Auto turrets: placeable only.** No turret ability (Forge's ult is the Ferro Wall). On 2026-12-15 Jonah approved the Sentinel Auto-Sentry, a deployable that shoots enemies by itself; only a gun and that gun's ammo can go in it. No manually aimed mounted gun.
- **Rule: no ability can get anyone inside a base** (no grappling onto building pieces, no deploying inside someone else's building privilege, scans don't reveal people inside their own base).

## Crafting and progression

- Workbench levels 1-3 gate recipes. Furnace smelts ore (on/off switch, burns wood).
- Blueprints: basic items are known; others are learned with Flux-Core (the blueprint currency).
- Workbench and furnace visuals follow Jonah's reference images (bench under a corrugated shelter, brick furnace with chimney).

## Survival

- Health, bandages and syringes; food and water.

## Status

See `Docs/DEVELOPMENT.md` → "Status".
