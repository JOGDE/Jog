# Vectra item roster, loot tiers and events

The loop is Rust's: break barrels and open crates at outposts for **Flux-Core** and **components**, learn blueprints at a workbench with Flux-Core, craft better gear, then raid and fight over the high-tier loot. The items are Vectra's own. The guns come from Jonah's 20-gun sheet (`Docs/ArtRefs/gun_roster.jpg`) and the loot tiers from his 5-tier loot design (2026-12-15).

Item ids in code never change (saves and recipes use them). Only the names shown in game are below. Code: `Inventory/VectraItemTypes.cpp` (items, rarity), `Inventory/VectraLootTables.cpp` (loot), `Crafting/VectraCraftingTypes.cpp` (recipes), `Combat/VectraGunTypes.cpp` (guns, armor), `Survival/VectraSurvivalComponent.cpp` (meds), `Combat/VectraCharge.cpp` (explosives), `World/VectraAirdrop.cpp` (airdrop).

**Workbench.** WB0 = craft anywhere, WB1/WB2/WB3 = needs that workbench level. "Loot" = can't be crafted. BP = Flux-Core to learn the blueprint.

**Guesses.** Jonah's sheet gives names and pictures only. Ammo, fire mode, numbers, workbench level and BP cost below are Claude's first pass, marked *(guess)* where Jonah hasn't said. Change anything.

## Rarity tiers (Jonah)

Every item with a tier shows a coloured strip along the bottom of its inventory slot.

| Tier | Colour | Share of spawns | Where |
| --- | --- | --- | --- |
| Common | White | 55% | Scrap Piles & Toolboxes (Supply Crates), barrels |
| Uncommon | Blue | 28% | Industrial Crates |
| Rare | Purple | 12% | Military & High-Sec Lockers |
| Epic | Gold | 4% | Vault Crates (behind chip doors), cargo airship |
| Legendary | Red | 1% | **Airdrops only** |

## Currency and resources

| Item | Where it comes from | Used for |
| --- | --- | --- |
| **Flux-Core** | Every barrel and crate | Blueprints, workbenches (the Rust "scrap" role; item id `scrap`). Look: `Docs/ArtRefs/flux_core.jpg` |
| Wood, Stone, Cloth | Gathering | Building, basics |
| Iron Ore → **Iron Shards** | Ore nodes, furnace | Tools, guns, ammo |
| Brimstone Ore → **Brimstone** | Ore nodes, furnace | Blast Powder, Slag and Arc ammo |
| Charcoal | Furnace (burning wood), barrels | Blast Powder |
| **Blast Powder** | Charcoal + Brimstone (WB1) | Ammo, explosives |
| **Ferro Ingot** | Industrial and better crates | WB2/WB3 guns and armor |
| **Lava Glass** | Vault and Cargo crates | Shaped Charges |

Components (loot only): Cordage, Steel Tube, Spring Coil, Trigger Group, Alloy Plate, Cog Set, Circuit Board, Optic Lens, Servo Motor.

## Guns (fixed recoil pattern on every gun, no bloom)

Damage is on the 100-HP scale per bullet (per pellet for shotguns).

| Gun | Rarity | Type | Ammo *(guess)* | Mag | Damage | Mode | Craft *(guess)* |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Scrapper 5.56 | Common | Drum AR | Dirty 5.56mm | 45 | 38 | Auto | WB1, BP 75 |
| Rivet-9 | Common | Nail SMG | Steel Nails | 30 | 24 | Auto | WB1, BP 50 |
| Skitter | Common | Machine pistol | Light Rounds | 24 | 22 | Auto | WB1, BP 75 |
| Cinder-7 | Uncommon | Carbine | Dirty 5.56mm | 30 | 45 | Auto | WB2, BP 250 |
| Buzzsaw-45 | Uncommon | SMG | Light Rounds | 30 | 30 | Auto | WB2, BP 200 |
| Breacher-12 | Uncommon | Pump shotgun | Improvised Shells | 6 | 12 × 15 | Pump | WB2, BP 150 |
| Shrapnel-8 | Uncommon | Drum shotgun | Improvised Shells | 8 | 10 × 11 | Semi | WB2, BP 250 |
| Long-Line | Uncommon | Scout rifle | 5.56mm AP | 8 | 62 | Semi | WB2, BP 200 |
| Thumper-GL | Uncommon | Grenade launcher | Pipe Bomb Round | 3 | blast | Semi | WB3, BP 500 |
| Valkyrie-M | Rare | Bullpup AR | 5.56mm AP | 30 | 42 | Auto | WB3, BP 500 |
| Jolt-X | Rare | Electric SMG | Energy Capacitor Cell | 36 | 24 | Auto | WB3, BP 400 |
| Vulture-308 | Rare | DMR | 5.56mm AP | 10 | 55 | Semi | WB3, BP 500 |
| Deadeye-MkII | Rare | Lever action | 5.56mm AP | 7 | 60 | Lever | WB2, BP 250 |
| Slag-Hammer | Rare | Slag cannon | High-Pressure Slag | 2 | 10 × 16 | Break-action | WB2, BP 250 |
| Kinetic-0 | Rare | Slug cannon | Improvised Shells | 4 | 92 | Single | WB3, BP 400 |
| Apex-47 | Epic | Heavy AR | 5.56mm AP | 30 | 50 | Auto | Loot |
| Rail-Spike | Epic | Rail rifle | Rail Slug | 3 | 110 | Single | Loot |
| Overclock LMG | Epic | LMG | 5.56mm AP | 100 | 40 | Auto | Loot |
| Arc-Welder | Epic | Arc beam | Energy Capacitor Cell | 40 | 15 | Auto (very fast) | Loot |
| Harpoon-X | Epic | Harpoon gun | Harpoon Bolt | 1 | 95 | Single | Loot |
| **"Prototype" Rail-Spike** | Legendary | | Rail Slug | 4 | 130 | Single | Airdrop |
| **"Vented" Overclock LMG** | Legendary | | 5.56mm AP | 150 | 42 | Auto | Airdrop |
| **"Hyper-Arc" Welder** | Legendary | | Energy Capacitor Cell | 60 | 17 | Auto | Airdrop |

