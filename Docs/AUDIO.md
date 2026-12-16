# Vectra audio

Every sound in the game is a **named cue** (e.g. `Gun_vulture_308_Fire`, `Foot_Gravel_Sprint`, `Door_Open_Metal`).
Gameplay code only says "play cue X here"; which sound files a cue uses is decided by asset names, so sounds can be
replaced without touching code.

Code: `Source/Vectra/Audio/` (`VectraSound.h` = the API and cue library, `VectraSoundSettings.h` = Project Settings,
`VectraFootstepComponent.h` = footsteps, landing, sliding, mantling).

## 3D sound

All world sounds are true 3D:

- **Direction**: HRTF spatialization when a spatialization plugin is set (see below), otherwise normal 3D panning,
  which still gives left/right/front/back.
- **Distance**: natural falloff per kind of sound, plus air absorption (distant sounds lose their highs).
  Gunshots carry ~1.5 km, explosions ~2 km, footsteps ~35 m, crouch-walking about half that.
- **Distant layer**: gunshots and explosions crossfade into a separate `_Far` layer (a low boom with terrain echoes)
  past ~60 m / 100 m, so you can tell a far fight from a near one.
- **Speed of sound**: shots and explosions beyond 30 m arrive late (343 m/s), so a sniper 600 m away is heard ~1.7 s after.
- **Occlusion**: sounds behind walls/terrain are muffled and quieter (vehicles in the sky are not occluded).
- **Concurrency**: each kind has a voice limit; the farthest/oldest voices drop first in a 50-player fight.

Networking: the server sends each sound only to players within that cue's range (one small unreliable RPC,
`AShooterPlayerController::ClientHearSound`). Footsteps cost no network at all: every client plays them from the
replicated movement it already gets. The player who caused a sound plays it locally with no delay.

### Turning on HRTF (recommended, one time on Jonah's PC)

