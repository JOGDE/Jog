# Vectra item roster, loot tiers and events

The loop is Rust's: break barrels and open crates at outposts for **Salvage** and **components**, learn blueprints at a workbench with Salvage, craft better gear, then raid and fight over the high-tier loot. The items themselves are Vectra's own: new names, a volcanic theme for the top tier (Ferro, Obsidian, Lava Glass, Ember), and a chip-and-vault puzzle at the outposts.

Item ids in code never change (saves and recipes use them); only the names shown in game are below. Code: `Inventory/VectraItemTypes.cpp` (items), `Inventory/VectraLootTables.cpp` (loot), `Crafting/VectraCraftingTypes.cpp` (recipes), `Combat/VectraGunTypes.cpp` (guns, armor), `Combat/VectraCharge.cpp` (explosives).

**Tiers.** T0 = craft anywhere, T1/T2/T3 = needs that workbench level. "Loot" = can't be crafted. BP = Salvage to learn the blueprint.

## Currency and resources

| Item | Where it comes from | Used for |
| --- | --- | --- |
| **Salvage** | Every barrel and crate | Blueprints, workbenches (the Rust "scrap" role) |
| Wood, Stone, Cloth | Gathering | Building, basics |
| Iron Ore → **Iron Shards** | Ore nodes, furnace | Tools, guns, ammo |
| Brimstone Ore → **Brimstone** | Ore nodes, furnace | Blast Powder |
| Charcoal | Furnace (burning wood), barrels | Blast Powder |
| **Blast Powder** | Charcoal + Brimstone (T1) | Ammo, explosives |
| **Ferro Ingot** | Military, Vault and Cargo crates | T2/T3 guns and armor |
| **Lava Glass** *(new)* | Vault and Cargo crates (volcano tier) | Shaped Charges; future top-tier crafts |

## Components (loot only)

| Component | Found in | Goes into |
| --- | --- | --- |
| Cordage | Barrels, Supply | Breach Charge |
| Steel Tube | Barrels, Supply, Military | Every gun |
| Spring Coil *(new)* | Barrels, Supply, Military | Every gun except the Scattergun |
| Trigger Group *(new)* | Supply (rare), Military, Vault | Semi-auto and automatic guns |
| Alloy Plate *(new)* | Barrels, Supply | All metal armor |
| Cog Set | Barrels, Supply, Military | Lancer AR |
| Circuit Board | Barrels (rare), Supply, Military | Shaped Charge |
| Optic Lens *(new)* | Military, Vault, Cargo | Longshot; scopes later |
| Servo Motor *(new)* | Military, Vault, Cargo | Thumper 40mm |

## Guns (fixed recoil patterns, no bloom)

| Gun | Tier | Ammo | Recipe highlights | BP |
| --- | --- | --- | --- | --- |
| Junk Scattergun *(new)* | T1 | Buckshot | 75 Iron Shards, Steel Tube, Wood. 2 shots, 8 pellets | 50 |
| Six-Iron Revolver | T1 | Sidearm Rounds | Steel Tube, Spring Coil | 75 |
| Kestrel Pistol | T1 | Sidearm Rounds | Steel Tube, Spring Coil, Trigger Group | 150 |
| Ranger Semi-Rifle | T1 | Rifle Rounds | 4 Ferro, Steel Tube, Spring, Trigger | 125 |
| Wasp SMG | T2 | Sidearm Rounds | 8 Ferro, Steel Tube, Spring, Trigger | 250 |
| Breacher Pump | T2 | Buckshot | 4 Ferro, 2 Steel Tubes, Spring | 125 |
| Ravager AR | T3 | Rifle Rounds | 50 Ferro, 2 Tubes, Spring, Trigger | 500 |
| Lancer AR | T3 | Rifle Rounds | 60 Ferro, 2 Tubes, 2 Springs, Trigger, Cog Set | 500 |
| Longshot Bolt Rifle | T3 | Rifle Rounds | 40 Ferro, 3 Tubes, Spring, Optic Lens | 500 |
| Thumper 40mm | T3 | 40mm Shell | 50 Ferro, 4 Tubes, 2 Springs, Servo Motor | 750 |
| **Ember LMG** *(new)* | Loot | Rifle Rounds | Vault and Cargo crates only. 60-round drum | – |

Ammo: Sidearm Rounds (T1), Buckshot Shells (T1), Rifle Rounds (T2), 40mm Shell (T3).

## Armor (head / chest / legs)