60% of guns found in crates come with one magazine of their ammo (Jonah's rule).

### Ammo

| Ammo | Rarity | Loot stack | Craft |
| --- | --- | --- | --- |
| Dirty 5.56mm | Common | x40 | WB1 |
| Steel Nails | Common | x60 | WB1 |
| Improvised Shells | Common | x12 | WB1 |
| Light Rounds | Common | | WB1 |
| 5.56mm AP | Uncommon | x30 | WB2 (needs a Ferro Ingot) |
| High-Pressure Slag | Uncommon | x16 | WB2 |
| Energy Capacitor Cell | Uncommon | x40 | WB2 (needs a Circuit Board) |
| Pipe Bomb Round (40mm) | Uncommon | | WB3 |
| Harpoon Bolt | Rare | | WB2 |
| Rail Slug | Epic | | Loot |

## Armor (head / chest / legs)

Helmets only protect the head (Jonah's headshot reduction numbers). Chest pieces take the place of Jonah's shield vests until shields exist (see Open questions).

| Piece | Slot | Rarity | Bullet reduction | Craft |
| --- | --- | --- | --- | --- |
| Crude Helmet | Head | Common | 15% headshots | WB0 |
| Reinforced Hardhat | Head | Uncommon | 25% headshots | WB2 |
| Ballistic Mask | Head | Rare | 40% headshots | Loot |
| Apex Tactical Visor | Head | Epic | 50% headshots | Loot |
| Padded Vest | Chest | Common | 8% | WB0 |
| Scrap Vest | Chest | Common | 12% | WB1 |
| Kevlar Rig | Chest | Uncommon | 20% | WB2 |
| Kinetic Shield Vest | Chest | Rare | 28% | WB3 |
| Apex Overcharger | Chest | Epic | 35% | Loot |
| **"Apex Dread" Armor** | Chest | Legendary | 42% | Airdrop |
| Padded Trousers | Legs | Common | 5% | WB0 |
| Salvage Plate Tassets | Legs | Uncommon | 12% | WB1 |
| Ferro Greaves | Legs | Rare | 20% | WB3 |

## Meds and food

| Item | Rarity | Effect |
| --- | --- | --- |
| Cloth Wrap Bandage | Common | 25 HP over 3 s |
| Adrenaline Pen | Uncommon | +25 now, +15 over 3 s (sprint boost later, see Open questions) |
| Medkit-Nano | Rare | +100 instantly |
| Phoenix Injector | Epic | Full HP over 6 s, plus food and water |
| Tinned Stew, Trail Bar, Field Ration, Water Flask | | Food and water |

## Explosives (raiding)

| Charge | Rarity | Fuse | Building damage | To break a wall |
| --- | --- | --- | --- | --- |
| **Breach Charge** | Uncommon. WB1, BP 125 | 6 s | 150 | Wood 2, Stone 4, Sheet Metal 7 |
| **Shaped Charge** | Epic. WB3, BP 500 | 10 s | 550 | Wood or Stone 1, Sheet Metal 2, Armored 4 |

## Containers

| Container | Tier | Where | Main loot |
| --- | --- | --- | --- |
| **Barrel** (smash it) | Common | Every outpost, the wild | Flux-Core, components, a little ammo |
| Supply Crate (Scrap Piles & Toolboxes) | Common | Every outpost, the wild | Scrapper 5.56, Rivet-9, Skitter, common ammo, bandages, Scrap Vest, Crude Helmet |
| **Industrial Crate** *(new)* | Uncommon | 1 per tier 1 outpost, 3 per tier 2, 2 at the volcano | Cinder-7, Buzzsaw, Breacher, Long-Line, Shrapnel-8, Thumper, AP/Slag/Arc ammo, Adrenaline Pens, Kevlar Rig, Hardhat |
| Food Crate, Medical Crate | | Outposts | Food and water / meds |
| Military Crate (High-Sec Locker) | Rare | Tier 2 outposts, the volcano | Valkyrie-M, Jolt-X, Vulture, Deadeye, Slag-Hammer, Kinetic-0, Kinetic Shield Vest, Ballistic Mask, Medkit-Nano |
| Vault Crate | Epic | Behind chip doors, the volcano | Apex-47, Rail-Spike, Overclock, Arc-Welder, Harpoon-X, Apex Overcharger and Visor, Phoenix Injector, **Airdrop Signal** |
| Cargo Crate (locked) | Epic | The cargo airship | Same as Vault but more of it, Airdrop Signals more often |
| **Airdrop** | Legendary | Wherever a signal was thrown | One Legendary for sure, then 3-4 Epic items |

Within a container, Jonah's drop percentages are used as weights, so the relative odds match his sheet.

## Access chips and vaults

| Chip | Found in | Opens |
| --- | --- | --- |
| Access Chip Mk1 | Supply and Industrial Crates (rare) | The vault at each tier 2 outpost |
| Access Chip Mk2 | Military Crates (rare) | The outer vault at the volcano |
| Access Chip Mk3 | Vault and Cargo crates (rare) | The volcano's core vault |

## Server events

**Cargo Airship** (every 2 hours, Jonah's choice; config in `DefaultGame.ini`): announced to the whole server, lands on a flat open spot away from bases. It carries 3 Cargo Crates that are locked for 10 minutes, then open for 5 minutes, then it leaves. Test: `VectraCargoEvent`.

**Airdrop** (Jonah: "the player can throw them and it drops in from a retro space ship"): hold an **Airdrop Signal** and click to throw it. Where it lands it pops a tall pink smoke column. 8 s later the whole server is told an airdrop is inbound, with a marker. A retro rocket-style dropship flies over, kicks the crate out when it's overhead (about 25 s), and the crate floats down on a parachute (25 s). It lands as an **Airdrop** crate anyone can open. Thrown inside a base, the crate lands on the roof, never inside. Signals come from Vault Crates (rare) and the cargo airship. The cheat kit (`VectraGiveResources`) includes one for testing. Timings: `[/Script/Vectra.VectraDropship]` in `DefaultGame.ini`.

## Open questions for Jonah (from the loot design)

Nothing from the design was dropped. These parts aren't in the game yet, and each has a recommendation:

1. **Shields** (Scrap Battery, Shield Cell Bundle, Overcharge Core, shield capacity on vests, the shield half of the Phoenix Injector). Vectra has no shield bar yet. *Recommendation:* add an Apex-style shield bar on top of HP, fed by the chest piece, with the three shield items as its heals. For now, vests reduce damage instead.
2. **Attachments** (all of them, plus the compatibility rules). Guns have no attachment slots yet. *Recommendation:* add them next as their own task: sights, muzzle, mag, grip. The Vulture's thermal scope and the Long-Line's 3x come with it.
3. **Grenades** (Slag, Shock, Thermite Cluster). Throwing now exists (the airdrop signal uses it). *Recommendation:* add all three next; they're quick to build on that.
4. **Utility vs. abilities.** Grapple Fuel Canister overlaps Vex's grapple, the Deployable Jump-Pad overlaps a character ability, and the Magnetic Grapple Harness and Overdrive Jetpack are movement (Astra's area). *Recommendation:* make Grapple Fuel a "refill your tactical cooldown" item and leave out the Jump-Pad, Harness and Jetpack so the characters stay special. Jetpack only if you want it, done with Astra.
5. **Special gun tricks:** Jolt-X HUD disrupt, Valkyrie less recoil when moving, Rail-Spike pierce, Overclock spin-up, Arc-Welder chain beam, Harpoon tether, Kinetic-0 recoil jump, Cinder-7 burn, Apex-47 mid-air accuracy, and the legendary versions' extras. They have their stats and recoil now. *Recommendation:* add the tricks one gun at a time after you've played them.
6. **Adrenaline Pen sprint boost** touches movement (Astra). *Recommendation:* add it as a 5 s speed buff with Astra.
7. **Quantum Suture Kit** (revive). Downed and revive exist on teams. *Recommendation:* make it a faster revive / self-revive item.
8. **Weapon disassembly** (duplicates break down for 25/50/100 Flux-Core). The recycler thread is building this.
9. **"Per match" and "final circle" airdrops.** Vectra has no match or circle. *Recommendation:* the thrown Airdrop Signal plus the cargo airship cover this.
10. **Ammo per gun** (Light Rounds for Skitter and Buzzsaw, AP vs Dirty 5.56) is a guess. Tell me any you want changed.
