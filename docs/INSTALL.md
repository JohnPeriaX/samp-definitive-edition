# Installing SA-MP: Definitive Edition, step by step

[Back to the project](../README.md)

- [What you need](#what-you-need)
- [The usual way: the setup](#the-usual-way-the-setup)
- [First time on a server](#first-time-on-a-server)
- [Into a game with mods (a modpack)](#into-a-game-with-mods-a-modpack)
- [By hand, without the setup](#by-hand-without-the-setup)
- [Is it installed right?](#is-it-installed-right)
- [When something does not work](#when-something-does-not-work)
- [Updating and removing](#updating-and-removing)

## What you need

- **GTA San Andreas: The Definitive Edition from [Steam](https://store.steampowered.com/app/1547000/)**, updated to its
  newest version. The *original* San Andreas of 2004 is another game: the client does not work in it. Pirated copies do
  not work.
- Windows 10 or 11, 64-bit.
- An internet connection.

## The usual way: the setup

1. **Install the game in Steam and start it once.** Steam opens the Rockstar Games Launcher: sign in there, wait for the
   main menu of the game, then quit the game. Without this first start the game cannot be started for a server.
2. **Download the setup.** Open the [latest release](https://github.com/PainFrenemy2/samp-definitive-edition/releases/latest),
   go down to **Assets** and take `samp-de-<version>-setup.exe`. That one file is all you need: it has the client and the
   launcher in it.
3. **Run it.** The game must be closed. If Windows says *"Windows protected your PC"*, press *More info → Run anyway*:
   the setup is not code-signed yet.
4. **Leave both parts ticked:** *samp-de client* and *open.mp launcher*. Press *Next*.
5. **Check the folder of the game.** The setup finds a Steam copy by itself. If the field shows a wrong place, choose the
   folder that has the folder `Gameface` in it.
   How to find it: *Steam → Library → right click on the game → Manage → Browse local files*. It usually is
   `C:\Program Files (x86)\Steam\steamapps\common\GTA San Andreas - The Definitive Edition`.
6. **Press *Install*** and wait for *"The client is written and checked"* in the list. The setup puts one file,
   `version.dll`, next to `SanAndreas.exe`. The files of the game stay as they are.
7. **Leave *Start the open.mp launcher* ticked** and press *Finish*.

<p align="center">
  <img src="install/setup-parts.png" alt="The setup: both parts are ticked" width="49%">
  <img src="install/setup-folder.png" alt="The setup: the folder of the game" width="49%">
</p>

## First time on a server

**Choose the game.** You do this once:

1. Open the settings of the open.mp launcher with the **gear**.
2. Under *General* choose **GTA: San Andreas - The Definitive Edition** as the default game.
3. The folder of the game stands below. If the field is empty, press **Find automatically**, or choose the folder with
   *Browse*. Then close the settings.

<p align="center">
  <img src="install/launcher-game.png" alt="The settings of the launcher with the Definitive Edition chosen" width="88%">
</p>

**Join a server:**

1. Find it in the *Internet* list, or add its address with the green **+**: it is then among your *Favorites*.
2. **Double-click** the server.
3. Type your **nickname**, for example `Carl_Johnson`.
4. **SA-MP Version** has to say **Definitive Edition**.
5. Press **Connect**.

<p align="center">
  <img src="install/launcher-join.png" alt="The window for joining a server" width="88%">
</p>

The game starts through Steam and joins the server by itself. The first time it takes longer: the client makes SA-MP's
world (no story, empty streets) out of the files of your own game.

**A server lets only another release of SA-MP in?** The client says it is 0.3.7-R2. For such a server choose
*Definitive Edition R5* (or R1, R3, R4) as the SA-MP version: the list goes on when you turn the mouse wheel, and the
launcher keeps the choice for this server.

<p align="center">
  <img src="install/launcher-version.png" alt="The list of SA-MP versions with Definitive Edition R1, R3, R4 and R5" width="40%">
</p>

**The story is still there:** start the game from Steam as always. The client is only active when the launcher started
the game for a server.

## Into a game with mods (a modpack)

The client lives beside mods, as long as the game is the newest Steam version and you keep to this:

```
GTA San Andreas - The Definitive Edition
└─ Gameface
   ├─ Binaries
   │  └─ Win64
   │     ├─ SanAndreas.exe
   │     ├─ version.dll          ← the client
   │     ├─ winmm.dll            ← the ASI loader of your mods, renamed (only if you have one)
   │     └─ *.asi                ← your mods
   └─ Content
      └─ Paks
         └─ ~mods
            ├─ *.pak             ← your mods: graphics, models, textures
            └─ zzz_sampde_world_P.pak   ← made by the client, leave it here
```

1. **Mods of graphics, models and textures (`.pak` in `~mods`)** can stay. The game loads them itself, and the client does
   not touch them.
2. **ASI mods.** Their loader (Ultimate ASI Loader) is often a `version.dll` too, and two files cannot have one name.
   **Rename the loader to `winmm.dll` before you run the setup.** The loader works under that name as well, and the game
   loads it the same way.
   If you ran the setup first, nothing is lost: it kept the other file as `version.dll.before-samp-de`. Rename that one
   to `winmm.dll`.
3. **Mods that change the script or the streets** (CLEO scripts, missions, trainers, more traffic, changed saves) do not
   go together with a server: there the server decides what happens in the world, and many servers forbid such mods. Take
   them out if the game crashes or a server kicks you.
4. **Never put in a `SanAndreas.exe` from a modpack.** The client works with the code of the Steam version, and the setup
   warns you when the file is another one. *Steam → right click → Properties → Installed files → Verify integrity* brings
   the right one back (mods in `~mods` stay).
5. **Not every mod was tried with the client.** Does the game crash only with mods? Move `~mods` and the `.asi` files to
   another folder and join a server. If that works, put them back one at a time until you find the one.

**You make a modpack yourself?** Do not put the client into it, it would soon be an old one: name your ASI loader
`winmm.dll`, link to this page and let people run the setup. The [license](../LICENSE) says what else counts.

## By hand, without the setup

1. Download `version.dll` from the [latest release](https://github.com/PainFrenemy2/samp-definitive-edition/releases/latest).
2. Put it into `GTA San Andreas - The Definitive Edition\Gameface\Binaries\Win64\`, next to `SanAndreas.exe`.
3. Download `omp-launcher-…-setup.exe` from the same release, install it and go on with
   [First time on a server](#first-time-on-a-server).

Without the launcher: start the game once, quit it, open the `samp-de.ini` that is now beside `SanAndreas.exe` and write
the server into it. From then on every start of the game goes to that server:

```ini
[server]
host=127.0.0.1
port=7777
name=Your_Name
password=

[boot]
online=always
```

For the story again write `online=launcher`: then only the launcher starts the game for a server.

A server that asks for another release of SA-MP than 0.3.7-R2: add `client_version=R5` (or R1, R3, R4) under `[server]`.

## Is it installed right?

- `version.dll` lies next to `SanAndreas.exe` and is several megabytes large (a file of some kilobytes is not the
  client).
- After the first start for a server there is a `samp-de.log` beside it. Its first lines name the version of the client.
- On the way to a server the loading screen shows the logo of null/code.

## When something does not work

| What you see | What to do |
| --- | --- |
| The setup: *"The game is not in this folder"* | Choose the folder that has `Gameface` in it, not `Gameface` of another game of the Trilogy (GTA III and Vice City have one too) |
| The setup: *"This build of the game was not tried"* | Press *No*, update the game in Steam or verify its files, and run the setup again. If the game has just got an update, wait for a new client |
| The setup: *"The client could not be written"*, or `version.dll` disappears | An antivirus took it. Allow the folder of the game, then run the setup again |
| The setup: *"version.dll … is in use"* | The game is still running. Close it, look in the Task Manager for `SanAndreas.exe`, try again |
| The story starts instead of the server | Start from the open.mp launcher, not from Steam, with *Definitive Edition* as the version |
| The launcher asks for `gta_sa.exe` | It wants to start the original game. *Settings → General → Default game → The Definitive Edition* |
| The game starts and closes at once | Start it once from Steam: when that does not work either, verify its files. When only the server start fails, take the mods out (see [above](#into-a-game-with-mods-a-modpack)) |
| *Connecting…* for ever | The server is off or full, or the address is wrong. Try another one. Allow the game in the firewall |
| *Incorrect Version*, or the server asks for another version of SA-MP | Choose *Definitive Edition R5* (or R1, R3, R4) as the SA-MP version in the join window |
| *Wrong password* | The server is private: type its password in the join window |

Still stuck? Open an [issue](https://github.com/PainFrenemy2/samp-definitive-edition/issues/new/choose): what you did,
what you saw, and `samp-de.log` from `Gameface\Binaries\Win64`. Take passwords and addresses out of it first.

## Updating and removing

- **Updates come by themselves:** the launcher installs a new client when it starts and once more before it joins a server.
  By hand: *Settings → General → Install / update the samp-de client*.
- **After an update of the game** the client may need a new version too. The launcher installs it as soon as there is one.
- **Remove the client:** *Windows Settings → Apps → samp-de → Uninstall*. A `version.dll` of another mod that the setup had
  found comes back. Your settings (`samp-de.ini`) stay.
- **Remove the launcher:** the same list, *Open Multiplayer Launcher*.
- **By hand:** delete `version.dll` in `Gameface\Binaries\Win64` and every `zzz_sampde_…` in `Gameface\Content\Paks\~mods`.
