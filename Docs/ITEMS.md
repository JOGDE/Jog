# Vectra item roster, loot tiers and events

The loop is Rust's: break barrels and open crates at outposts for **Flux-Core** and **components**, learn blueprints at a workbench with Flux-Core, craft better gear, then raid and fight over the high-tier loot. The items are Vectra's own. The guns come from Jonah's 20-gun sheet (`Docs/ArtRefs/gun_roster.jpg`) and the loot tiers from his 5-tier loot design (2026-12-15).

Item ids in code never change (saves and recipes use them). Only the names shown in game are below. Code: `Inventory/VectraItemTypes.cpp` (items, rarity), `Inventory/VectraLootTables.cpp` (loot), `Crafting/VectraCraftingTypes.cpp` (recipes), `Combat/VectraGunTypes.cpp` (guns, armor), `Survival/VectraSurvivalComponent.cpp` (meds), `Combat/VectraCharge.cpp` (explosives), `World/VectraAirdrop.cpp` (airdrop).

**Workbench.** WB0 = craft anywhere, WB1/WB2/WB3 = needs that workbench level. BP = Flux-Core to learn the blueprint. Since 2026-12-15 **every item can be crafted** (Jonah: "craftable from other items like Rust"); the "Loot" entries below are still found in crates but now also have a Kinetic Forge recipe (see the crafting chain).

**Guesses.** Jonah's sheet gives names and pictures only. Ammo, fire mode, numbers, workbench level and BP cost below are Claude's first pass, marked *(guess)* where Jonah hasn't said. Change anything.

## Rarity tiers (Jonah)

Every item with a tier shows a coloured strip along the bottom of its inventory slot.

| Tier | Colour | Share of spawns | Where |
| --- | --- | --- | --- |
| Common | White | 55% | Scrap Piles & Toolboxes (Supply Crates), barrels |
| Uncommon | Blue | 28% | Industrial Crates |
| Rare | Purple | 12% | Military & High-Sec Lockers |
| Epic | Gold | 4% | Vault Crates (behind chip doors), cargo airship |
| Legendary | Red | 1% | **Airdrops** (or a costly Kinetic Forge upgrade of the epic item) |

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

Components: Cordage, Steel Tube, Spring Coil, Trigger Group, Alloy Plate, Cog Set, Circuit Board, Optic Lens, Servo Motor. Found in loot, or crafted (below).

## The crafting chain

Like Rust, everything is built up from what you gather: **raw** (wood, stone, cloth, ores, berries, cactus) → **furnace** (Iron Shards, Brimstone, Charcoal) → **materials and components** → **guns, armor, shields, meds, raid gear**. Each bench unlocks the next step. Components need no blueprint; the bench and their Flux-Core cost gate them. Every component costs more Flux-Core and metal than the Arc-Shredder gives back for it, so crafting and shredding can never make Flux-Core.

| Makes | Bench | Cost |
| --- | --- | --- |
| Cordage | WB0 | 15 Cloth, 3 Flux-Core |
| Steel Tube | WB1 | 40 Iron Shards, 8 Flux-Core |
| Spring Coil | WB1 | 30 Iron Shards, 10 Flux-Core |
| Alloy Plate | WB1 | 50 Iron Shards, 8 Flux-Core |
| Ferro Ingot | WB1 | 30 Iron Shards, 10 Charcoal |
| Cog Set | WB2 | 60 Iron Shards, 15 Flux-Core |
| Trigger Group | WB2 | 40 Iron Shards, 1 Spring Coil, 12 Flux-Core |
| Optic Lens | WB2 | 100 Stone, 1 Ferro Ingot, 20 Flux-Core |
| Circuit Board | WB2 | 2 Ferro Ingot, 20 Brimstone, 25 Flux-Core |
| Servo Motor | WB2 | 3 Ferro Ingot, 1 Cog Set, 1 Circuit Board, 10 Flux-Core |
| Lava Glass | WB2 | 150 Stone, 30 Brimstone, 30 Charcoal, 10 Flux-Core |

