# Running a Vectra server online

Plain-language guide for Jonah. It covers what it takes to get a real Vectra server on the internet that people find through Steam. Steps marked **(Jonah)** need your hands: an account, a payment or a click on your PC. Everything else the AIs can prepare.

## The short version

1. **Now, free:** the game already uses Steam with Valve's test app (App ID 480, "Spacewar"). Two people who both own Steam can already find each other, party up and play. Either one hosts from the menu, or one of you runs a dedicated server.
2. **To run a real 24/7 server**, you need three things: Unreal Engine built from source (free, takes an afternoon), a packaged server build (one command), and a machine on the internet (about $60–150 a month).
3. **To launch on Steam under the name Vectra**, you need a Steamworks account and Vectra's own App ID ($100, one time), then change one line in the config.

## 1. How players find servers

- Every server, dedicated or a player hosting from the menu, registers with **Steam's server list**. The menu's PLAY tab asks Steam for that list and shows only Vectra servers, with players, time since wipe, next wipe and ping.
- While the game uses App ID 480, other developers' test games share that list. The browser hides them, because it only shows servers tagged `VECTRA_GAME=Vectra`.
- Inside the editor Steam switches itself off. The menu then searches your local network (LAN) instead, so PIE testing works the same as before. Add `-nosteam` to a packaged game to get the same LAN mode.
- **Parties:** in the menu, PARTY shows your Steam friends. Invite up to 5 of them. When the party leader joins or hosts a server, the rest of the party follows automatically, and the server puts the whole party on one team (the same kind of team the T invite makes).

## 2. Build Unreal Engine from source (Jonah, once)

The Epic Games Launcher version of Unreal can't build a dedicated server. A source build can, and it's still free.

1. **(Jonah)** Link your Epic account to GitHub: on epicgames.com go to Account → Apps and Accounts → GitHub → Connect, then accept the email invite to the `EpicGames` organization on GitHub.
2. Clone the 5.7 release branch (about 25 GB to download, and 150–250 GB of disk after building):
   `git clone -b 5.7 --depth 1 https://github.com/EpicGames/UnrealEngine.git C:\UE_5.7_Source`
3. In that folder run `Setup.bat`, then `GenerateProjectFiles.bat`.
4. Open `UE5.sln` in Visual Studio 2022, pick **Development Editor / Win64**, and build the `UE5` project. This takes 1–3 hours the first time.
5. Right-click `Vectra.uproject` → **Switch Unreal Engine version** → pick `C:\UE_5.7_Source`. From now on, open Vectra with this engine.

Keep the Launcher version installed until the source build has opened Vectra once without errors.

## 3. Package the server

The project already has a server target, `Source/VectraServer.Target.cs`.

**Windows server** (easiest to try first):
In the editor: Platforms → Windows → **Build Target: VectraServer** → Package Project. Or from a command prompt:

```
C:\UE_5.7_Source\Engine\Build\BatchFiles\RunUAT.bat BuildCookRun -project="C:\Users\jogde\Documents\Unreal Projects\Vectra\Vectra.uproject" -server -noclient -serverplatform=Win64 -build -cook -stage -pak -archive -archivedirectory="C:\VectraServerBuild" -serverconfig=Development
```

**Linux server** (cheaper hosting, and what most game hosts run): install Epic's Linux cross-compile toolchain for 5.7 (linked from Unreal's "Linux Development Requirements" page), then run the same command with `-serverplatform=Linux`.

**Steam files next to the server:** a Steam dedicated server also needs Steam's server libraries. On Windows, copy `steamclient64.dll`, `tier0_s64.dll` and `vstdlib_s64.dll` from a SteamCMD install into the folder that has `VectraServer.exe`. On Linux, copy `steamclient.so` to `~/.steam/sdk64/`. Without these files the server runs, but it doesn't appear in the list.

## 4. Start the server

```
VectraServer.exe /Game/Vectra/Maps/Lvl_Vectra -log -port=7777 -ServerName="Vectra EU #1"
```

