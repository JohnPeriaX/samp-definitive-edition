<p align="center">
  <img src="docs/logo.svg" alt="SA-MP: Definitive Edition" width="560">
</p>

<p align="center">
  <b>SA-MP multiplayer for GTA San Andreas: The Definitive Edition</b><br>
  Join ordinary SA-MP 0.3.7 and open.mp servers from the Definitive Edition.
</p>

<p align="center">
  <a href="https://github.com/PainFrenemy2/samp-definitive-edition/releases/latest"><img src="https://img.shields.io/github/v/release/PainFrenemy2/samp-definitive-edition?label=download&color=f0a830" alt="Download"></a>
  <img src="https://img.shields.io/badge/SA--MP-0.3.7--R2-a9c4e4" alt="SA-MP 0.3.7-R2">
  <img src="https://img.shields.io/badge/open.mp-compatible-2f5a26" alt="open.mp compatible">
  <img src="https://img.shields.io/badge/Windows-x64-4d5f75" alt="Windows x64">
</p>

<p align="center">
  <a href="#install">Install</a> ·
  <a href="#features">Features</a> ·
  <a href="#keys-and-commands">Keys and commands</a> ·
  <a href="#faq">FAQ</a> ·
  <a href="#building">Building</a>
</p>

---

**SA-MP: Definitive Edition** (SA-MP DE) is a SA-MP client for the Definitive Edition of GTA San Andreas. It speaks
the SA-MP 0.3.7 protocol, so it plays on the servers that already exist, and it aims to behave exactly like the
original SA-MP client: the same chat, dialogs, text draws, sync and rules, with the art of the Definitive Edition.