Items that used to be loot only, now craftable at the Kinetic Forge (WB3) once the blueprint is learned:

| Item | Cost | BP |
| --- | --- | --- |
| Apex-47 | 60 Ferro, 3 Steel Tube, 2 Spring, 2 Trigger Group, 1 Cog Set, 150 Flux-Core | 750 |
| Harpoon-X | 40 Ferro, 2 Steel Tube, 3 Spring, 3 Cordage, 1 Cog Set, 150 Flux-Core | 750 |
| Rail-Spike | 50 Ferro, 3 Steel Tube, 2 Servo, 2 Circuit Board, 2 Lava Glass, 175 Flux-Core | 900 |
| Overclock LMG | 80 Ferro, 4 Steel Tube, 2 Cog Set, 1 Servo, 1 Trigger Group, 175 Flux-Core | 900 |
| Arc-Welder | 50 Ferro, 4 Circuit Board, 1 Servo, 2 Lava Glass, 175 Flux-Core | 900 |
| "Prototype" Rail-Spike | a Rail-Spike + 2 Servo, 3 Circuit Board, 5 Lava Glass, 400 Flux-Core | 1500 |
| "Vented" Overclock LMG | an Overclock LMG + 3 Cog Set, 2 Servo, 3 Lava Glass, 400 Flux-Core | 1500 |
| "Hyper-Arc" Welder | an Arc-Welder + 4 Circuit Board, 2 Servo, 5 Lava Glass, 400 Flux-Core | 1500 |
| Ballistic Mask | 25 Ferro, 2 Alloy Plate, 1 Optic Lens, 20 Cloth, 60 Flux-Core | 450 |
| Apex Tactical Visor | 35 Ferro, 3 Alloy Plate, 1 Optic Lens, 1 Circuit Board, 120 Flux-Core | 750 |
| Apex Overcharger | 40 Ferro, 4 Alloy Plate, 2 Circuit Board, 1 Servo, 30 Cloth, 150 Flux-Core | 800 |
| "Apex Dread" Armor | an Apex Overcharger + 6 Alloy Plate, 1 Servo, 5 Lava Glass, 400 Flux-Core | 1500 |
| Phoenix Injector | 1 Medkit-Nano, 1 Adrenaline Pen, 1 Overcharge Core, 1 Lava Glass | 500 |
| Rail Slug x2 | 3 Ferro, 20 Blast Powder, 1 Lava Glass | 300 |
| Access Chip Mk1 / Mk2 / Mk3 | WB1 / WB2 / WB3; each needs the chip before it, plus Circuit Boards, Servo, Lava Glass and 50 / 150 / 400 Flux-Core | 100 / 300 / 750 |
| Airdrop Signal | 2 Circuit Board, 1 Servo, 50 Blast Powder, 10 Cloth, 600 Flux-Core | 1000 |

Food (WB0, no blueprint): Water Flask (4 Cactus Flesh, 5 Cloth), Trail Bar (4 Berries, 2 Cactus), Tinned Stew (6 Berries, 2 Cactus, 10 Iron Shards), Field Ration (WB1: a Stew, a Trail Bar and a Water Flask).