| Piece | Slot | Tier | Bullet reduction |
| --- | --- | --- | --- |
| Bark Helm | Head | T0 | 10% |
| Iron Visor | Head | T2 (Ferro + Alloy Plate) | 25% |
| **Obsidian Helm** *(new)* | Head | Loot (volcano, cargo) | 35% |
| Padded Vest | Chest | T0 | 8% |
| Salvage Plate Vest | Chest | T1 (2 Alloy Plates) | 20% |
| Ferro Cuirass | Chest | T3 | 35% |
| Padded Trousers | Legs | T0 | 5% |
| Salvage Plate Tassets | Legs | T1 (Alloy Plate) | 12% |
| **Ferro Greaves** *(new)* | Legs | T3 | 20% |

## Meds and food

| Item | Tier | Effect |
| --- | --- | --- |
| Gauze Wrap | T0 | +5 now, +10 over 4 s |
| Stim Shot | T1 | +15 now, +20 over 5 s |
| **Trauma Kit** *(new)* | T2 (Stim + 2 Gauze) | +30 now, +40 over 8 s, 5 s cooldown |
| Tinned Stew, Trail Bar, Water Flask | Loot | Food and water |
| **Field Ration** *(new)* | Loot (Military, Food crates) | Big food + water, small heal |
| Wild Berries, Cactus Flesh | Gathering | Snacks |

## Explosives (raiding)

You hold a charge and click to stick it on a wall, door or floor. It blinks, then blows up: full damage to building pieces and deployables in range, falloff damage to players.

| Charge | Tier | Fuse | Building damage | To break a wall |
| --- | --- | --- | --- | --- |
| **Breach Charge** | T1, BP 125 (40 Blast Powder, Cordage, 40 Iron Shards) | 6 s | 150 | Wood 2, Stone 4, Sheet Metal 7 |
| **Shaped Charge** | T3, BP 500 (150 Blast Powder, 2 Circuit Boards, 2 Lava Glass) | 10 s | 550 | Wood or Stone 1, Sheet Metal 2, Armored 4 |
| 40mm Shell | T3 | on hit | as before | |

## Access chips and vaults (the outpost puzzle)

| Chip | Found in | Opens |
| --- | --- | --- |
| Access Chip Mk1 | Supply Crates (rare) | The vault at each tier 2 outpost |
| Access Chip Mk2 | Military Crates (rare) | The outer vault at the volcano |
| Access Chip Mk3 | Vault and Cargo crates (rare) | The volcano's core vault (cargo-grade loot) |

The chip is used up. The vault door stays open for 2 minutes and anyone can open it again from inside. Vault crates come back 15 minutes after they're emptied.

## Containers and loot tiers

| Container | Where | Loot |
| --- | --- | --- |
| **Barrel** (smash it) | Every outpost, scattered in the wild | Salvage, components, a little ammo |
| Supply Crate | Tier 1 camps, the wild | Basic tools, Scattergun/Revolver, padded armor, components, Mk1 chips |
| Food Crate, Medical Crate | Outposts | Food and water / meds |
| Military Crate | Tier 2 outposts, the volcano | Mid guns, plate armor, Ferro, Trigger Groups, Mk2 chips |
| Vault Crate | Behind chip doors, two in the open at the volcano | Top guns, Ferro armor, Lava Glass, Shaped Charges, Mk3 chips |
| Cargo Crate (locked) | The cargo airship | The best loot in the game |

Crates respawn at the same outpost after they're emptied (90 s for barrels and Supply, 3 min Military, 6 min Vault).

## Server events

**Cargo Airship** (every 2 hours, Jonah's choice; config in `DefaultGame.ini`): announced to the whole server, flies in high, then lands on a flat open spot away from bases. Its deck is low with ramps at both ends. It carries 3 Cargo Crates that are locked for 10 minutes, then open for 5 minutes, then it lifts off and anything left goes with it. The HUD shows the countdown, the distance, and a marker over the landing spot. Test it with the `VectraCargoEvent` console command.

More events can plug in later: subclass `AVectraServerEvent` and add it to `AVectraEventManager::Schedules`.

## Planned next (not in this PR)

- **Attachments**: Optic Lens sights, suppressor, extended mag, grip. These need attachment slots on guns first.
- A **Salvage Press** at outposts that breaks spare components back into Salvage (the Rust recycler idea, our version).
- Throwable explosive (a crude Blast Jar) and incendiary ammo.
- Guards (AI) at the volcano and on the airship.
