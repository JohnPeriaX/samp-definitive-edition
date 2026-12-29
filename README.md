<p align="center">
  <img src="docs/banner.jpg" alt="GTA San Andreas: The Definitive Edition, SA-MP" width="100%">
</p>

<p align="center">
  <b>SA-MP multiplayer for GTA San Andreas: The Definitive Edition</b><br>
  Join ordinary SA-MP 0.3.7 and open.mp servers from the Definitive Edition.
</p>

<p align="center">
  <a href="https://github.com/PainFrenemy2/samp-definitive-edition/releases/latest"><img src="https://img.shields.io/github/v/release/PainFrenemy2/samp-definitive-edition?label=download&color=f0a830" alt="Download"></a>
  <a href="https://github.com/PainFrenemy2/samp-definitive-edition/releases"><img src="https://img.shields.io/github/downloads/PainFrenemy2/samp-definitive-edition/total?color=4d5f75" alt="Downloads"></a>
  <img src="https://img.shields.io/badge/SA--MP-0.3.7%20R1%E2%80%93R5-a9c4e4" alt="SA-MP 0.3.7 R1 to R5">
  <img src="https://img.shields.io/badge/open.mp-compatible-2f5a26" alt="open.mp compatible">
  <img src="https://img.shields.io/badge/game-Steam%20only-1b2838" alt="Steam only">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-non--commercial-c0392b" alt="License: non-commercial"></a>
  <a href="https://www.youtube.com/@null-code"><img src="https://img.shields.io/badge/YouTube-null%20code-ff0000?logo=youtube&logoColor=white" alt="YouTube: null code"></a>
</p>

<p align="center">
  <a href="#install"><b>Install</b></a> ·
  <a href="#screenshots">Screenshots</a> ·
  <a href="#what-is-done">What is done</a> ·
  <a href="#keys-and-commands">Keys and commands</a> ·
  <a href="#faq">FAQ</a> ·
  <a href="docs/INSTALL.md">Mods and problems</a> ·
  <a href="CHANGELOG.md">Changes</a> ·
  <a href="#building">Building</a> ·
  <a href="#license">License</a>
</p>

---

**SA-MP: Definitive Edition** (SA-MP DE) is a SA-MP client for the Definitive Edition of GTA San Andreas. It speaks
the SA-MP 0.3.7 protocol, so it plays on the servers that already exist, and it aims to behave exactly like the
original SA-MP client: the same chat, dialogs, text draws, sync and rules, with the art of the Definitive Edition.

The client is one file, `version.dll`, next to the game; the game itself is not changed. Servers are joined from the
[open.mp launcher](launcher/), as SA-MP's were from its server browser; started by itself, the game stays the plain
game with its story.

