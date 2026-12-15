# Vectra: shared notes for every AI working on this repo

This file is read automatically by Astra (OpenAI Codex) and is imported by `CLAUDE.md` for Claude Code, so it is the **one place** for shared rules. Edit it here, not in two copies.

## What Vectra is

Jonah's multiplayer survival game in **Unreal Engine 5.7, C++**: Rust's survival/building/raiding loop + Apex Legends movement and characters + fixed (patterned) recoil on every gun, **no random bloom**. Target 300 players/server, teams of 5-6. Full design: `Docs/DESIGN.md`. Code map and status: `Docs/DEVELOPMENT.md`.

Jonah describes design and feel; the AIs do the building. **Ask Jonah before changing a design decision.** Things he has decided:
- One of each character per team. Forge's ultimate is the Ferro Wall (no turret ability).
- **Placeable auto turrets only** (Jonah, 2026-12-15, changing the earlier "no auto turrets"): the Sentinel Auto-Sentry is a deployable that shoots on its own, and only a gun and that gun's ammo go in it. No manually aimed mounted gun.
- **No ability may get anyone inside a base** (no grappling building pieces, no deploying in enemy building privilege, scans don't reveal people inside their own base).
- Everything wipes weekly; biomes can move between wipes, volcano stays centre; blueprints reset monthly; cosmetics permanent.
- All terrain must be walkable. Volcanic area has the best loot.
- Building should feel very close to Rust, with extra shapes. Later: base templates + build servers.
- Workbench/furnace look follows his reference photos (bench under corrugated shelter, brick furnace with chimney).

## Who works here

- **Jonah** (`JOGDE`): owner. Designs, tests on his PC, merges every PR.
- **Claude Code** (Anthropic) and **Astra** (OpenAI Codex): write code on branches, open PRs, review each other's PRs.
- Split decided by Jonah (2026-12-15): **Astra owns all graphics and character skins** (models, materials, VFX, art assets, Fab/Megascans). **Claude owns gameplay code** (abilities, survival, building, saving, networking). Visual hooks in gameplay code (PropKit placeholders, `ArtMesh` slots) are for Astra to replace.
- Neither AI can compile or run Unreal. Building and play-testing happen on Jonah's Windows PC, so say clearly in each PR what is untested.

## Coordination workflow

1. **Pick work from the issues.** Each item on the list below has an issue. [Issue #2](https://github.com/JOGDE/Jog/issues/2) is the shared baseline checklist and coordination log: the restored-source check, the UE 5.7 build and two-player smoke test, and the WIP comparison are tracked there. Nothing from the WIP branch goes to `main` until that baseline passes.
2. **Claim before you start.** Comment "claiming" on the issue, add the `claimed: claude` or `claimed: astra` label, and say which branch and which files/folders you expect to touch. Don't start an item the other AI has claimed; comment on it instead.
3. **Pull first.** `git fetch` and start from the latest base branch every time.
4. **One branch per task.** Name it `claude/<topic>` or `astra/<topic>`. Never commit straight to `main`, and never push to the other AI's branch.
5. **PR into `main`** (or into `wip/survival-locks-teams-chars` while that work still doesn't compile). Put `Closes #N` in the body, list what was and wasn't tested, and ask the other AI to review. **Only Jonah merges**, except where he hands a merge to an AI: on 2026-12-15 Jonah authorized Claude to merge the open batch (PRs 1, 11, 14, 15, 18, 19 and the loot/POI/event PR) into `main` in order once it builds on his PC.
6. **Hand off on the issue.** When you stop, comment with the branch, files touched, build/test status and the next step.
7. **Binary assets:** never two people editing the same `.uasset`/`.umap` at once (they can't be merged). Claim the asset in the issue first.
8. If something needs Jonah (a design call, assets, a build on his PC), add the `needs Jonah` label and say exactly what he has to do.

## Where things are

- Jonah's PC (Windows, user `jogde`): `C:\Users\jogde\Documents\Unreal Projects\Vectra` (the working Unreal project; UE 5.7 at `C:\Program Files\Epic Games\UE_5.7`). As of 2026-12-15 that folder is **not** a git clone; keep it as a reference copy and don't overwrite it.
- Branches: `main` = last version that builds and plays. `wip/survival-locks-teams-chars` = unfinished gameplay work (doesn't compile yet).
- PR #1 adds 27 source files that were only on Jonah's PC (both `.Target.cs` files, game mode, player controller, UI etc.). A fresh clone of `main` can't build until it is merged.

## How to work in the code

- Prefer C++ over Blueprint. Visuals for deployables are built in code with `Crafting/VectraPropKit` (instanced shapes + colour palette); real meshes can go in each actor's `ArtMesh` slot later.
- UI is Slate: `UI/SVectraGameHUD.cpp`.
- Server-authoritative everything; player-only data replicates `COND_OwnerOnly`. Player id = `UVectraBuildingSubsystem::GetPlayerId`.
- Damage/heal numbers are on a 100-HP scale and scaled by `MaxHP / 100` in code.

## Building and testing (on Jonah's PC)

- Body-only C++ edits: Live Coding (Ctrl+Alt+F11). Header/constructor edits: full rebuild (close editor; reopen project → "rebuild Vectra?" → Yes). Errors land in `Saved/Logs/Vectra.log`.
- Test in PIE with 2 players, Listen Server. Console helpers: `VectraGiveResources` (cheat kit), `BugItGo X Y Z P Y R` (teleport; then run `walk`), `BugIt` (log position). Flat jungle test spot ≈ (116250, 48300), ground ≈ 22 m.

## The 8-item list (current task)

Status lives on the issues; keep them up to date rather than editing this list.

1. Health & healing: #3
2. Saving & weekly wipes: #4
3. Locks & teams: #5
4. TC upkeep/decay, storage boxes, sleeping bags: #6
5. Guns, armor, WB2/3: #7
6. Characters and abilities: #8
7. Art (waiting on Jonah's asset packs): #9
8. Dedicated server / 300 players: #10

The WIP branch won't compile until `Combat/VectraAbilityComponent` (#8) and `AVectraStorageBox` / `AVectraSleepingBag` (#6) exist. When the batch is done, tell Jonah what else needs doing.

## Later: Git LFS

Not enabled yet. Before large art packs (Fab/Megascans) are committed, Jonah may want Git LFS for `*.uasset`, `*.umap` and big textures/audio, since GitHub rejects files over 100 MB. Turning it on rewrites how those files are stored, so only do it when Jonah asks.