- `-ServerName` is the name shown in the browser.
- Max players is 300 (`[/Script/Engine.GameSession]` in `Config/DefaultGame.ini`).
- The save and the wipe run by themselves. The world autosaves every 5 minutes. The wipe happens on Thursday at 19:00 UTC (`WipeDayOfWeek` and `WipeHourUtc` in `DefaultGame.ini`). The server then clears the save and loads the next wipe map (`Lvl_Vectra` → `_W2` → `_W3`). Remember to generate the W2/W3 maps and cook them into the build.
- The save lives in the server's `Saved/SaveGames` folder. Back that folder up if you care about a wipe in progress.
- Run the server as a service so it restarts if it crashes: NSSM on Windows, or `systemd` on Linux.

## 5. Ports (open these in the host's firewall)

| Port | Protocol | What for |
|---|---|---|
| 7777 | UDP | The game itself (change it with `-port=`; one port per server) |
| 27015 | UDP | Steam's server list asks the server for its info here (`GameServerQueryPort` in `DefaultEngine.ini`) |

Running two servers on one machine needs different ports for each, for example `-port=7778 -QueryPort=27016`.

A player hosting from the menu doesn't need open ports. Steam relays the connection, because the game uses Steam Sockets.

## 6. Where to host, and rough costs

300 players on one Unreal server needs a fast CPU (single-core speed matters most), 32–64 GB of RAM and a good uplink. Prices as of late 2026:

| Option | Rough cost | Good for |
|---|---|---|
| Your own PC, port-forwarded | free | Friends-only tests (your PC has to stay on) |
| Small cloud VPS (Hetzner Cloud, DigitalOcean, Vultr) | $10–40/month | 10–50 player test servers |
| Bare-metal server (Hetzner AX42 ~€99/month, OVHcloud RISE-1 ~$64/month plus setup, OVHcloud Game line) | $60–150/month each | Real 100–300 player servers, 1–2 per machine |
| Game-server hosts or Amazon GameLift / Edgegap | pay per hour or per player | Spinning up many servers later; costs more per server |

Start with one bare-metal Linux box in the region where most of your players are (US Central covers most of North America). OVHcloud announced big price rises for gaming servers in the second half of 2026, so compare current prices before you buy.

**(Jonah)** Make the hosting account and pay for the server. An AI can then walk you through the setup over SSH, or write the setup script.

## 7. Steamworks: Vectra's own App ID (Jonah, before release)

1. **(Jonah)** Sign up at partner.steamgames.com, fill in the tax and bank forms, and pay the **$100 Steam Direct fee**. This gets you Vectra's App ID. Valve gives the fee back after the game earns $1,000.
2. In Steamworks, under your app → Installation → **Dedicated Servers**, set up the server entries: product name `vectra`, game directory `vectra`, description `Vectra`. Valve may also create a separate "Dedicated Server" tool App ID, which the server uses when it's downloaded through SteamCMD.
3. Tell the AIs the App ID. They'll change:
   - `SteamDevAppId=480` → your App ID in `Config/DefaultEngine.ini`
   - add the Steam product/game-dir/description settings (`UE_PROJECT_STEAM*` definitions) to **both** `Vectra.Target.cs` and `VectraServer.Target.cs`, so that clients and servers find each other under Vectra's own name. Both have to match, or the browser shows nothing. They need the source engine build, which you will have by then.
   - a `steam_appid.txt` with the App ID next to the Shipping server build
4. Optional, later: Steam's anti-cheat (VAC) and Steam login checks for servers (`bVACEnabled`, `SteamAuthComponentModuleInterface`), and Steam Inventory if skins should be tradeable.

## 8. What's tested and what isn't

- None of this has been compiled yet. Steam friends, invites and parties can't be tested in the editor, because Steam is off there. Test them with a packaged (or Standalone) game on two PCs with two Steam accounts.
- To test party teams without Steam: start two standalone games with `-nosteam -Party=test`, host on one, and join from the other through the LAN list. They should start on the same team.

## Checklist: what needs Jonah

- [ ] Steam running and logged in when testing the packaged game
- [ ] Link Epic and GitHub accounts, then build UE 5.7 from source (section 2)
- [ ] A hosting account and a server (section 6)
- [ ] Steamworks account, $100 fee, Vectra's App ID (section 7)
