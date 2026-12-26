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
  <img src="https://img.shields.io/badge/SA--MP-0.3.7--R2-a9c4e4" alt="SA-MP 0.3.7-R2">
  <img src="https://img.shields.io/badge/open.mp-compatible-2f5a26" alt="open.mp compatible">
  <img src="https://img.shields.io/badge/game-Steam%20only-1b2838" alt="Steam only">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-non--commercial-c0392b" alt="License: non-commercial"></a>
  <a href="https://www.youtube.com/@null-code"><img src="https://img.shields.io/badge/YouTube-null%20code-ff0000?logo=youtube&logoColor=white" alt="YouTube: null code"></a>
</p>

<p align="center">
  <a href="#requirements">Requirements</a> ·
  <a href="#install">Install</a> ·
  <a href="#features">Features</a> ·
  <a href="#keys-and-commands">Keys and commands</a> ·
  <a href="#faq">FAQ</a> ·
  <a href="#building">Building</a> ·
  <a href="#license">License</a> ·
  <a href="README.ru.md">Русский</a>
</p>

---

**SA-MP: Definitive Edition** (SA-MP DE) is a SA-MP client for the Definitive Edition of GTA San Andreas. It speaks
the SA-MP 0.3.7 protocol, so it plays on the servers that already exist, and it aims to behave exactly like the
original SA-MP client: the same chat, dialogs, text draws, sync and rules, with the art of the Definitive Edition.

The client is one file, `version.dll`, next to the game; the game itself is not changed. Servers are joined from the
[open.mp launcher](launcher/), as SA-MP's were from its server browser; started by itself, the game stays the plain
game with its story.

<p align="center">
  <a href="https://www.youtube.com/watch?v=RdYp5cEgyu8"><img src="docs/screens/city.jpg" alt="A car in Commerce, Los Santos, on a server: watch the video" width="100%"></a>
  <br><a href="https://www.youtube.com/watch?v=RdYp5cEgyu8"><b>▶ Watch it on YouTube</b></a> · channel <a href="https://www.youtube.com/@null-code">null code</a>
</p>

<p align="center">
  <img src="docs/screens/hall.jpg" alt="A city hall a server has built from objects" width="49%">
  <img src="docs/screens/quarry.jpg" alt="Players aiming at each other in the quarry" width="49%">
  <img src="docs/screens/dialog.jpg" alt="A server's dialog" width="49%">
  <img src="docs/screens/faces.jpg" alt="Two players with things a server has attached to them" width="49%">
</p>