Unreal needs a spatialization plugin for HRTF. The free option is Valve's **Steam Audio** plugin
(https://valvesoftware.github.io/steam-audio/doc/unreal/getting-started.html):

1. Install the Steam Audio Unreal plugin into `Plugins/` (follow that page for UE 5.7) and enable it.
2. Project Settings -> Platforms -> Windows -> Audio: Spatialization Plugin = Steam Audio Spatialization,
   Occlusion Plugin = Steam Audio Occlusion (optional; Vectra's own trace occlusion already works without it).
3. Restart the editor. Use headphones to hear it.

`bUseHRTF` in Project Settings -> Game -> Vectra Sound turns it off again if wanted.

## How sounds are found

Sound Wave (or Sound Cue / MetaSound) assets anywhere under `/Game/Vectra/Audio` named:

- `SW_<Cue>_01`, `SW_<Cue>_02`, ... : variations; one is picked at random (never the same one twice in a row),
  with a little pitch variation.
- `SW_<Cue>_Far_01`, ... : the distant layer (gunshots, explosions).
- Cues ending in `_Loop` loop while something runs (furnace, Arc-Shredder, engines, alarms, fuses).

If a cue has no sound, the library falls back: `Gun_vulture_308_Fire` -> `Gun_Default_Fire`;
`Foot_Snow_Run` -> `Foot_Default_Run` -> `Foot_Dirt_Run`; `Impact_Glass` -> `Impact_Default`. So a new gun is
never silent.

### Swapping a sound

- **Easiest**: right-click `SW_<Cue>_01` in the Content Browser -> Reimport With New File. Delete or add `_NN`
  variations freely. In PIE run `Vectra.SoundReload` to pick changes up.
- **Use a different asset name or a Sound Cue/MetaSound**: Project Settings -> Game -> Vectra Sound -> Cues, add an
  entry with the cue name and the sound(s). There you can also change volume, pitch variation, range or kind per cue.
- **Change how a whole kind of sound behaves** (falloff, occlusion): Attenuation Overrides, per kind. Kind Volume
  scales a whole kind (e.g. footsteps louder).
- **Footstep surfaces**: Surface Type To Footstep maps a Physical Material's name to a surface. Without a physical
  material, ground uses the biome (jungle = Grass, desert/beach = Sand, snow = Snow, volcano = Gravel), building
  pieces use their grade (Twig/Wood = Wood, Stone = Concrete, Metal/Armored = Metal) and props are Concrete.

Surfaces: Dirt, Grass, Rock, Gravel, Sand, Snow, Wood, Metal, Concrete, Water.

## Placeholder sounds

**Guns** use real recordings (range and field recordings of real firearms, plus real nail guns, sparks,
welders, bows, rockets) from CC0 sources on Freesound, cut per gun by `Tools/Audio/vectra_real_gun_sounds.py`.
Sources and authors: `Audio/Placeholder/LICENSE.md`. Re-run that script after changing a gun's recipe.


`Audio/Placeholder/` holds 618 WAVs for every cue below, synthesized from scratch by
`Tools/Audio/vectra_make_placeholder_sounds.py` (CC0, no samples; see `Audio/Placeholder/LICENSE.md`).
They are meant to make the game readable by ear now; Astra/Jonah can replace any of them later.

To get them into the project (once, in the editor): `py "<project>/Tools/Audio/vectra_import_sounds.py"`.
It creates `/Game/Vectra/Audio/<Group>/SW_*` and skips assets that already exist (`--force` re-imports).

## Console commands

- `Vectra.SoundTest <Cue> [metres] [degrees]` : play a cue at a distance and direction from you (0 = in front,
  90 = right). Example: `Vectra.SoundTest Gun_vulture_308_Fire 400 90`.
- `Vectra.SoundList [filter]` : list cues that have sounds, with variation counts.
- `Vectra.SoundReload` : rescan `/Game/Vectra/Audio` after adding or renaming sounds.
- Missing cues are logged once each at Verbose: `log LogVectraSound Verbose`.

## Test checklist

1. Two players, Listen Server. Walk/run/sprint/crouch on grass, sand, rock, a wood and a metal floor: steps change.
2. Player 2 shoots from left, right, behind: you hear the direction. Walk behind a wall: the shot is muffled.
3. `Vectra.SoundTest Gun_vulture_308_Fire 800 0`: delayed (~2.3 s) far boom, no sharp crack.
4. Doors, locks, building/upgrading, furnace, Arc-Shredder, benches, gathering, healing, shields, abilities,
   grenades/charges, sentry, airdrop, cargo airship, menus all make a sound.

## Every cue

Names with `<gun>` use the item id from `Docs/ITEMS.md`. `+far` = has a distant layer.

- **Ability** (16): `Ability_Break`, `Ability_Bulwark_Tactical`, `Ability_Bulwark_Ultimate`, `Ability_Forge_Tactical`, `Ability_Forge_Ultimate`, `Ability_JumpPad_Launch`, `Ability_JumpPad_Loop`, `Ability_Patch_Tactical`, `Ability_Patch_Ultimate`, `Ability_ShieldWall_Loop`, `Ability_Smoke_Loop`, `Ability_Vex_Tactical`, `Ability_Vex_Ultimate`, `Ability_Wall_Slam`, `Ability_Warden_Tactical`, `Ability_Warden_Ultimate`
- **Airdrop** (4): `Airdrop_Chute_Loop`, `Airdrop_Crate_Land`, `Airdrop_Signal_Pop`, `Airdrop_Smoke_Loop`
- **Airship** (3): `Airship_Crates_Unlock`, `Airship_Engine_Loop`, `Airship_Horn`
- **Alarm** (1): `Alarm_Siren_Loop`
- **Bench** (1): `Bench_Open`
- **Body** (4): `Body_Death`, `Body_Downed`, `Body_Finisher_Start`, `Body_Hurt`
- **Box** (2): `Box_Close`, `Box_Open`
- **Build** (21): `Build_Collapse_Armored`, `Build_Collapse_Metal`, `Build_Collapse_Stone`, `Build_Collapse_Twig`, `Build_Collapse_Wood`, `Build_Cupboard_Auth`, `Build_Deploy`, `Build_Hit_Armored`, `Build_Hit_Metal`, `Build_Hit_Stone`, `Build_Hit_Twig`, `Build_Hit_Wood`, `Build_Pickup`, `Build_Place_Metal`, `Build_Place_Twig`, `Build_Place_Wood`, `Build_Upgrade_Armored`, `Build_Upgrade_Metal`, `Build_Upgrade_Stone`, `Build_Upgrade_Twig`, `Build_Upgrade_Wood`
- **Charge** (4): `Charge_Burn_Loop`, `Charge_Fuse_Loop`, `Charge_Ignite`, `Charge_Place`
- **Craft** (3): `Craft_Done`, `Craft_Learn`, `Craft_Start`
- **Door** (8): `Door_Close_Garage`, `Door_Close_Gate`, `Door_Close_Metal`, `Door_Close_Wood`, `Door_Open_Garage`, `Door_Open_Gate`, `Door_Open_Metal`, `Door_Open_Wood`
- **Drone** (3): `Drone_End`, `Drone_Hover_Loop`, `Drone_Ping`
- **Dropship** (2): `Dropship_Engine_Loop`, `Dropship_Hatch`
- **Event** (2): `Event_Announce`, `Event_RaidAlarm`
- **Explo** (11): `Explo_Default` +far, `Explo_Grenade` +far, `Explo_Mine` +far, `Explo_PhantomCache` +far, `Explo_apex_rocket` +far, `Explo_blast_pack` +far, `Explo_breach_charge` +far, `Explo_shaped_charge` +far, `Explo_shock_grenade` +far, `Explo_slag_flask` +far, `Explo_slag_grenade` +far
- **Foot** (30): `Foot_Concrete_Run`, `Foot_Concrete_Sprint`, `Foot_Concrete_Walk`, `Foot_Dirt_Run`, `Foot_Dirt_Sprint`, `Foot_Dirt_Walk`, `Foot_Grass_Run`, `Foot_Grass_Sprint`, `Foot_Grass_Walk`, `Foot_Gravel_Run`, `Foot_Gravel_Sprint`, `Foot_Gravel_Walk`, `Foot_Metal_Run`, `Foot_Metal_Sprint`, `Foot_Metal_Walk`, `Foot_Rock_Run`, `Foot_Rock_Sprint`, `Foot_Rock_Walk`, `Foot_Sand_Run`, `Foot_Sand_Sprint`, `Foot_Sand_Walk`, `Foot_Snow_Run`, `Foot_Snow_Sprint`, `Foot_Snow_Walk`, `Foot_Water_Run`, `Foot_Water_Sprint`, `Foot_Water_Walk`, `Foot_Wood_Run`, `Foot_Wood_Sprint`, `Foot_Wood_Walk`
- **Furnace** (5): `Furnace_Close`, `Furnace_Extinguish`, `Furnace_Ignite`, `Furnace_Loop`, `Furnace_Open`
- **Gather** (10): `Gather_Cactus_Break`, `Gather_Cactus_Hit`, `Gather_Cactus_WeakSpot`, `Gather_Ore_Break`, `Gather_Ore_Hit`, `Gather_Ore_WeakSpot`, `Gather_Pick`, `Gather_Tree_Fall`, `Gather_Tree_Hit`, `Gather_Tree_WeakSpot`
- **Gun** (77): `Gun_Default_Dry`, `Gun_Default_Equip`, `Gun_Default_Fire` +far, `Gun_Default_FireSuppressed` +far, `Gun_Default_ReloadEnd`, `Gun_Default_ReloadStart`, `Gun_apex_47_Fire` +far, `Gun_apex_47_ReloadEnd`, `Gun_apex_47_ReloadStart`, `Gun_apex_launcher_Fire` +far, `Gun_arc_welder_Fire` +far, `Gun_arc_welder_ReloadEnd`, `Gun_arc_welder_ReloadStart`, `Gun_breacher_12_Fire` +far, `Gun_breacher_12_ReloadEnd`, `Gun_breacher_12_ReloadStart`, `Gun_buzzsaw_45_Fire` +far, `Gun_buzzsaw_45_ReloadEnd`, `Gun_buzzsaw_45_ReloadStart`, `Gun_cinder_7_Fire` +far, `Gun_cinder_7_ReloadEnd`, `Gun_cinder_7_ReloadStart`, `Gun_deadeye_mk2_Fire` +far, `Gun_deadeye_mk2_ReloadEnd`, `Gun_deadeye_mk2_ReloadStart`, `Gun_harpoon_x_Fire` +far, `Gun_harpoon_x_ReloadEnd`, `Gun_harpoon_x_ReloadStart`, `Gun_hyper_arc_welder_Fire` +far, `Gun_hyper_arc_welder_ReloadEnd`, `Gun_hyper_arc_welder_ReloadStart`, `Gun_jolt_x_Fire` +far, `Gun_jolt_x_ReloadEnd`, `Gun_jolt_x_ReloadStart`, `Gun_kinetic_0_Blowback`, `Gun_kinetic_0_Fire` +far, `Gun_kinetic_0_ReloadEnd`, `Gun_kinetic_0_ReloadStart`, `Gun_long_line_Fire` +far, `Gun_long_line_ReloadEnd`, `Gun_long_line_ReloadStart`, `Gun_overclock_lmg_Fire` +far, `Gun_overclock_lmg_ReloadEnd`, `Gun_overclock_lmg_ReloadStart`, `Gun_proto_rail_spike_Fire` +far, `Gun_proto_rail_spike_ReloadEnd`, `Gun_proto_rail_spike_ReloadStart`, `Gun_rail_spike_Fire` +far, `Gun_rail_spike_ReloadEnd`, `Gun_rail_spike_ReloadStart`, `Gun_rivet_9_Fire` +far, `Gun_rivet_9_ReloadEnd`, `Gun_rivet_9_ReloadStart`, `Gun_scrapper_556_Fire` +far, `Gun_scrapper_556_ReloadEnd`, `Gun_scrapper_556_ReloadStart`, `Gun_shrapnel_8_Fire` +far, `Gun_shrapnel_8_ReloadEnd`, `Gun_shrapnel_8_ReloadStart`, `Gun_skitter_Fire` +far, `Gun_skitter_ReloadEnd`, `Gun_skitter_ReloadStart`, `Gun_slag_hammer_Fire` +far, `Gun_slag_hammer_ReloadEnd`, `Gun_slag_hammer_ReloadStart`, `Gun_thumper_gl_Fire` +far, `Gun_thumper_gl_ReloadEnd`, `Gun_thumper_gl_ReloadStart`, `Gun_valkyrie_m_Fire` +far, `Gun_valkyrie_m_ReloadEnd`, `Gun_valkyrie_m_ReloadStart`, `Gun_vented_overclock_Fire` +far, `Gun_vented_overclock_ReloadEnd`, `Gun_vented_overclock_ReloadStart`, `Gun_vulture_308_Fire` +far, `Gun_vulture_308_ReloadEnd`, `Gun_vulture_308_ReloadStart`
- **Heal** (6): `Heal_Bandage`, `Heal_Injector`, `Heal_Medkit`, `Heal_Revive_Start`, `Heal_Revived`, `Heal_Syringe`
- **Hit** (8): `Hit_Downed`, `Hit_Headshot`, `Hit_Kill`, `Hit_Marker`, `Hit_Shield`, `Hit_ShieldBreak`, `Hit_Taken`, `Hit_TakenShield`
- **Impact** (18): `Impact_Arc_Chain`, `Impact_Cinder_Ignite`, `Impact_Concrete`, `Impact_Default`, `Impact_Dirt`, `Impact_Flesh`, `Impact_Grass`, `Impact_Gravel`, `Impact_Harpoon_Yank`, `Impact_Head`, `Impact_Jolt_Zap`, `Impact_Metal`, `Impact_Rail_Pierce`, `Impact_Rock`, `Impact_Sand`, `Impact_Snow`, `Impact_Water`, `Impact_Wood`
- **Item** (5): `Item_Drink`, `Item_Drop`, `Item_Eat`, `Item_FuelCanister`, `Item_Pickup`
- **Lock** (9): `Lock_Attach`, `Lock_Code_Accept`, `Lock_Code_Set`, `Lock_Code_Wrong`, `Lock_Denied`, `Lock_Key_Made`, `Lock_Lock`, `Lock_Remove`, `Lock_Unlock`
- **Loot** (9): `Loot_Barrel_Break`, `Loot_Barrel_Hit`, `Loot_Close`, `Loot_Close_Crate`, `Loot_Close_Military`, `Loot_Open`, `Loot_Open_Bag`, `Loot_Open_Crate`, `Loot_Open_Military`
- **Melee** (1): `Melee_Swing`
- **Move** (15): `Move_Jump`, `Move_Land_Concrete`, `Move_Land_Dirt`, `Move_Land_Grass`, `Move_Land_Gravel`, `Move_Land_Metal`, `Move_Land_Rock`, `Move_Land_Sand`, `Move_Land_Snow`, `Move_Land_Water`, `Move_Land_Wood`, `Move_Mantle`, `Move_Slide_Loop`, `Move_Slide_Start`, `Move_Swim`
- **Rocket** (1): `Rocket_Flight_Loop`
- **Sentry** (1): `Sentry_Target`
- **Shield** (4): `Shield_Battery`, `Shield_Break`, `Shield_Cell`, `Shield_Hit`
- **Shredder** (4): `Shredder_Loop`, `Shredder_Output`, `Shredder_Start`, `Shredder_Stop`
- **Throw** (5): `Throw_Bounce`, `Throw_Fizz_Loop`, `Throw_Land`, `Throw_Stick`, `Throw_Whoosh`
- **Trap** (4): `Trap_Mine_Click`, `Trap_Snare_Set`, `Trap_Snare_Snap`, `Trap_Spike`
- **UI** (12): `UI_Click`, `UI_Hotbar`, `UI_Hover`, `UI_Inventory_Close`, `UI_Inventory_Open`, `UI_Item_Drop`, `UI_Item_Move`, `UI_Keypad`, `UI_Map_Close`, `UI_Map_Open`, `UI_Panel_Close`, `UI_Panel_Open`
- **Vault** (3): `Vault_Chip_Accept`, `Vault_Door_Close`, `Vault_Door_Open`
- **Whiz** (1): `Whiz_Default`