- **The servers you know.** SA-MP 0.3.7 and open.mp servers need no change for it.
- **SA-MP's rules.** Sync, damage, lag compensation, camera, dialogs and text draws do what SA-MP's do. Where they do not, it is a
  bug: [tell us](https://github.com/PainFrenemy2/samp-definitive-edition/issues).
- **This game's art.** Characters, vehicles, weapons and the models in text draws are those of the Definitive Edition.
- **Simple to install.** One setup, updates that install themselves, texts in 21 languages.

<p align="center">
  <a href="https://www.youtube.com/watch?v=RdYp5cEgyu8"><img src="docs/screens/city.jpg" alt="A car in Commerce, Los Santos, on a server: watch the video" width="100%"></a>
  <br><a href="https://www.youtube.com/watch?v=RdYp5cEgyu8"><b>▶ Watch it on YouTube</b></a> · channel <a href="https://www.youtube.com/@null-code">null code</a>
</p>

## Screenshots

Taken in the game on servers, with F8.

<table>
  <tr>
    <td width="50%"><img src="docs/screens/biker.jpg" alt="A player on a Sanchez beside a wall with palms" width="100%"><br><sub>On the road in Los Santos</sub></td>
    <td width="50%"><img src="docs/screens/helicopter.jpg" alt="A helicopter over a car park at night" width="100%"><br><sub>Over Commerce at night</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/screens/shop.jpg" alt="A shop a server has made of text draws" width="100%"><br><sub>A server's shop: text draws with this game's own models in them</sub></td>
    <td width="50%"><img src="docs/screens/hall.jpg" alt="A city hall a server has built from objects" width="100%"><br><sub>A city hall a server has built from objects</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/screens/drift.jpg" alt="A tuned Elegy on a wet car park" width="100%"><br><sub>Tuning parts and paintjobs, on wet asphalt</sub></td>
    <td width="50%"><img src="docs/screens/quarry.jpg" alt="Players aiming at each other in the quarry" width="100%"><br><sub>A fight in the quarry</sub></td>
  </tr>
</table>

<details>
<summary><b>More screenshots</b></summary>
<br>

<table>
  <tr>
    <td width="50%"><img src="docs/screens/country.jpg" alt="A player on a Sanchez in the grass, a plane upside down above" width="100%"><br><sub>Somebody is showing off over the Randolph Industrial Estate</sub></td>
    <td width="50%"><img src="docs/screens/garage.jpg" alt="A player in front of an old car and its garages" width="100%"><br><sub>A garage, and things a server attaches to its players</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/screens/dialog.jpg" alt="A server's dialog" width="100%"><br><sub>A dialog, laid out as SA-MP's</sub></td>
    <td width="50%"><img src="docs/screens/faces.jpg" alt="Two players in a city hall" width="100%"><br><sub>The characters are those of this game</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/screens/classes.jpg" alt="Choosing a character at the airport" width="100%"><br><sub>Choosing a character</sub></td>
    <td width="50%"><img src="docs/screens/derby.jpg" alt="A derby car in the rain" width="100%"><br><sub>A derby in the rain</sub></td>
  </tr>
</table>

</details>

## Install

**You need** GTA San Andreas: The Definitive Edition **bought on [Steam](https://store.steampowered.com/app/1547000/)** and up to
date, Windows 10 or 11 (64-bit) and an internet connection. Pirated copies do not work, copies from other stores are not tested,
and the original San Andreas of 2004 is another game.

### 1. Start the game once

Install the game in Steam and start it from there. Sign in to the Rockstar Games Launcher it opens, wait for the main menu and
quit the game. Without this first start it cannot be started for a server.

### 2. Download the setup

Open the **[latest release](https://github.com/PainFrenemy2/samp-definitive-edition/releases/latest)** and take `samp-de-<version>-setup.exe` from **Assets** at the
bottom. This one file has everything in it: the client and the open.mp launcher.

### 3. Run the setup

If Windows says *"Windows protected your PC"*, press *More info → Run anyway*: the setup is not code-signed yet. Then:

- press **Next** and leave both parts ticked;
- the folder of the game is found by itself, so press **Install** and then **Finish**.

<p align="center">
  <img src="docs/install/setup-parts.png" alt="The setup: both parts are ticked" width="49%">
  <img src="docs/install/setup-folder.png" alt="The setup: the folder of the game" width="49%">
</p>

### 4. Choose the game in the launcher

The open.mp launcher starts when the setup is finished. Look at its settings once:

1. open them with the **gear**;
2. choose **GTA: San Andreas - The Definitive Edition**;
3. the folder of the game stands below. If it is empty, press **Find automatically**.

<p align="center">
  <img src="docs/install/launcher-game.png" alt="The settings of the launcher with the Definitive Edition chosen" width="88%">
</p>

### 5. Join a server

1. Find a server under **Internet**, or add its address with the green **+**;
2. **double-click** it;
3. type your **nickname**;
4. **SA-MP Version** has to say **Definitive Edition**;
5. press **Connect**.

<p align="center">
  <img src="docs/install/launcher-join.png" alt="The window for joining a server" width="88%">
</p>

The game starts through Steam and joins the server by itself. The first time takes a moment longer: the client makes SA-MP's world
(no story, empty streets) from the files of your own game.

### Good to know

- **The story is still there.** Start the game from Steam as always: without the launcher it is the plain game.
- **Updates come by themselves.** The launcher installs new versions of the client and of itself.
- **Mods.** Graphics mods in `~mods` can stay. An ASI loader called `version.dll` has to be renamed to `winmm.dll` first:
  [more about mods](docs/INSTALL.md#into-a-game-with-mods-a-modpack).
- **A server lets only R5 in?** Choose *Definitive Edition R5* as the SA-MP version for it (R1, R3 and R4 are there too).
- **Language.** The client speaks the language of your game. F3 → *Language* has eight more (Ukrainian, Thai, Lithuanian, Serbian,
  Indonesian, Romanian, Turkish, Vietnamese), and [a text file](CONTRIBUTING.md#translating) adds yours.
- **Something does not work?** The [install guide](docs/INSTALL.md#when-something-does-not-work) lists what you may see and what to
  do. It also tells how to install by hand.
- **To remove it:** *Windows Settings → Apps → samp-de*, and *Open Multiplayer Launcher* in the same list.


<details>
<summary>Local server settings</summary>

   ```ini
   [server]
   host=127.0.0.1
   port=7777
   name=Your_Name
   password=
   client_version=R5
   ```

Set client_version under [server] to R5, R2, or R3 to choose the 0.3.7 version reported to the server. The default is R5: it reports `0.3.7-R5`, handles several client check types, and writes the challenge after the version string as the R5 client does. R2 and R3 change only the version string, and compatibility with individual servers may vary.

Server text normally follows the existing automatic encoding choice. If a server uses a different encoding, set `text_code_page` under `[server]` in `samp-de.ini` (for example `874` for Thai, `1251` for Cyrillic, or `65001` for UTF-8); `0` keeps automatic detection. Text can only be rendered when the selected font contains the required glyphs.


</details>

## What is done

**Fork changes:**

> CEC compatibility for affected Thai servers is incomplete and still needs further work and testing.

- Thai and other server text encodings can be selected with `text_code_page` in `samp-de.ini`.
- Server audio streams and sounds receive improved handling; chat can be opened while a dialog is visible.
- Player sync, name and colour updates, vehicle-entry cancellation, and join/quit computer icons include compatibility fixes.
- R2, R3 and R5 version strings can be selected. This does not guarantee full R5 compatibility; server testing is still needed.
- Material text and layered object signs include rendering fixes; display differences may remain and need in-game testing.

Ticked: works. Not ticked: not done yet. The names are the SA-MP scripting functions a server uses.


A SA-MP 0.3.7 server can send 133 different instructions to the games of its players. This client follows 129 of them.

| Part | What works |
| --- | --- |
| **Servers** | SA-MP 0.3.7 and open.mp, passwords, RCON, reconnect. The client says it is 0.3.7-R2, or R1, R3, R4, R5 for a server that asks for one |
| **Players** | All skins with this game's own models, animations, special actions, attached objects, name tags, chat bubbles, fighting styles, weapon skills |
| **Shooting** | Damage, bullets and lag compensation in both directions, free aim, shooting out of a vehicle as a passenger |
| **Vehicles** | Engine, lights, doors, windows, alarm, siren, damage, all 256 colours, paintjobs, tuning, number plates, trailers, moving parts, bicycles, helicopters and planes |
| **World** | Objects with textures and texts, SA-MP's own models, removed buildings, server interiors, actors, pickups, checkpoints, 3D texts, gang zones, map icons, explosions, weather, time, gravity |
| **Camera** | SA-MP's camera on foot and in vehicles, spectating, camera moves, cameras on objects |
| **Screen** | Chat, dialogs, text draws, menus, big messages, score board, kill list, radar and map, the editor of objects and accessories |
| **Sound** | `PlayerPlaySound` with its ambient tracks and recorded voices, music files and radio stations |
| **Client** | Setup, server browser, automatic updates, texts in 21 languages, screenshots, crash reports |

**Not there yet:** trains, changes made in mod shops, stunt bonuses, the crime reports of the police radio, and shop names.

### The whole list

**121 of 128 points are done.** Click a part to open it. The names in it are the functions of a server's script; a point without a tick
is not done yet.

<details>
<summary><b>Connection</b> (8 of 9)</summary>

- [x] Joins SA-MP 0.3.7 and open.mp servers as client 0.3.7-R2, or as R1, R3, R4 or R5
- [x] Server password; wrong password, banned, full and lost connection messages
- [x] Reconnects like SA-MP when the connection is lost
- [x] RCON: `/rcon login`, `/rcon <command>`
- [x] Texts of servers in the letters of your Windows, as in SA-MP, and Russian on every Windows; `text_code_page` in `samp-de.ini` names another alphabet
- [x] Network statistics (F5): ping, losses and FPS with the curve of the last minute
- [x] Debug log of the network and the game (`samp-de.debug.log`)
- [x] Server browser with favourites and the internet list: the open.mp launcher
- [ ] `SendClientCheck` (partial; additional check types need in-game testing)

</details>

<details>
<summary><b>Sync</b> (18 of 18)</summary>

- [x] On foot, with jumps, falls, climbing, swimming and jetpacks
- [x] Driver
- [x] Passenger
- [x] Spectator
- [x] Weapons, money and drunk level
- [x] Player markers
- [x] Scores and pings
- [x] Paused sign when the game is in its menu or in the background
- [x] Damage given and taken: `OnPlayerGiveDamage`, `OnPlayerTakeDamage`
- [x] Aim: where the camera looks and the weapon aims (`GetPlayerCameraPos`, `GetPlayerCameraFrontVector`, ...)
- [x] Bullets: `OnPlayerWeaponShot` and lag compensation shooting
- [x] Shots of passengers out of their vehicle
- [x] Fist fights with the moves of the fighting styles
- [x] Unoccupied vehicles
- [x] Trailers
- [x] Players who stand on moving vehicles and objects (`GetPlayerSurfingVehicleID`, `GetPlayerSurfingObjectID`)
- [x] Guns, rockets, water cannons and nitro of vehicles that others drive
- [x] Parachutes, also the open ones of others

</details>

<details>
<summary><b>Players</b> (23 of 25)</summary>

- [x] Players appear and disappear with streaming, with names, colours, scores and pings
- [x] `SetPlayerSkin`, the characters of the story and SA-MP's own skins included, with this game's own models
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
- [x] `PlayerPlaySound` with its long ambient tracks, recorded voices and the sound that stops them
- [x] `PlayAudioStreamForPlayer`, `StopAudioStreamForPlayer`: files and radio stations (MP3, OGG, WAV), playlists
- [x] Deaths (`OnPlayerDeath`)
- [x] Walk styles per skin like SA-MP
- [x] `SetPlayerTeam`: teammates cannot hurt each other
- [x] `EnablePlayerCameraTarget` (`GetPlayerCameraTargetPlayer` and the like)
- [ ] `SetPlayerShopName`
- [ ] `PlayCrimeReportForPlayer`

</details>

<details>
<summary><b>Vehicles</b> (14 of 16)</summary>

- [x] Vehicles appear and disappear with streaming, with all 256 colours, paintjobs, tuning parts and sirens
- [x] `SetVehicleParamsEx`: engine, lights, alarm, doors, bonnet, boot, objective
- [x] `SetVehicleParamsCarDoors`, `SetVehicleParamsCarWindows`
- [x] `SetVehicleParamsForPlayer`
- [x] `SetVehicleHealth`, `RepairVehicle`, `UpdateVehicleDamageStatus`
- [x] `SetVehiclePos`, `SetVehicleZAngle`, `SetVehicleVelocity`, `SetVehicleAngularVelocity`, `LinkVehicleToInterior`
- [x] `AddVehicleComponent`, `RemoveVehicleComponent`, `ChangeVehiclePaintjob`, `ChangeVehicleColor`
- [x] `PutPlayerInVehicle`, `RemovePlayerFromVehicle`
- [x] `AttachTrailerToVehicle`, `DetachTrailerFromVehicle`
- [x] Getting in and out, vehicle death, damage reports (`OnVehicleDamageStatusUpdate`)
- [x] `DisableRemoteVehicleCollisions`
- [x] `SetVehicleNumberPlate`: in the letters of this game, any others in ones made to match
- [x] Parts moved by their driver: Hydra nozzles, ramps, forks, beds, blades, tow hooks, hydraulics
- [x] Helicopters and planes as their pilots fly them; a helicopter has the keys of this game or San Andreas's, and the mouse steers planes or does not (F3)
- [ ] Changes made in mod shops (`OnVehicleMod`, `OnVehiclePaintjob`, `OnVehicleRespray`)
- [ ] Trains

</details>

<details>
<summary><b>Objects and the world</b> (20 of 20)</summary>

- [x] `CreateObject`, `CreatePlayerObject`, `DestroyObject`
- [x] `MoveObject`, `StopObject`, `SetObjectPos`, `SetObjectRot`
- [x] `AttachObjectToVehicle`, `AttachObjectToObject`
- [x] `SetObjectMaterial`, `SetObjectMaterialText`
- [x] SA-MP's own object models (18631 and up), snow, water and lights that move included
- [x] `RemoveBuildingForPlayer`
- [x] `CreatePickup`, `AddStaticPickup`
- [x] `SetPlayerCheckpoint`, `SetPlayerRaceCheckpoint` and disabling them
- [x] `SetPlayerMapIcon`, `RemovePlayerMapIcon`
- [x] `Create3DTextLabel`, `CreatePlayer3DTextLabel`, attached to players and vehicles
- [x] `CreateActor` with animations, position, angle and health; they wait for their floor, and nobody pushes them away
- [x] `OnPlayerGiveDamageActor`
- [x] `CreateExplosion`
- [x] `SetWeather`, `SetWorldTime`, `SetGravity`
- [x] Building entrances, `DisableInteriorEnterExits`
- [x] Gang zones: `GangZoneShowForPlayer`, `GangZoneFlashForPlayer` and the rest, on the radar and the map
- [x] Menus: `CreateMenu`, `ShowMenuForPlayer`, `OnPlayerSelectedMenuRow`
- [x] `EditObject`, `EditPlayerObject`, `SelectObject`, `EditAttachedObject`, `CancelEdit`
- [x] `SetObjectNoCameraCol`
- [x] The pickups taken from a vehicle: bribes and those of type 14

</details>

<details>
<summary><b>Camera</b> (5 of 5)</summary>

- [x] `SetPlayerCameraPos`, `SetPlayerCameraLookAt`, `SetCameraBehindPlayer`
- [x] `InterpolateCameraPos`, `InterpolateCameraLookAt`
- [x] `TogglePlayerWidescreen` (open.mp)
- [x] The camera behind the player as in the original game: turns behind on its own, with inertia
- [x] `AttachCameraToObject`, `AttachCameraToPlayerObject`

</details>

<details>
<summary><b>Interface</b> (12 of 12)</summary>

- [x] Chat: SA-MP's layout, `{RRGGBB}` colours, timestamps, page and font size, input history, scroll bar and wheel; on top of it a click copies a line or a name, and commands typed in the Russian layout work (`.ьь` is `/mm`)
- [x] `ShowPlayerDialog`: message box, input, list, password, tab list, tab list with headers
- [x] Text draws and player text draws: all fonts, boxes, sprites that stay sharp at any size, previews of this game's own models
- [x] `SelectTextDraw`, `OnPlayerClickTextDraw`, `OnPlayerClickPlayerTextDraw`
- [x] `GameTextForPlayer`, with the names of your own keys in it
- [x] Kill list on the screen (`SendDeathMessage`) with the game's own weapon pictures
- [x] Score board (Tab) with search and `OnPlayerClickPlayer`
- [x] Name tags with health and armour bars
- [x] Players and vehicles on the radar and the map
- [x] Loading screen, menus for the keys, commands and settings; all texts in 21 languages, any other from a text file in `samp-de-lang`
- [x] Screenshots (F8), and the photographs of the camera in San Andreas's own `Gallery` folder
- [x] `OnPlayerClickMap`; the radar and the map also show the way along the roads to the mark or to the server's checkpoint

</details>

<details>
<summary><b>Server settings</b> (7 of 9)</summary>

- [x] `ShowNameTags`, `SetNameTagDrawDistance`, `DisableNameTagLOS`
- [x] `ShowPlayerMarkers`
- [x] `ManualVehicleEngineAndLights`
- [x] `UsePlayerPedAnims`
- [x] `DisableInteriorEnterExits`
- [x] `EnableZoneNames`
- [x] `EnableVehicleFriendlyFire`
- [ ] `EnableStuntBonusForAll`, `EnableStuntBonusForPlayer`
- [ ] `SetDeathDropAmount`

</details>

<details>
<summary><b>Keys and client commands</b> (8 of 8)</summary>

- [x] T and F6 (chat), Tab (score board), F5 (network), F7 (chat display), F8 (screenshot)
- [x] SA's second keys: Enter, the arrows, right Ctrl, Num 0, Q, E, Caps Lock and the others
- [x] Lists of the server open at the row chosen last (a switch in F3)
- [x] `/q`, `/quit`, `/save`, `/rs`, `/fpslimit`, `/pagesize`, `/fontsize`, `/timestamp`
- [x] `/dl`, `/mem`, `/interior`, `/nametagstatus`, `/rcon`
- [x] F4 (class selection after the next death)
- [x] F9 (kill list on and off)
- [x] `/headmove`, `/audiomsg`, `/ctd`

</details>

<details>
<summary><b>The game</b> (6 of 6)</summary>

- [x] The story is off: no random people, traffic, trains or planes, no police chases, no mission leftovers
- [x] Straight into the server: the intro and the menus are skipped
- [x] Room for what servers put into the world (bigger pools than the story needs)
- [x] Sharper walls and roads: up to 4000 MB for textures instead of 1000, where the graphics card has them
- [x] SA-MP's classic look where the original game is installed (`original_game` in `samp-de.ini`)
- [x] Setup, automatic updates, crash reports

</details>

## Keys and commands

| Key | What it does |
| --- | --- |
| T | Write in the chat; the wheel turns the lines, a click copies a line or a name |
| F6 | Open and close the chat line, what you typed stays |
| Tab | Score board |
| F1 | Help |
| F2 | The client's commands |
| F3 | Client settings |
| F4 | Choose your character again after the next death |
| F5 (hold) | Network statistics |
| F7 | Chat: dimmer or hidden |
| F8 | Screenshot to `Documents\GTA San Andreas User Files\SAMP\screens`; the camera's photographs go to `Gallery` beside `SAMP` |
| F9 | Kill list |
| Enter, arrows, right Ctrl, Num 0, Q, E, left Alt … | SA's second keys, beside the game's own: Enter gets in and out, the arrows walk, right Ctrl jumps, Num 0 fires, Q and E change the weapon. A key you have given to something else in the game's settings stays with that |
| G | Get in as a passenger |
| H as a passenger | Lean out of the window and shoot, H again to sit back |
| ←, →, ↑, ↓ at the wheel | Steer, tip the car in the air and lean on a bike, as in SA |
| Mouse wheel | The next weapon and the one before, in SA's order; the game's key settings turn it round |
| Num 8, 2, 4, 6 in a vehicle | Move its ramp, forks, hook or nozzles, tilt it with hydraulics, as in SA |
| ↑, ↓ or Num 8, 2 in a helicopter | Nose down and up, as W and S; the mouse buttons go up and down. F3 → *Helicopter keys* brings San Andreas's: W, S up and down, Q, E turn, A, D roll, the arrows tip |
| The mouse in a plane | Steers it while the game's key for that is held. F3 → *Mouse steers planes* switches that off |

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
| `/audiomsg` | Messages about the music of the server |
| `/ctd` | What the camera looks at |
| `/headmove` | Heads of players turn to where they look |

## FAQ

**Which servers can I join?** Any SA-MP 0.3.7 or open.mp server. The client reports itself as 0.3.7-R2. If a server
asks for another release, choose *Definitive Edition R5* (or R1, R3, R4) as the SA-MP version for it in the launcher, or
write `client_version=R5` under `[server]` in `samp-de.ini`.

**Why only the Steam version?** The client works with the game's own code, which differs from build to build; it is
made and checked for the current Steam release. A pirated copy is another, changed build: it is not supported.

**The story starts instead of the server.** Join from the open.mp launcher with *Definitive Edition* as the SA-MP version:
started from Steam, the game is the plain game. If it still happens, open an issue with `samp-de.log` from the game's
`Gameface\Binaries\Win64` folder.

**Windows says "Windows protected your PC".** The setup is not code-signed yet: *More info → Run anyway*.

**My antivirus removes `version.dll`.** The client loads the way many game mods do, as a `version.dll` next to the
game, and some antiviruses flag that. All of its source is here; allow the game's folder, or build it yourself.

**Do I need the original GTA San Andreas (2004)?** No. SA-MP's own objects come from the files the open.mp launcher
keeps. If the original is installed, set its folder as `original_game` in `samp-de.ini` and the client uses its pictures
for text draws the Definitive Edition does not have.

**The picture flickers, or things flash up in the wrong place.** Direct3D 12 is experimental here: take `-dx12` out of the game's
launch options in Steam, and the game draws with Direct3D 11.

**A game update came out.** It can move the addresses the client uses; then a new build follows, and the launcher
installs it by itself.

**A server kicks me.** Open an issue with what you did, the kick message and `samp-de.debug.log` from the game folder
(take passwords and anything private out first).

**How do I go back to the normal game?** Start it from Steam: without the launcher it is the normal game. To remove
the client: *Settings → Apps → samp-de*, or delete `version.dll`.

## Building

### The client

You need Windows and Visual Studio 2022 or newer with *Desktop development with C++* (it brings CMake and Ninja).

```bat
git clone --recursive https://github.com/PainFrenemy2/samp-definitive-edition.git
cd samp-definitive-edition
build.bat
```

The result is `build\client\version.dll` with its `version.pdb`. By hand, from an *x64 Native Tools Command Prompt*:

```bat
cmake -S . -B build\client -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build\client
```

### The launcher

`launcher/` is a Tauri 1 app. You need Node.js 18 or newer with Yarn (Corepack), and Rust `nightly-2024-01-01` with
the `i686-pc-windows-msvc` target, as the open.mp launcher's own builds use:

```bat
cd launcher
yarn install
yarn release
```

The setup comes out as `launcher\src-tauri\target\i686-pc-windows-msvc\release\bundle\nsis\omp-launcher_<version>_x86-setup.exe`.
Every release also carries `latest.json` (`installer\latest.ps1` writes it), which the launcher reads to update the client and
itself.

### The setup

With NSIS 3: `powershell -File installer\build.ps1 -Launcher <the launcher's setup>` makes
`build\installer\samp-de-<version>-setup.exe`.

| Folder | What is there |
| --- | --- |
| `client/src/net` | The network: a RakNet-compatible transport and the SA-MP session (join, RPCs, sync) |
| `client/src/game` | The game side: players, vehicles, objects, pickups and the world |
| `client/src/ui` | Chat, dialogs, text draws, score board and name tags, drawn with Dear ImGui |
| `client/src/sound` | The music of the servers: files and radio stations of the net |
| `client/res` | What is built into the client: the logos of the loading screen, the license texts, the world script |
| `client/scm` | The generator of the script SA-MP's world runs on (`build_scm.py client/res/world_main.bin`) |
| `launcher` | The open.mp launcher with the Definitive Edition in it (its own license: MPL 2.0, open.mp's branding kept) |
| `installer` | The setup (NSIS): finds and checks the game, installs and checks the client, keeps another mod's `version.dll` |
| `third_party` | MinHook (BSD 2-Clause), Dear ImGui (MIT), FreeType (FreeType License), stb_image (MIT), libogg and libvorbis (BSD 3-Clause), minimp3 (CC0) |
| `docs` | The install guide and the pictures |

## License

**The client, the setup and the rest of this project** are under the
[SA-MP: Definitive Edition License](LICENSE): source-available and non-commercial. In short (the license itself is
what counts):

- Free to use, study, change and share, **for non-commercial purposes only**: no selling, no paid access, no paid or
  ad-gated downloads, no use in paid products.
- Every copy and every modified version keeps the license, the credits and the **null/code logo** on the loading
  screen, unchanged and as visible as here.
- A modified version says it is modified, credits *SA-MP: Definitive Edition by PainFrenemy (null/code)* with a link
  to this repository, and is shared under the same license, with its complete source code.
- Anything else, commercial use included, needs written permission: open an issue.

**The launcher** in `launcher/` is the open.mp launcher, modified. It stays under its own license,
[MPL 2.0 with open.mp's trademark supplement](launcher/LICENSE), and keeps open.mp's name, icons and branding
unchanged, as that license requires; its source is the folder `launcher/`.

Code and logos of others keep their licenses: see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Credits

- Made by **PainFrenemy · null/code** ([YouTube](https://www.youtube.com/@null-code)).
- The [open.mp](https://open.mp) team, for the launcher.
- The SA-MP team, whose client and protocol this one follows.
- [FreeType](https://freetype.org), [Dear ImGui](https://github.com/ocornut/imgui),
  [MinHook](https://github.com/TsudaKageyu/minhook), [stb](https://github.com/nothings/stb),
  [libogg, libvorbis](https://xiph.org/vorbis/) and [minimp3](https://github.com/lieff/minimp3).

## Disclaimer

A fan project. Not affiliated with or endorsed by Rockstar Games, Take-Two Interactive, the SA-MP team or open.mp.
"Grand Theft Auto", "San Andreas" and the logo of the game belong to Take-Two Interactive; they are shown to say which
game this client is for, and are not under this project's license.
You need your own copy of the game from Steam; no game files are in this repository or in its releases.