Only gathered and smelted resources (and door keys, which locks make) have no recipe. Recipes are in `Crafting/VectraCraftingTypes.cpp`; the raid set's are in `Combat/VectraRaidTypes.cpp`.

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
| Apex-47 | Epic | Heavy AR | 5.56mm AP | 30 | 50 | Auto | WB3, BP 750-900 |
| Rail-Spike | Epic | Rail rifle | Rail Slug | 3 | 110 | Single | WB3, BP 750-900 |
| Overclock LMG | Epic | LMG | 5.56mm AP | 100 | 40 | Auto | WB3, BP 750-900 |
| Arc-Welder | Epic | Arc beam | Energy Capacitor Cell | 40 | 15 | Auto (very fast) | WB3, BP 750-900 |
| Harpoon-X | Epic | Harpoon gun | Harpoon Bolt | 1 | 95 | Single | WB3, BP 750-900 |
| **"Prototype" Rail-Spike** | Legendary | | Rail Slug | 4 | 130 | Single | Airdrop, or WB3 upgrade (BP 1500) |
| **"Vented" Overclock LMG** | Legendary | | 5.56mm AP | 150 | 42 | Auto | Airdrop, or WB3 upgrade (BP 1500) |
| **"Hyper-Arc" Welder** | Legendary | | Energy Capacitor Cell | 60 | 17 | Auto | Airdrop, or WB3 upgrade (BP 1500) |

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
| Rail Slug | Epic | | WB3 |

## Armor (head / chest / legs)