> [!NOTE]
> Work in progress. [Features](#features) shows what is done and what is not yet.

## Requirements

- **GTA San Andreas: The Definitive Edition, bought on [Steam](https://store.steampowered.com/app/1547000/)** and up
  to date. The client is made for the Steam release only: it checks the game it is in. **Pirated copies are not
  supported and do not work**, and there is no help for them. Copies from other stores are not tested.
- Windows 10 or 11, 64-bit.
- An internet connection (servers, and the launcher's updates).

## Install

**Step by step, into a game with mods, and what to do when something does not work:
[the install guide](docs/INSTALL.md).** In short:

1. **Get the game.** Install the Definitive Edition from Steam. Start it once from Steam, sign in to the Rockstar
   Games Launcher it opens, and quit the game.
2. **Download** `samp-de-<version>-setup.exe` from the
   [latest release](https://github.com/PainFrenemy2/samp-definitive-edition/releases/latest).
3. **Run the setup.** If Windows shows *"Windows protected your PC"*, choose *More info → Run anyway*: the setup is not
   code-signed yet. The setup finds the game by itself, checks that it is the Steam release, puts the client next to
   `SanAndreas.exe` and installs the open.mp launcher with the Definitive Edition in it.
4. **Open the open.mp launcher**, pick a server and press it. In the join window choose
   **SA-MP Version → Definitive Edition**, type your nickname and join. To play every server this way, choose
   *Settings → Default game → GTA: San Andreas - The Definitive Edition*.
5. **The game starts through Steam and connects** to the server. The first time, the client makes SA-MP's world (its
   script instead of the story, empty streets) from your own game's files; it takes a moment.

To play the story, start the game from Steam as usual: without the launcher it is the plain game.

**A game with mods?** Graphics mods in `~mods` can stay. If you have an ASI loader called `version.dll`, rename it to
`winmm.dll` before you run the setup: the client needs that name ([more about modpacks](docs/INSTALL.md#into-a-game-with-mods-a-modpack)).

**Updates are automatic.** The launcher installs a new client when one comes out (at its start, and again before
you join), and updates itself the same way.

**Language.** The client speaks the language your game is in: English, Russian or Ukrainian so far, English for all
others. F3 → *Language* chooses another one. All of its texts lie in the folder `samp-de-lang` next to `SanAndreas.exe`,
one text file for each language: change them as you like, or add your own language
([how to translate](CONTRIBUTING.md#translating)).

**To remove it:** *Settings → Apps → samp-de* removes the client (a `version.dll` of another mod that the setup
found in its place comes back); the open.mp launcher is removed on its own the same way.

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

**Fork changes:**

> CEC compatibility for affected Thai servers is incomplete and still needs further work and testing.

- Thai and other server text encodings can be selected with `text_code_page` in `samp-de.ini`.
- Server audio streams and sounds receive improved handling; chat can be opened while a dialog is visible.
- Player sync, name and colour updates, vehicle-entry cancellation, and join/quit computer icons include compatibility fixes.
- R2, R3 and R5 version strings can be selected. This does not guarantee full R5 compatibility; server testing is still needed.
- Material text and layered object signs include rendering fixes; display differences may remain and need in-game testing.

Ticked: works. Not ticked: not done yet. The names are the SA-MP scripting functions a server uses.

| Part | Done |
| --- | --- |
| Connection | `██████████` 7 / 7 |
| Sync | `██████████` 13 / 13 |
| Players | `████████░░` 21 / 25 |
| Vehicles | `████████░░` 10 / 12 |
| Objects and the world | `████████░░` 16 / 20 |
| Camera | `████████░░` 4 / 5 |
| Interface | `█████████░` 11 / 12 |
| Server settings | `█████░░░░░` 5 / 10 |
| Keys and client commands | `███████░░░` 4 / 6 |
| The game | `███████░░░` 5 / 7 |
| **All** | **96 / 117** |

<details>
<summary><b>Connection</b> (7 of 7)</summary>

- [x] Joins SA-MP 0.3.7 and open.mp servers as client 0.3.7-R2
- [x] Server password; wrong password, banned, full and lost connection messages
- [x] Reconnects like SA-MP when the connection is lost
- [x] RCON: `/rcon login`, `/rcon <command>`
- [x] Network statistics (F5): ping, losses and FPS with the curve of the last minute
- [x] Debug log of the network and the game (`samp-de.debug.log`)
- [x] Server browser with favourites and the internet list: the open.mp launcher

</details>

<details>
<summary><b>Sync</b> (14 of 14)</summary>

- [x] On foot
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
- [x] Unoccupied vehicles
- [x] Trailers
- [x] Players who stand on moving vehicles and objects (`GetPlayerSurfingVehicleID`, `GetPlayerSurfingObjectID`)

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
- [x] `PlayerPlaySound`
- [x] Deaths (`OnPlayerDeath`)
- [x] Walk styles per skin like SA-MP
- [x] `SetPlayerTeam`: teammates cannot hurt each other
- [x] `PlayAudioStreamForPlayer`, `StopAudioStreamForPlayer`: files and radio stations (MP3, OGG, WAV)
- [x] `EnablePlayerCameraTarget` (`GetPlayerCameraTargetPlayer` and the like)
- [ ] `SetPlayerShopName`
- [ ] `PlayCrimeReportForPlayer`

</details>

<details>
<summary><b>Vehicles</b> (12 of 13)</summary>

- [x] Vehicles appear and disappear with streaming, with colours, paintjobs, tuning parts and sirens
- [x] `SetVehicleParamsEx`: engine, lights, alarm, doors, bonnet, boot, objective
- [x] `SetVehicleParamsForPlayer`
- [x] `SetVehicleHealth`, `RepairVehicle`, `UpdateVehicleDamageStatus`
- [x] `SetVehiclePos`, `SetVehicleZAngle`, `SetVehicleVelocity`, `LinkVehicleToInterior`
- [x] `AddVehicleComponent`, `RemoveVehicleComponent`, `ChangeVehiclePaintjob`, `ChangeVehicleColor`
- [x] `PutPlayerInVehicle`, `RemovePlayerFromVehicle`
- [x] `AttachTrailerToVehicle`, `DetachTrailerFromVehicle`
- [x] Getting in and out, vehicle death, damage reports (`OnVehicleDamageStatusUpdate`)
- [x] `DisableRemoteVehicleCollisions`
- [x] `SetVehicleNumberPlate`: in the letters of this game, any others in ones made to match
- [x] Parts moved by their driver: Hydra nozzles, ramps, forks, beds, blades, tow hooks, hydraulics
- [ ] Changes made in mod shops (`OnVehicleMod`, `OnVehiclePaintjob`, `OnVehicleRespray`)

</details>

<details>
<summary><b>Objects and the world</b> (19 of 20)</summary>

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
- [x] `CreateActor` with animations, position, angle and health; they wait for their floor, and nobody pushes them away
- [x] `OnPlayerGiveDamageActor`
- [x] `CreateExplosion`
- [x] `SetWeather`, `SetWorldTime`, `SetGravity`
- [x] Building entrances, `DisableInteriorEnterExits`
- [x] Gang zones: `GangZoneShowForPlayer`, `GangZoneFlashForPlayer` and the rest, on the radar and the map
- [x] Menus: `CreateMenu`, `ShowMenuForPlayer`, `OnPlayerSelectedMenuRow`
- [x] `EditObject`, `EditPlayerObject`, `SelectObject`, `EditAttachedObject`, `CancelEdit`
- [x] `SetObjectNoCameraCol`
- [ ] Bribe and other pickups picked up from a vehicle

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
- [x] Text draws and player text draws: all fonts, boxes, sprites, previews of models (with this game's own models)
- [x] `SelectTextDraw`, `OnPlayerClickTextDraw`, `OnPlayerClickPlayerTextDraw`
- [x] `GameTextForPlayer`
- [x] Kill list on the screen (`SendDeathMessage`)
- [x] Score board (Tab) with search and `OnPlayerClickPlayer`
- [x] Name tags with health and armour bars
- [x] Players and vehicles on the radar and the map
- [x] Loading screen, menus for the keys, commands and settings; all texts in English, Russian and Ukrainian, any other language from a text file in `samp-de-lang`
- [x] Screenshots (F8)
- [x] `OnPlayerClickMap`; the radar and the map also show the way along the roads to the mark or to the server's checkpoint

</details>

<details>
<summary><b>Server settings</b> (7 of 10)</summary>

- [x] `ShowNameTags`, `SetNameTagDrawDistance`, `DisableNameTagLOS`
- [x] `ShowPlayerMarkers`
- [x] `ManualVehicleEngineAndLights`
- [x] `UsePlayerPedAnims`
- [x] `DisableInteriorEnterExits`
- [x] `EnableZoneNames`
- [ ] `AllowInteriorWeapons`
- [x] `EnableVehicleFriendlyFire`
- [ ] `EnableStuntBonusForAll`, `EnableStuntBonusForPlayer`
- [ ] `SetDeathDropAmount`

</details>

<details>
<summary><b>Keys and client commands</b> (6 of 6)</summary>

- [x] T and F6 (chat), Tab (score board), F5 (network), F7 (chat display), F8 (screenshot)
- [x] `/q`, `/quit`, `/save`, `/rs`, `/fpslimit`, `/pagesize`, `/fontsize`, `/timestamp`
- [x] `/dl`, `/mem`, `/interior`, `/nametagstatus`, `/rcon`
- [x] F4 (class selection after the next death)
- [x] F9 (kill list on and off)
- [x] `/headmove`, `/audiomsg`, `/ctd`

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
| T | Write in the chat; the wheel turns the lines, a click copies a line or a name |
| F6 | Open and close the chat line, what you typed stays |
| Tab | Score board |
| F1 | Help |
| F2 | The client's commands |
| F3 | Client settings |
| F4 | Choose your character again after the next death |
| F5 | Network statistics |
| F7 | Chat: dimmer or hidden |
| F8 | Screenshot to `Documents\GTA San Andreas User Files\SAMP\screens` |
| F9 | Kill list |
| G | Get in as a passenger |
| H as a passenger | Lean out of the window and shoot, H again to sit back |
| Num 8, 2, 4, 6 in a vehicle | Move its ramp, forks, hook or nozzles, tilt it with hydraulics, as in SA |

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

**Which servers can I join?** Any SA-MP 0.3.7 or open.mp server. The client reports itself as 0.3.7-R2.

**Why only the Steam version?** The client works with the game's own code, which differs from build to build; it is
made and checked for the current Steam release. A pirated copy is another, changed build: it is not supported.

**The story starts instead of the server.** Join from the open.mp launcher with *Definitive Edition* chosen: started
from Steam, the game is the plain game. If it still happens, open an issue with `samp-de.log` from the game's
`Gameface\Binaries\Win64` folder.

**Windows says "Windows protected your PC".** The setup is not code-signed yet: *More info → Run anyway*.

**My antivirus removes `version.dll`.** The client loads the way many game mods do, as a `version.dll` next to the
game, and some antiviruses flag that. All of its source is here; allow the game's folder, or build it yourself.

**Do I need the original GTA San Andreas (2004)?** No. SA-MP's own objects come from the files the open.mp launcher
keeps. If the original is installed, set its folder as `original_game` in `samp-de.ini` and the client uses its pictures
for text draws the Definitive Edition does not have.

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
| `docs` | The logo and the screenshots |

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