The client is one file, `version.dll`, next to the game; the executable is not patched. Servers are joined from the
[open.mp launcher](https://github.com/PainFrenemy2/launcher), as SA-MP's were from its server browser; started by
itself, the game stays the plain game.

> [!NOTE]
> Work in progress: new builds come often. [Features](#features) shows what is done and what is not yet.

## Install

1. Download `samp-de-<version>-setup.exe` from the [latest release](https://github.com/PainFrenemy2/samp-definitive-edition/releases/latest)
   and run it. It finds the game (Steam finds it by itself), checks it, puts the client next to `SanAndreas.exe`
   and installs the open.mp launcher with the Definitive Edition in it.
2. Start the open.mp launcher, pick a server, join. If the launcher has the classic GTA San Andreas chosen:
   *Settings → Game → GTA: San Andreas - The Definitive Edition*.

The launcher installs new versions of the client by itself when you join. Started from Steam or its exe, the game
is the plain game. To remove the client: *Apps & features → samp-de*; a `version.dll` of another mod that the setup
found in its place comes back.

<details>
<summary>By hand, without the setup</summary>

1. Put `version.dll` from the release in `GTA San Andreas - The Definitive Edition\Gameface\Binaries\Win64\`, next to
   `SanAndreas.exe`.
2. Join a server with the launcher (`omp-launcher.exe -h 127.0.0.1 -p 7777 -n Your_Name -g "<the game's folder>"`
   works too), or write the server in `samp-de.ini` (made on the first start) and go online at every start:

   ```ini
   [server]
   host=127.0.0.1
   port=7777
   name=Your_Name
   password=

   [boot]
   online=always
   ```

To remove it, delete `version.dll`.

</details>

## Features

Ticked: works. Not ticked: not done yet. The names are the SA-MP scripting functions a server uses.

| Part | Done |
| --- | --- |
| Connection | `█████████░` 6 / 7 |
| Sync | `███████░░░` 9 / 13 |
| Players | `████████░░` 20 / 25 |
| Vehicles | `████████░░` 9 / 12 |
| Objects and the world | `███████░░░` 14 / 20 |
| Camera | `██████░░░░` 3 / 5 |
| Interface | `█████████░` 11 / 12 |
| Server settings | `█████░░░░░` 5 / 10 |
| Keys and client commands | `██████░░░░` 3 / 5 |
| The game | `███████░░░` 5 / 7 |
| **All** | **85 / 116** |

<details>
<summary><b>Connection</b> (6 of 7)</summary>

- [x] Joins SA-MP 0.3.7 and open.mp servers as client 0.3.7-R2
- [x] Server password; wrong password, banned, full and lost connection messages
- [x] Reconnects like SA-MP when the connection is lost
- [x] RCON: `/rcon login`, `/rcon <command>`
- [x] Network statistics (F5)
- [x] Debug log of the network and the game (`samp-de.debug.log`)
- [ ] Server browser (favourites, internet list): for now the server is set in `samp-de.ini`

</details>

<details>
<summary><b>Sync</b> (9 of 13)</summary>

- [x] On foot
- [x] Driver
- [x] Passenger
- [x] Spectator
- [x] Weapons, money and drunk level
- [x] Player markers
- [x] Scores and pings
- [x] Paused sign when the game is in its menu or in the background
- [x] Damage given and taken: `OnPlayerGiveDamage`, `OnPlayerTakeDamage`
- [ ] Aim: where the camera looks and the weapon aims (`GetPlayerCameraPos`, `GetPlayerCameraFrontVector`, ...)
- [ ] Bullets: `OnPlayerWeaponShot` and lag compensation shooting
- [ ] Unoccupied vehicles
- [ ] Trailers

</details>

<details>
<summary><b>Players</b> (20 of 25)</summary>

- [x] Players appear and disappear with streaming, with names, colours, scores and pings
- [x] `SetPlayerSkin`, SA-MP's own skins included
- [x] `SetPlayerName`, `SetPlayerColor`, `SetPlayerMarkerForPlayer`
- [x] `SetPlayerPos`, `SetPlayerPosFindZ`, `SetPlayerFacingAngle`
- [x] `SetPlayerHealth`, `SetPlayerArmour`
- [x] `GivePlayerMoney`, `ResetPlayerMoney`
- [x] `GivePlayerWeapon`, `ResetPlayerWeapons`, `SetPlayerArmedWeapon`, `SetPlayerAmmo`
- [x] `SetPlayerInterior`, `SetPlayerVirtualWorld`
- [x] `TogglePlayerControllable`, `SetPlayerVelocity`
- [x] `SetPlayerSpecialAction`, `ApplyAnimation`, `ClearAnimations`
- [x] `SetPlayerFightingStyle`, `SetPlayerSkillLevel`
- [x] `SetPlayerDrunkLevel`, `SetPlayerWantedLevel`
- [x] `SetPlayerAttachedObject`, `AttachObjectToPlayer`
- [x] `SetPlayerChatBubble`, `ShowPlayerNameTagForPlayer`
- [x] `SetSpawnInfo`, `SpawnPlayer`, `ForceClassSelection`, class selection
- [x] `TogglePlayerSpectating`, `PlayerSpectatePlayer`, `PlayerSpectateVehicle`
- [x] `SetPlayerTime`, `TogglePlayerClock`, `SetPlayerWeather`, `SetPlayerWorldBounds`
- [x] `PlayerPlaySound`
- [x] Deaths and the kill list (`SendDeathMessage`)
- [x] Walk styles per skin like SA-MP
- [ ] `SetPlayerTeam`: teammates cannot hurt each other
- [ ] `PlayAudioStreamForPlayer`, `StopAudioStreamForPlayer`
- [ ] `EnablePlayerCameraTarget` (`GetPlayerCameraTargetPlayer` and the like)
- [ ] `SetPlayerShopName`
- [ ] `PlayCrimeReportForPlayer`

</details>

<details>
<summary><b>Vehicles</b> (9 of 12)</summary>

- [x] Vehicles appear and disappear with streaming, with colours, paintjobs, tuning parts and sirens
- [x] `SetVehicleParamsEx`: engine, lights, alarm, doors, bonnet, boot, objective
- [x] `SetVehicleParamsForPlayer`
- [x] `SetVehicleHealth`, `RepairVehicle`, `UpdateVehicleDamageStatus`
- [x] `SetVehiclePos`, `SetVehicleZAngle`, `SetVehicleVelocity`, `LinkVehicleToInterior`
- [x] `AddVehicleComponent`, `RemoveVehicleComponent`, `ChangeVehiclePaintjob`, `ChangeVehicleColor`
- [x] `PutPlayerInVehicle`, `RemovePlayerFromVehicle`
- [x] `AttachTrailerToVehicle`, `DetachTrailerFromVehicle`
- [x] Getting in and out, vehicle death, damage reports (`OnVehicleDamageStatusUpdate`)
- [ ] `SetVehicleNumberPlate`
- [ ] `DisableRemoteVehicleCollisions`
- [ ] Changes made in mod shops (`OnVehicleMod`, `OnVehiclePaintjob`, `OnVehicleRespray`)

</details>

<details>
<summary><b>Objects and the world</b> (14 of 20)</summary>

- [x] `CreateObject`, `CreatePlayerObject`, `DestroyObject`
- [x] `MoveObject`, `StopObject`, `SetObjectPos`, `SetObjectRot`
- [x] `AttachObjectToVehicle`, `AttachObjectToObject`
- [x] `SetObjectMaterial`, `SetObjectMaterialText`
- [x] SA-MP's own object models (18631 and up)
- [x] `RemoveBuildingForPlayer`
- [x] `CreatePickup`, `AddStaticPickup`
- [x] `SetPlayerCheckpoint`, `SetPlayerRaceCheckpoint` and disabling them
- [x] `SetPlayerMapIcon`, `RemovePlayerMapIcon`
- [x] `Create3DTextLabel`, `CreatePlayer3DTextLabel`, attached to players and vehicles
- [x] `CreateActor` with animations, position, angle and health
- [x] `CreateExplosion`
- [x] `SetWeather`, `SetWorldTime`, `SetGravity`
- [x] Building entrances, `DisableInteriorEnterExits`
- [ ] Gang zones: `GangZoneShowForPlayer`, `GangZoneFlashForPlayer` and the rest (read, not drawn yet)
- [ ] Menus: `CreateMenu`, `ShowMenuForPlayer`, `OnPlayerSelectedMenuRow`
- [ ] `EditObject`, `EditPlayerObject`, `SelectObject`, `EditAttachedObject`
- [ ] `SetObjectNoCameraCol`
- [ ] `OnPlayerGiveDamageActor`
- [ ] Bribe and other pickups picked up from a vehicle

</details>

<details>
<summary><b>Camera</b> (3 of 5)</summary>

- [x] `SetPlayerCameraPos`, `SetPlayerCameraLookAt`, `SetCameraBehindPlayer`
- [x] `InterpolateCameraPos`, `InterpolateCameraLookAt`
- [x] `TogglePlayerWidescreen` (open.mp)
- [ ] `AttachCameraToObject`, `AttachCameraToPlayerObject`
- [ ] The camera behind the player as in the original game: turns behind on its own, with inertia

</details>

<details>
<summary><b>Interface</b> (11 of 12)</summary>

- [x] Chat: SA-MP's layout, `{RRGGBB}` colours, timestamps, page and font size, input history
- [x] `ShowPlayerDialog`: message box, input, list, password, tab list, tab list with headers
- [x] Text draws and player text draws: all fonts, boxes, sprites, model previews
- [x] `SelectTextDraw`, `OnPlayerClickTextDraw`, `OnPlayerClickPlayerTextDraw`
- [x] `GameTextForPlayer`
- [x] Kill list
- [x] Score board (Tab) with search and `OnPlayerClickPlayer`
- [x] Name tags with health and armour bars
- [x] Players and vehicles on the radar and the map
- [x] Loading screen
- [x] Screenshots (F8)
- [ ] `OnPlayerClickMap` (a waypoint on the map)

</details>

<details>
<summary><b>Server settings</b> (5 of 10)</summary>

- [x] `ShowNameTags`, `SetNameTagDrawDistance`, `DisableNameTagLOS`
- [x] `ShowPlayerMarkers`
- [x] `ManualVehicleEngineAndLights`
- [x] `UsePlayerPedAnims`
- [x] `DisableInteriorEnterExits`
- [ ] `EnableZoneNames`
- [ ] `AllowInteriorWeapons`
- [ ] `EnableVehicleFriendlyFire`
- [ ] `EnableStuntBonusForAll`, `EnableStuntBonusForPlayer`
- [ ] `SetDeathDropAmount`

</details>

<details>
<summary><b>Keys and client commands</b> (3 of 5)</summary>

- [x] T and F6 (chat), Tab (score board), F5 (network), F7 (chat display), F8 (screenshot)
- [x] `/q`, `/quit`, `/save`, `/rs`, `/fpslimit`, `/pagesize`, `/fontsize`, `/timestamp`
- [x] `/dl`, `/mem`, `/interior`, `/nametagstatus`, `/rcon`
- [ ] F4 (class selection after the next death), F9 (kill list on and off)
- [ ] `/headmove`, `/audiomsg`, `/ctd`

</details>

<details>
<summary><b>The game</b> (5 of 7)</summary>

- [x] The story is off: no random people, traffic, trains or planes, no police chases, no mission leftovers
- [x] Straight into the server: the intro and the menus are skipped
- [x] Room for what servers put into the world (bigger pools than the story needs)
- [x] SA-MP's classic look where the original game is installed (`original_game` in `samp-de.ini`)
- [x] Crash reports
- [ ] Other players' running looks natural (no floating)
- [ ] Vehicle sounds never hang

</details>

## Keys and commands

| Key | What it does |
| --- | --- |
| T, F6 | Write in the chat |
| Tab | Score board |
| F1 | Help |
| F2 | The client's commands |
| F3 | Client settings |
| F5 | Network statistics |
| F7 | Chat: dimmer or hidden |
| F8 | Screenshot to `Documents\GTA San Andreas User Files\SAMP\screens` |

| Command | What it does |
| --- | --- |
| `/q`, `/quit` | Quit the game |
| `/save [text]`, `/rs [text]` | Save the position to `savedpositions.txt` / `rawpositions.txt` |
| `/pagesize 10-20` | Chat lines on the screen |
| `/fontsize` | Chat text size |
| `/timestamp` | Times in front of chat lines |
| `/fpslimit` | Frame rate limit |
| `/nametagstatus` | Name tag icons |
| `/dl` | Vehicle info labels |
| `/mem` | Memory in use |
| `/interior` | Your interior id |
| `/rcon` | Server remote console |

## FAQ

**Which servers can I join?** Any SA-MP 0.3.7 or open.mp server. The client reports itself as 0.3.7-R2.

**Do I need the original GTA San Andreas?** No. If it is installed, set its folder as `original_game` in
`samp-de.ini` and the client uses its pictures for text draws the Definitive Edition does not have.

**Which version of the game?** The current PC release of the Definitive Edition. A game update can move the
addresses the client uses; then wait for a new build.

**A server kicks me.** Open an issue with what you did, the kick message and `samp-de.debug.log` from the game folder.

**How do I go back to the normal game?** Start it from Steam: without the launcher it is the normal game. To remove
the client: *Apps & features → samp-de*, or delete `version.dll`.

## Building

You need Windows and Visual Studio 2022 or newer with *Desktop development with C++* (it brings CMake and Ninja).

```bat
git clone --recursive https://github.com/PainFrenemy2/samp-definitive-edition.git
cd samp-definitive-edition
build.bat
```

The result is `build\client\version.dll` with its `version.pdb`. The setup is built from it with NSIS 3:
`powershell -File installer\build.ps1 -Launcher <the launcher's setup>`. By hand, from an *x64 Native Tools Command Prompt*:

```bat
cmake -S . -B build\client -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build\client
```

| Folder | What is there |
| --- | --- |
| `client/src/net` | The network: a RakNet-compatible transport and the SA-MP session (join, RPCs, sync) |
| `client/src/game` | The game side: players, vehicles, objects, pickups and the world |
| `client/src/ui` | Chat, dialogs, text draws, score board and name tags, drawn with Dear ImGui |
| `installer` | The setup (NSIS): finds and checks the game, installs and checks the client, keeps another mod's `version.dll` |
| `third_party` | MinHook (BSD 2-Clause), Dear ImGui (MIT), FreeType (FreeType License), stb_image (MIT) |

## Disclaimer

A fan project. Not affiliated with or endorsed by Rockstar Games, Take-Two Interactive, the SA-MP team or open.mp.
You need your own copy of the game; no game files are in this repository.