Helmets only protect the head (Jonah's headshot reduction numbers). **Chest pieces carry your shield** (next section) instead of cutting bullet damage; they still soften melee and blasts. Leg pieces reduce leg-shot damage.

| Piece | Slot | Rarity | Bullet reduction / shield | Craft |
| --- | --- | --- | --- | --- |
| Crude Helmet | Head | Common | 15% headshots | WB0 |
| Reinforced Hardhat | Head | Uncommon | 25% headshots | WB2 |
| Ballistic Mask | Head | Rare | 40% headshots | Loot + WB3 |
| Apex Tactical Visor | Head | Epic | 50% headshots | Loot + WB3 |
| Padded Vest | Chest | Common | 25 shield | WB0 |
| Scrap Vest | Chest | Common | 50 shield | WB1 |
| Kevlar Rig | Chest | Uncommon | 75 shield | WB2 |
| Kinetic Shield Vest | Chest | Rare | 100 shield | WB3 |
| Apex Overcharger | Chest | Epic | 125 shield | Loot + WB3 |
| **"Apex Dread" Armor** | Chest | Legendary | 150 shield | Airdrop + WB3 |
| Padded Trousers | Legs | Common | 5% | WB0 |
| Salvage Plate Tassets | Legs | Uncommon | 12% | WB1 |
| Ferro Greaves | Legs | Rare | 20% | WB3 |

## Shields (Apex-style, Jonah approved 2026-12-15)

A blue shield bar sits above your health while you wear a shield chest piece. Damage hits the shield first; only what's left over reaches health. Shields don't refill on their own. The charge is stored **on the vest**: a newly crafted or looted vest is full, and a vest you take off, drop, or loot from a body keeps whatever charge it had. Numbers are Claude's first pass (25 per tier, like Apex); change any of them.

| Item | Rarity | Effect | Craft | Found in |
| --- | --- | --- | --- | --- |
| Scrap Battery | Common | +25 shield over 3 s | WB0: 20 Iron Shards, 10 Brimstone, 2 Cloth | Barrels, Supply and Medical Crates |
| Shield Cell Bundle | Uncommon | +50 shield over 4 s | WB1: 2 Scrap Batteries, 1 Cordage (BP 75) | Industrial, Medical and Military Crates |
| Overcharge Core | Rare | Fills any shield over 5 s | WB2: 1 Circuit Board, 3 Ferro, 30 Brimstone, 15 Flux-Core (BP 250) | Military, Vault and Cargo Crates |
| Phoenix Injector | Epic | Full health **and** full shield over 6 s, plus food and water | WB3 (above) | Vault and Cargo Crates |

Hold one and click to use it, like a bandage. You need a shield vest on. Test: `Vectra.GiveShieldKit`, `Vectra.HurtMe 40`, `Vectra.ShieldStatus` (console, listen host).

## Meds and food

| Item | Rarity | Effect |
| --- | --- | --- |
| Cloth Wrap Bandage | Common | 25 HP over 3 s |
| Adrenaline Pen | Uncommon | +25 now, +15 over 3 s, and you run 20% faster for 5 s |
| Grapple Fuel Canister | Uncommon | Your tactical ability is ready again, for any character (10 s between uses). WB2: 1 Circuit Board, 20 Brimstone, 30 Iron Shards (BP 150) |
| Medkit-Nano | Rare | +100 instantly |
| Quantum Suture Kit | Rare | While downed, hold E 8 s to get yourself up (used up). Carrying one: you revive teammates 1.5x faster |
| Phoenix Injector | Epic | Full HP and full shield over 6 s, plus food and water |
| Tinned Stew, Trail Bar, Field Ration, Water Flask | | Food and water |

## Attachments (Jonah approved 2026-12-15; names and numbers are Claude's first pass)

Every gun has four slots: **sight, muzzle, magazine, grip**. Hold the gun, open the inventory and click an attachment to fit it (it swaps out whatever was in that slot). The row of four buttons under your worn armor shows the held gun's slots; click one to take that attachment off. Attachments stay on the gun when it's moved, dropped, looted or saved, and the Arc-Shredder gives them back when it shreds the gun. **Right mouse with a gun out aims**: the view zooms 1.15x with iron sights, or by the sight's zoom.

| Attachment | Slot | Rarity | Effect | Fits | Craft |
| --- | --- | --- | --- | --- | --- |
| Holo-Dot Sight | Sight | Common | 1.4x zoom | Every gun | WB1, BP 75 |
| Ranger 3x Scope | Sight | Uncommon | 3x zoom | Rifles, marksman guns, launchers | WB2, BP 200 |
| Heat-Seer 6x Scope | Sight | Rare | 6x zoom (thermal look later, Astra) | Marksman guns | WB3, BP 500 |
| Hush-Can Suppressor | Muzzle | Uncommon | Shots heard 70% less far, -5% damage, -10% recoil | Pistol, SMGs, rifles, marksman | WB2, BP 200 |
| Kick-Brake | Muzzle | Common | -25% recoil | Pistol, SMGs, shotguns, rifles, marksman | WB1, BP 75 |
| Spin-Booster | Muzzle | Uncommon | +12% fire rate, -5% damage | Pistol, SMGs, rifles | WB2, BP 250 |
| Fat-Mag | Magazine | Uncommon | +50% magazine, 15% slower reload | Pistol, SMGs, rifles, marksman, energy | WB2, BP 250 |
| Snap-Mag | Magazine | Common | 30% faster reload | Also shotguns | WB1, BP 100 |
| Anchor Grip | Grip | Common | -15% recoil | SMGs, shotguns, rifles, marksman, energy | WB1, BP 100 |
| Gyro Brace | Grip | Rare | -30% recoil | Rifles, marksman, energy | WB3, BP 500 |

Gun families: pistol = Skitter. SMGs = Rivet-9, Buzzsaw-45. Shotguns = Breacher-12, Shrapnel-8, Slag-Hammer. Rifles = Scrapper, Cinder-7, Valkyrie-M, Apex-47, both Overclocks. Marksman = Long-Line, Vulture, Deadeye, Kinetic-0, both Rail-Spikes. Energy = Jolt-X, both Arc-Welders. Launchers = Thumper-GL, Harpoon-X. Recoil stays a fixed pattern; attachments only scale it. Code: `Combat/VectraAttachmentTypes.cpp`. Test: `Vectra.GiveAttachmentKit`, `Vectra.GunStats`.

## Grenades (Jonah approved 2026-12-15)

Hold one and click to throw, like the Slag-Flask. They're for fighting players and do little to walls.

| Grenade | Rarity | What it does | Craft |
| --- | --- | --- | --- |
| Slag Grenade | Common | Bounces, blows after 3 s: up to 80 damage in 3.5 m | WB1: 20 Blast Powder, 30 Iron Shards, 2 Cloth (BP 75) |
| Shock Grenade | Uncommon | Sticks to what it hits, 1.5 s later: 35 damage and everyone within 3 m is locked in place for 1.25 s | WB2, makes 2: 10 Blast Powder, 1 Circuit Board, 25 Iron Shards (BP 150) |
| Thermite Cluster | Rare | Bounces, then burns a 2.6 m patch for 8 s (18 damage a second to players, slowly burns wood) | WB2: 40 Brimstone, 30 Charcoal, 25 Iron Shards, 5 Cloth (BP 200) |

## Gun tricks (Jonah approved 2026-12-15; numbers are a first pass)

Each trick sits on top of the gun's fixed recoil pattern. Code: `Combat/VectraGunTricks.cpp`.

| Gun | Trick |
| --- | --- |
| Valkyrie-M | 25% less recoil while moving |
| Apex-47 | 40% less recoil in the air |
| Overclock LMG | Spins up: half fire rate at the start of a spray, full speed after 10 shots. The "Vented" version has no spin-up |
| Kinetic-0 | Recoil jump: firing in the air, or straight down, throws you back |
| Cinder-7 | Hits set the target burning: 3 damage a second for 3 s (a new hit restarts it) |
| Jolt-X | Hits scramble the target's compass and markers for 2 s |
| Arc-Welder | Hits arc to the nearest other player within 4 m for 40% damage. "Hyper-Arc" arcs twice |
| Rail-Spike | Slugs pierce: the next player behind (within 15 m) takes 60%. "Prototype" does 80%, through two |
| Harpoon-X | A hit yanks the target toward you |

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

1. **Shields**: done (see Shields above). Jonah approved the recommendations on 2026-12-15 ("go with your picks"); items 2-7 below follow, in order.
2. **Attachments**: done (see Attachments above). Your loot sheet's compatibility rules weren't in the doc I had, so the "Fits" column is my guess. Send the sheet if it differs.
3. **Grenades**: done (see Grenades above).
4. **Utility vs. abilities**: done as recommended (Grapple Fuel refills the tactical; no Jump-Pad, Harness or Jetpack). Original note: Grapple Fuel Canister overlaps Vex's grapple, the Deployable Jump-Pad overlaps a character ability, and the Magnetic Grapple Harness and Overdrive Jetpack are movement (Astra's area). *Recommendation:* make Grapple Fuel a "refill your tactical cooldown" item and leave out the Jump-Pad, Harness and Jetpack so the characters stay special. Jetpack only if you want it, done with Astra.
5. **Special gun tricks**: done (see Gun tricks above). Original list: Jolt-X HUD disrupt, Valkyrie less recoil when moving, Rail-Spike pierce, Overclock spin-up, Arc-Welder chain beam, Harpoon tether, Kinetic-0 recoil jump, Cinder-7 burn, Apex-47 mid-air accuracy, and the legendary versions' extras. They have their stats and recoil now. *Recommendation:* add the tricks one gun at a time after you've played them.
6. **Adrenaline Pen sprint boost**: done, a 5 s +20% speed buff through a small `SpeedBoost` hook in Astra's movement component (flagged on #12).
7. **Quantum Suture Kit** (revive): done. Downed, hold E 8 s to get yourself up (uses the kit); carrying one makes your teammate revives 1.5x faster. Rare, WB2 (1 Medkit-Nano, 1 Circuit Board, 2 Cordage, 15 Cloth, BP 250). See "Downed and revive" in `DESIGN.md`.
8. **Weapon disassembly** (duplicates break down for 25/50/100 Flux-Core). The recycler thread is building this.
9. **"Per match" and "final circle" airdrops.** Vectra has no match or circle. *Recommendation:* the thrown Airdrop Signal plus the cargo airship cover this.
10. **Ammo per gun** (Light Rounds for Skitter and Buzzsaw, AP vs Dirty 5.56) is a guess. Tell me any you want changed.
