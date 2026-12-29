# Changelog

What changed in each release. The launcher installs new releases by itself; the newest one is on the
[releases page](https://github.com/PainFrenemy2/samp-definitive-edition/releases).

## [1.4.0](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v1.4.0) - 2026-12-29

**Players**

- Fixed the parachute, which stayed in the hand and never opened. It opens, steers and lands as in SA-MP, and the packs and open canopies of others are shown. ([#19]), ([dbd9c9e])
- Fixed players being seen shooting with empty hands after they changed the weapon. ([c7a3647])
- Fixed the mouse wheel going through the weapons in another order than San Andreas's, and the 0.2 seconds without a shot after every change. ([31a61d4])
- Fixed what a server attaches to the back of CJ or of skin 165, which hung in the middle of the body. ([dbd9c9e])

**Vehicles**

- Added the guns, rockets, flares, water cannons and nitro of vehicles that others drive. ([963aabb])
- Changed the Rhino and the rockets of aircraft: one shot a press, as in San Andreas. ([963aabb])
- Fixed vehicles of others jumping on the road where the server gives its players other models, or where the ground of this game is higher. ([008eb9c]), ([d4a572f])
- Fixed the bikes of others jerking in every bend, most of all for somebody on the back seat. ([a6e1f9b])
- Fixed parked vehicles on steep slopes, which slid off and jumped back again and again. ([eccf6cc])
- Fixed the arrow keys doing nothing at the wheel: they steer, tip a car in the air and lean a bike. ([#16]), ([1d1cd6f])
- Added *Mouse steers planes* to F3: switched off, the mouse never steers a plane. ([#20]), ([529b406])

**World and screen**

- Fixed objects of a server that one could walk into but not see: fences, trees and other models of the game's own map. ([5017cde])
- Fixed the light beams of floodlights being solid white shapes, and SA-MP's arrows, rings and area borders not fading out. ([6881091])
- Fixed red and blue being swapped in the colours of object materials. ([#22]), ([9bef803])
- Fixed letters after a colour code on objects being see-through. ([#22]), ([b63ad6b])
- Fixed bribes and pickups of type 14, which could not be picked up from a vehicle. ([#22]), ([7ae9c77])
- Fixed weapons and money of the original game lying in the houses, and pickups of the server vanishing there. ([0028fa0])
- Fixed the coarse ground after going through a door or being moved far away. ([f843ea5])
- Fixed the camera sitting inside one's own vehicle beyond the edge of the map, as on islands of a server. ([fe2188c])
- Fixed the circle and the flashes in the rain at high speed with DLSS. ([#10]), ([b94a098])
- Fixed the game's clock running slow: at 72 % of its speed at 360 frames per second, at 96 % at 240 and at 60. ([d9aa355])

**Keys and menus**

- Added San Andreas's second keys beside the game's own: Enter gets in and out, the arrows walk, right Ctrl jumps, Num 0 fires, Caps Lock aims, Q and E change the weapon. A key that has another use in the game's settings keeps it. ([8f1e2e2])
- Added 360 to the frame limits in F3. ([#18]), ([d9aa355])
- Added a memory for lists: they open at the row chosen last. F3 has a switch for it. ([e363c07])
- Fixed left Alt opening the game's statistics. ([8f1e2e2])

**Network**

- Fixed bans of a minute by servers that had sent more than 3000 messages in a second themselves. ([a446b09])
- Fixed *Joining the game* never ending, and ten seconds of waiting for the connection, both after a lost packet. ([a446b09])
- Fixed F5 showing losses that had not happened. ([1e574da])

**Launcher**

- Changed to open.mp's launcher 1.8.0: its new design, the *SA-MP Legacy* theme, and filters for full, empty and unprotected servers. ([3c30923])

[#10]: https://github.com/PainFrenemy2/samp-definitive-edition/issues/10
[#16]: https://github.com/PainFrenemy2/samp-definitive-edition/issues/16
[#18]: https://github.com/PainFrenemy2/samp-definitive-edition/issues/18
[#19]: https://github.com/PainFrenemy2/samp-definitive-edition/issues/19
[#20]: https://github.com/PainFrenemy2/samp-definitive-edition/issues/20
[#22]: https://github.com/PainFrenemy2/samp-definitive-edition/pull/22
[0028fa0]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/0028fa0
[008eb9c]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/008eb9c
[1d1cd6f]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/1d1cd6f
[1e574da]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/1e574da
[31a61d4]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/31a61d4
[3c30923]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/3c30923
[5017cde]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/5017cde
[529b406]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/529b406
[6881091]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/6881091
[7ae9c77]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/7ae9c77
[8f1e2e2]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/8f1e2e2
[963aabb]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/963aabb
[9bef803]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/9bef803
[a446b09]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/a446b09
[a6e1f9b]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/a6e1f9b
[b63ad6b]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/b63ad6b
[b94a098]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/b94a098
[c7a3647]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/c7a3647
[d4a572f]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/d4a572f
[d9aa355]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/d9aa355
[dbd9c9e]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/dbd9c9e
[e363c07]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/e363c07
[eccf6cc]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/eccf6cc
[f843ea5]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/f843ea5
[fe2188c]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/fe2188c

## [1.3.0](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v1.3.0) - 2026-12-27

**Players**

- Fixed the stutter of your own character when the frame rate goes above and below 250. ([#8]), ([c7bd7f4])
- Fixed NPCs being listed and counted in the player list. ([#14]), ([600f353])

**Vehicles**

- Added San Andreas's keys for helicopters as a choice in F3 → *Helicopter keys*: W, S go up and down, Q, E turn, A, D roll, the arrows tip. The default is still the keys of this game. ([#4]), ([#14]), ([16cd5dc])
- Added the order of the server that sets the tyres of a vehicle. ([#5]), ([6c7f2f6])

**World and screen**

- Fixed the street going dark at every flash of lightning without *Classic Lighting*, and flashes that never ended from 500 frames per second on. ([#10]), ([01f9165])
- Fixed SA-MP's glass tubes and gratings, which could not be seen through. ([bfdaf5e])
- Changed SA-MP's own objects: they are drawn with the HD materials of this game in SA-MP's colours, the rest with finer pictures. ([bfdaf5e])
- Changed the screenshots of F8: the scene is drawn in up to twice the detail for them. ([1091f7a])
- Changed the sign in the kill list for players who join and leave. ([1091f7a])
- Fixed camera flights of the server being hidden by the loading screen. ([#14]), ([600f353])
- Fixed the photographs of the camera not being saved. They are in `Documents\GTA San Andreas User Files\Gallery`, as in San Andreas. ([#5]), ([6c7f2f6])
- Added Direct3D 12 (start the game with `-dx12`). It is experimental, the default is still Direct3D 11. ([#6]), ([#14]), ([64a4b57])

**Sound**

- Fixed sounds of the server starting late because they waited for its other orders. ([#14]), ([600f353])

**Languages and texts**

- Added 18 languages, 21 in all. The client takes the one of your game, F3 → *Language* chooses another. ([#14]), ([1f275c7])
- Added 17 languages to the setup, 20 in all, and the launcher's texts about the Definitive Edition in 15 more. ([dad6c84]), ([88fa32b])
- Fixed texts of servers in Baltic, Central European, Turkish, Greek and other letters. Russian is recognised on every Windows. ([#7]), ([#14]), ([1f275c7])
- Fixed colours in Thai and Vietnamese texts beginning too early. ([#14]), ([bf6c862])

**Launcher**

- Fixed its settings hiding the headings and the line that says whether the game was found. ([193225c])

[#4]: https://github.com/PainFrenemy2/samp-definitive-edition/issues/4
[#5]: https://github.com/PainFrenemy2/samp-definitive-edition/pull/5
[#6]: https://github.com/PainFrenemy2/samp-definitive-edition/issues/6
[#7]: https://github.com/PainFrenemy2/samp-definitive-edition/issues/7
[#8]: https://github.com/PainFrenemy2/samp-definitive-edition/issues/8
[#10]: https://github.com/PainFrenemy2/samp-definitive-edition/issues/10
[#14]: https://github.com/PainFrenemy2/samp-definitive-edition/pull/14
[01f9165]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/01f9165
[1091f7a]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/1091f7a
[16cd5dc]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/16cd5dc
[193225c]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/193225c
[1f275c7]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/1f275c7
[600f353]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/600f353
[64a4b57]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/64a4b57
[6c7f2f6]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/6c7f2f6
[88fa32b]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/88fa32b
[bf6c862]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/bf6c862
[bfdaf5e]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/bfdaf5e
[c7bd7f4]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/c7bd7f4
[dad6c84]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/dad6c84

## [1.2.1](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v1.2.1) - 2026-12-26

**Players**

- Fixed the character punching without end while unarmed, until you reconnected. ([#1]), ([#4])
- Fixed aiming: the character now faces the crosshair at once instead of turning to it first. ([d4ad1cd])
- Fixed the crouch key, which works when it is pressed and not when it is released. Sprint and the enter key make you stand up, and you no longer crouch while running. ([5e01e2b])
- Fixed others seeing you slide on for up to a quarter of a second after you had stopped. ([#3]), ([d4ad1cd])
- Fixed jumps and falls of other players, which began and ended in the wrong place. ([fb89277])

**Vehicles**

- Fixed helicopters not tilting forward and back with the arrow keys ↑ ↓ and Num 8 / 2. W and S still do it too. ([#4]), ([d4ad1cd])
- Fixed the sync of helicopters and planes: others see yours flown as you fly it, without rockets when you only climb, and theirs no longer react to your keys. ([d4ad1cd])
- Fixed jerks of vehicles driven by others when their speed changes. ([50f60ce])
- Fixed one headlight staying dark after a strobe light had been switched off, if the front of the car is undamaged. ([fc10daf])

**World and screen**

- Fixed a crash when a server sets a weather that the game does not have. ([50f60ce])
- Fixed a hole in the ground at Easter Basin, and sheds and containers that could be seen through from the inside. ([fc10daf])
- Fixed interiors that servers keep in the sky being visible from the ground. ([fc10daf])
- Fixed blurry pictures in text draws that a server stretches. Their places, sizes and colours are the same. ([fc10daf])
- Fixed unknown models being invisible: they show SA-MP's question mark. ([fc10daf])
- Changed the look of the kill list, in SA-MP's place and order: dark plates, the game's own weapon pictures, smooth movement, signs for joining and leaving. F9 hides it. ([#3]), ([67f5a80])

**Sound**

- Added the rest of `PlayerPlaySound`: long ambient tracks, recorded voices, and the sound that stops them. ([#3]), ([d4ad1cd])
- Fixed the music of the server being silent until you spawned, and playlists with relative addresses. ([#3]), ([d4ad1cd])

**Servers**

- Added a choice of the SA-MP version for servers that ask for one: *Definitive Edition R1*, *R3*, *R4* or *R5* in the launcher's list of versions, or `client_version=R5` in `samp-de.ini`. The default is still 0.3.7-R2. ([#2]), ([#3]), ([d4ad1cd])
- Added Thai text, and `text_code_page` in `samp-de.ini` for servers that write in another alphabet than your Windows. ([#1]), ([#3]), ([d4ad1cd])
- Added F6 to open the chat over a dialog of the server, as in SA-MP. ([#3]), ([d4ad1cd])
- Fixed old SA-MP bugs that servers have worked around for years, among them world bounds that also held in interiors, frozen players walking on the spot, skin changes of dead players, and falling through the ground after `SetPlayerPosFindZ`. ([087d967])
- Removed `/fpsboost`. ([fc10daf])

**New contributors**

- [@JohnPeriaX](https://github.com/JohnPeriaX) made their first contribution in [#1]: Support Thai legacy text and correct melee input return type.

[#1]: https://github.com/PainFrenemy2/samp-definitive-edition/pull/1
[#2]: https://github.com/PainFrenemy2/samp-definitive-edition/issues/2
[#3]: https://github.com/PainFrenemy2/samp-definitive-edition/pull/3
[#4]: https://github.com/PainFrenemy2/samp-definitive-edition/issues/4
[087d967]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/087d967
[50f60ce]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/50f60ce
[5e01e2b]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/5e01e2b
[67f5a80]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/67f5a80
[d4ad1cd]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/d4ad1cd
[fb89277]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/fb89277
[fc10daf]: https://github.com/PainFrenemy2/samp-definitive-edition/commit/fc10daf

## [1.2.0](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v1.2.0) - 2026-12-25

**Players**

- **Getting into vehicles is seen.** Others walk to the door, open it and sit down. Many of them used to appear in the seat at once, because their own packets broke off the walk.
- **On a moving vehicle everybody keeps their place:** in the bed of a pickup, on a boat, a trailer or a moving platform, at any speed. Ten people on a fast pickup used to fly about it by metres. You are held there too as long as you do not walk, and what you stand on does not hurt you.
- **Fist fights as in San Andreas.** One blow for a click. While you aim, F makes the special moves of your fighting style and the jump key blocks.
- **Nobody is thrown away** when they land on another player.
- **Players who have not moved since you came** sit in their vehicles instead of standing in them.
- **Heads** follow where players look, or not: `/headmove`.

**Vehicles**

- **All 256 colours of SA-MP.** The game knew only half of them and showed another one for the rest. Tuning parts take the colour of the vehicle under a paintjob too.
- **Number plates of the server** (`SetVehicleNumberPlate`), in the letters of this game.
- **Doors, bonnet, boot, windows, locks, alarms and sirens** as the server sets them, strobe lights on both sides, and a torn-off bonnet stays off after a visit to an interior.
- **Vehicles that touch drive on.** The game slowed or threw them by the length of a frame, so it was worse with more frames per second.
- **What other drivers move is seen:** the nozzles of a Hydra, ramps, forks, beds, blades and tow hooks, hydraulics, and how far a bike leans. The number pad moves yours, as in San Andreas.
- **A motorbike no longer slides away** while somebody gets on.

**Screen and sound**

- **Music of the server** (`PlayAudioStreamForPlayer`): MP3, OGG, WAV, radio stations and play lists, as loud as the music in the settings of the game. `/audiomsg` turns its messages off.
- **SA-MP's menus** (`CreateMenu`), **the kill list** (F9 hides it), camera moves that glide, and cameras on objects.
- **Objects of the server, their textures and signs** appear much sooner.
- **Shots and explosions far away are silent.** They were heard over the whole map. Explosions shake the camera as the server says.
- **Names of keys** in the server's messages: `~k~~CONVERSATION_YES~` is the key you really have there.
- **The editor of objects and accessories** (`EditObject`, `EditAttachedObject`, `SelectObject`): drag an axis to move, turn or scale, save with the tick, cancel with Esc. Hold the sprint key to look around.
- **No hints of the story** in the corner any more.

**The game**

- **More frames per second,** with the same picture: a new one is begun without waiting for the last one to be shown. `/fpsboost` or F3 turns it off.
- **Gravity of the server** (`SetGravity`).
- **Steam sees that the game is closed.** It could say for ever that the game is running, once a page had been opened from the game's menu.

**Not there yet:** changes made in mod shops, stunt bonuses and the crime reports of the police radio.

## [1.1.0](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v1.1.0) - 2026-12-24

Everything the client can do so far, in one list. The numbers start anew here: this is build 0.93 with nothing changed but its number.

**Playing on servers**

- **Ordinary SA-MP 0.3.7 and open.mp servers**, with password, RCON and SA-MP's reconnect when the connection is lost.
- **Joined from the open.mp launcher:** favourites, the internet list, *Definitive Edition* in its list of versions. Started from Steam, the game stays the plain game with its story.
- **Everything updates itself:** the launcher installs every new client and its own new versions.
- **Straight into the server:** no intro, no menus, no story, no random people, traffic or police, no "Connecting to Social Club" window. The loading screen stays until the place you start at is ready.
- **SA-MP's world is made from your own game's files** at the first start, in a fraction of a second. No game files are shipped, and the original GTA San Andreas is not needed.
- **English, Russian and Ukrainian,** by the language of your game; any other from a text file you can write yourself.

**Players**

- **Others move as they do on their own screens:** on foot, at the wheel, riding along and spectating, with their animations, dances, special actions, weapons in hand, things attached to them, jetpacks, phones and handcuffs.
- **Skins 0 to 311 with the models of the Definitive Edition,** the characters of the story too, each with its own walk.
- **Shooting works both ways:** bullets, damage, tracers, flashes, holes and blood, with and without the server's lag compensation. A shot is heard when its bullet flies, bursts keep the weapon's rhythm, and the aim of others is steady.
- **You aim yourself:** no lock-on, and the game does not turn you to the nearest person any more.
- **SA-MP's quick steps in the aim,** the crouch trick, fighting styles, weapon skills and two pistols at once.
- **Players are solid,** and whoever is hemmed in can squeeze out. Team mates cannot hurt each other where the server wants it so.
- **You choose your character yourself:** "<<", ">>" and "Spawn", and F4 for another one after the next death.
- **The player stands exactly where the server puts it,** and orders the server sends around a spawn are not lost.
- **Tables can be played and left:** a server that holds you in place still hears your keys.

**Vehicles**

- **Colours, paintjobs, tuning, sirens, strobe lights, damage, doors, lights, alarms and engines** as the server and the other players have them.
- **Other players' cars turn with their drivers,** keep their wheels on the road and do not throw each other about.
- **Cars that roll away or are pushed** stay where they stop, for everybody. Trailers are in sync.
- **G gets you into the nearest vehicle at the first press,** at the seat you stand at. Everybody in a bus has a seat, and two on a motorbike hold on.
- **H leans you out of the window with a gun.** Others see it.
- **Helicopters and planes** fly smoothly, obey their engine and fall silent with their rotor.
- **Bicycles** are pedalled by tapping, cost breath and hop with their riders.
- **Parked vehicles and actors wait for their floor** instead of falling through the world. A repaired wreck is whole again.

**The world**

- **Objects** with their materials and texts, movement and attachments; SA-MP's own models (18631 and up) included, with snow, water and lights that move.
- **Removed buildings are gone,** with everything the Definitive Edition had hung on them, and do not flash up while the map loads.
- **Server interiors are real rooms:** lit, with firm floors, nothing of the town seen through them and the sky behind their windows. Rooms and islands far outside the map are there as well.
- **Changes of place without flicker:** the picture goes dark softly and comes back with everything loaded.
- **Sharper walls and roads:** on a card with enough memory the game gets up to 4000 MB for textures instead of 1000.
- **Light in the game's own rooms,** no haze in them, no grass through floors a server has laid.
- **Pickups, checkpoints, race checkpoints, map icons, 3D texts, actors, gang zones, explosions, weather, time and gravity.**

**Camera and screen**

- **SA-MP's camera,** on foot and behind vehicles, and its wide picture.
- **Chat** in SA-MP's layout, with colours, history, a scroll bar and the wheel. A click copies a line or a name, and commands typed in the Russian layout work.
- **Dialogs** of all six kinds.
- **Text draws,** sharp up to 4K, with clicks, sprites and previews of this game's own models, in the size and place SA-MP gives them.
- **Score board** with search, name tags with health and armour, chat bubbles, the server's big messages.
- **Radar and map:** players, vehicles, zones and marks as in SA-MP, and the way along the roads to your mark or to the checkpoint.
- **F1** help, **F2** commands, **F3** settings, **F5** ping, losses and FPS with their curves, **F7** chat display, **F8** screenshot; `/save`, `/rs`, `/dl`, `/fpslimit`, `/pagesize`, `/fontsize`, `/timestamp`, `/interior`, `/rcon` and more.

**Steadiness**

- **Crashes found so far are gone:** skins and models the game cannot show, a tuning shop's wheel, materials the engine had thrown out, the way back into a server's mapping.
- **A start two to three seconds shorter,** a client of 3 MB, and a crash report that says what happened.

**Not there yet:** the kill list on the screen, music streams, the object editor, number plates, changes made in mod shops, SA-MP's old menus and a few settings of servers. [The full list with ticks](README.md#what-is-done) is in the README.

The builds below, 0.39 to 0.93, led here. Their files are no longer offered; the links show their source.

## [0.93](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.93) - 2026-12-24

- **The player stands exactly where the server puts it.** It used to appear one metre too high after every change of place, and fell. The fall broke off the pose the server had it take, so while choosing a character it looked away from the camera. A spawn is now as high above the ground as in SA-MP, too.
- **Orders keep their order around a spawn.** Weapons, animations and places the server sends right after a spawn now wait for it and are no longer lost. A place does not wait for a model or an animation that is still loading.
- **Snow falls and water flows.** The textures of SA-MP's own models move as they should: snow, waterfalls, water slides, dance floors, light bars, tubes and arrows.
- **Left Ctrl no longer makes a bicycle hop.** Only the game's own key does.
- **The names of zones** are shown only where the server wants them.

## [0.92](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.92) - 2026-12-24

- **A bicycle is pedalled as in San Andreas.** The game gave a bicycle its extra push for as long as the key was held, and nobody ever tired of it. Holding the key now only pedals along. Tapping it quickly makes the bicycle fast, and that costs breath.
- **Tapping counts on foot and in the water too.** The sprint is up to 1.3 times as fast as with a held key, as in SA-MP.
- **Other players' bicycles hop with their riders.** The rider now crouches and jumps up with the bicycle, and stands on the pedals while tapping. Your own hop is told to the server, and Left Ctrl makes a bicycle hop as in San Andreas.

## [0.91](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.91) - 2026-12-24

- **Other players' shots are heard when their bullets fly.** A gun sounded by its owner's keys while the bullet came in a packet of its own, so the two went apart, as in SA-MP. The bullet now brings its sound, flash and tracer together. A shot that has no bullet, such as a sniper's miss, is still heard.
- **Even bursts.** Packets come up to 50 ms early or late, and automatic weapons of others stuttered with them. Their shots now go in the weapon's own rhythm: in our simulation they are half as far off the beat, 15 ms later on average.
- **The aim of others is steady.** It came ten times a second and jumped every time. The gun and the body now turn evenly from one packet to the next, and stop exactly where the player holds still.

## [0.90](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.90) - 2026-12-23

- **A helicopter falls silent with its rotor.** When its pilot got out, the rotor ran down and stopped, but the sound stayed in the air for good: the game leaves the sounds of a helicopter nobody flies as they were at that moment. San Andreas and SA-MP have the same fault. They now fade as the rotor slows and end with it.
- **No artificial horizon in helicopters.** The green half over the radar belongs to planes, as in San Andreas. The bar with the altitude beside the radar stays, for the pilot and for passengers.

## [0.89](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.89) - 2026-12-23

- **Other players' cars turn with their drivers.** In a turn a car pointed where its driver had pointed a moment ago and seemed to slide sideways. It now goes on turning between two packets, and packets that come early or late no longer make it speed up and slow down. Measured on 47,000 recorded packets: in turns the heading is off by less than half of what it was, the jolts are half as strong.
- **They stay on the road.** A car whose road is a little higher or lower in this game keeps its wheels on it and is no longer lifted and dropped ten times a second. On slopes it goes on driving, and jumps and falls are the driver's.
- **Two cars driven by others no longer throw each other about.** Their drivers' games have worked out the crash already; here they were pushed apart a second time. `DisableRemoteVehicleCollisions` works too.
- **Players on foot** speed up, stop and turn more evenly.
- **Shooting from the car.** As a passenger press H, or your horn key, to lean out of the window with a gun in your hand, the left mouse button to shoot, and H again to sit back. Others see you do it, and you see them.
- **Everybody in the bus has a seat.** All passengers of a bus sat in one another in the air over the steps of its door. The first four now sit on the benches behind the driver, the others further back behind the dark windows.
- **G takes the bus you stand at.** The distance was measured to the middle of the vehicle, which in a bus is five metres from the door, so a locked car next to it was tried instead.
- The game's prompt to adjust the hydraulics is gone for good.

## [0.88](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.88) - 2026-12-23

- **No more flicker when the place changes.** Going into an interior, out of it, a teleport, a spawn: the old picture goes dark smoothly, the new place is loaded behind it and comes out of the dark whole, with its map, the server's objects, their materials and sharp textures. The town no longer dissolves into view in grains for seconds. A change that takes no time shows no dark at all, and the chat, the dialogs and the server's text draws stay on the screen.
- **Faster too.** While nothing is seen, the client gives the loading far more of each frame, and the game's own habit of holding up the textures while it loads the map is off.
- **Joining a server.** The loading screen stays until the place the server puts you at is ready, then it fades.
- **Sharper walls and roads.** The game keeps 1000 MB for textures on every card, a town fills them, and what is left stays blurred. On a card with more free memory it now gets up to 4000 MB.

## [0.87](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.87) - 2026-12-23

- **Players are solid again.** You could walk straight through anybody who stood in your way. Now they stop you as in SA-MP. Only when others hold you in from every side, and you have pushed in vain for more than half a second, can you squeeze out between them, slowly, and never through somebody. Players who appear in the same place let go of each other.
- **Tables can be played and left.** While a server holds you in place it still listens to your keys: to move a chip across a roulette table, to choose from a list it draws, or to get up again. The client told it of no key then, so there was no way out. The arrow keys work there too.
- **Light in the game's own rooms.** Casinos, clubs and houses were far darker than in San Andreas, with black corners and the player a shadow. They now have a soft light on top of their own. Rooms that were bright already hardly change.
- The client's file is 3 MB instead of 8.

## [0.86](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.86) - 2026-12-23

- **A car that rolled away stays where it stopped.** When a driver jumps out and the car rolls on, down a hill or into a wall, or somebody pushes a parked one, the server now hears where it goes, from the player nearest to it, as in SA-MP. It used to believe that the car still stood where the driver left it, and put it back there as soon as you got in.
- **You see the cars others push and leave rolling** move the way they move for them, instead of standing still.
- **Trailers** are told to the server and to the others while you pull them, and a trailer somebody else pulls goes where theirs goes. One that got lost on the way is hitched again.
- A vehicle that falls through a hole in the ground here is no longer reported from down there.
- **Your own movement reaches the others evenly.** Now and then a packet with your place left late, because the client took a fresh one for an old one.

## [0.85](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.85) - 2026-12-23

- **The client speaks your game's language.** Everything it writes is now in English, Russian and Ukrainian: the menus on F1, F2 and F3, the list of players, the panel on F5, the chat's own lines, the class selection and the crash reports. It takes the language the game is set to, and English where it has none for that. F3, Language, chooses another one.
- **Translate it yourself.** All texts lie in the folder `samp-de-lang` next to `SanAndreas.exe`, one plain text file for each language. Change them as you like, or copy one and name it after your language: it appears in the list by itself, and every time you save it the client reads it again. An update leaves your files alone.
- **The setup and the launcher** speak Ukrainian too. The setup now shows English where it has no texts in the language of Windows; it used to show Russian.
- Numbers are written the way the language does it, and the panel on F5 and the buttons grow with longer words.

## [0.84](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.84) - 2026-12-23

- **One look everywhere.** Under the logo of GTA San Andreas - The Definitive Edition hangs a plate "SA-MP" in the same black, white and gold: on the loading screen, in the setup and at the top of the project's page. The bar of the loading screen is golden too.

## [0.83](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.83) - 2026-12-23

- **Quick from side to side while aiming.** Walking with an aimed gun took a third of a second to get going, and as long again to turn round. SA-MP changes the original here, and now the client does the same: full speed after eight frames, whatever the frame rate, so weaving between two shots works as players know it, the crouch trick included.
- **No more "Connecting to Social Club... Please wait".** Whoever pressed a key or clicked before Rockstar's sign-in was through got this window, while the game started and again while it closed, and the game stood still until somebody pressed OK. It just goes on now. Only when the sign-in does not come for a whole minute does the window tell you.
- **The game starts two to three seconds sooner.** The client put its changes into the game one after the other and stopped every thread for each of them. Now all of them go in at once.
- **Signs in text draws.** Colons, quotes, brackets and the other signs look and sit as they do in San Andreas. "B: +$14919" used to read "b= +$14919".

## [0.82](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.82) - 2026-12-23

- **A crash is gone:** the game could close by itself after a while of driving or flying about, when a server's mapping came into view again. The engine throws out a material that nothing uses any more and gives its place in memory to something new; the client took that new thing, the light of a street lamp, for the material of a wall. Now it sees that it is another one and loads the material again. Everything else the client remembers of the engine's objects is checked the same way.

## [0.81](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.81) - 2026-12-23

- **The way to the checkpoint.** The radar and the map of the menu draw the golden line along the roads not only to your own mark but also to the server's checkpoint or race checkpoint, whichever was set last. On foot as well.
- **Every click sets the mark.** To this game Las Venturas and San Fierro were still closed by the story, and it silently refused any mark there. The second of two quick clicks was lost too, and so was one during which the mouse moved a little. All of them count now, everywhere on the map.
- **`OnPlayerClickMap`.** The server is told where you put your mark, so commands and admin tools that use it work.
- **A helicopter obeys its engine.** With the engine switched off by the server the rotor kept turning as long as somebody sat in it; it runs down now, for you and for everybody you see. It also comes up in the same four and a half seconds at any frame rate.
- **The sound of a helicopter no longer stutters.** With the engine off the client itself cut the sound off twice a second and the game started it again at once. It fades with the rotor now.
- **Engines as in SA-MP.** A vehicle the server has said nothing about has its engine on exactly while somebody is at the wheel, and with the engine off the pedals do nothing.

## [0.80](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.80) - 2026-12-23

- **Gang zones.** `GangZoneShowForPlayer`, `GangZoneFlashForPlayer` and the rest are on the radar and on the map of the menu, up to 1024 of them, flashing in SA-MP's beat. This game mixes colours differently from the original, so each zone gets the colour and transparency that come nearest to the look it has in SA-MP.
- **You see which way the checkpoint lies.** This game took the marks of a server's checkpoint, race checkpoint and of players far away off the radar as soon as they were beyond its edge. In SA-MP they wait at the edge and show the direction, and now they do here too, in SA-MP's colour and size.
- **The checkpoint's mark never gives way.** The round radar has room for 50 marks and dropped the farthest ones in a crowd, the checkpoint first. It always keeps its place now and lies over the others.

## [0.79](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.79) - 2026-12-23

- **Sharp text draws.** Every letter of a text draw or a game text is now drawn from the outlines of the game's fonts at exactly the size it has on your screen, up to 4K, instead of being shrunk or stretched from a picture. The edge round it is one smooth line; it used to be eight copies of the letter, ragged round small text and with a double rim round large text. Sizes, places and line breaks are as before.

## [0.78](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.78) - 2026-12-23

- **Aiming is yours alone.** A moment after the right mouse button went down with fists, a club or a bat in hand, this game picked the nearest person on the screen by itself and turned the player and the camera to them. SA-MP does nothing like that, and neither does this any more.
- **Back in the saddle after an animation.** Who was given an animation that stays in its last picture while getting on a motorbike or into a car rode along lying down until getting off. It fades away now, for you and for everybody you see.
- **Animations in vehicles.** `ApplyAnimation` works for people in vehicles too, and `ClearAnimations` there does what it does in SA-MP: it ends the animation, or takes the player out of the vehicle when there was none.
- **No haze in rooms.** This game fills 136 of its rooms with a fog the original does not have; in a large casino one could not see to the other end. It is gone while you play on a server.
- **F5 can be read at a glance.** Ping, losses and FPS in large figures with a word on how good that is and a curve of the last minute, and below them what they consist of, in plain words.

## [0.77](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.77) - 2026-12-23

- **No more feet in the floor of a server's interior.** In rooms that a server builds among the houses of the town, the game still drew its simplified copy of that quarter, the one for the view from afar, and in one bar a roof of it lay 28 cm above the real floor. In such rooms these copies are not drawn any more.
- **Two on a motorbike.** The passenger holds on behind instead of sitting like a second driver with the arms stretched out, and the driver's hands stay on the handlebars when you ride along.

## [0.76](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.76) - 2026-12-23

- **Shots of other players are seen.** Every bullet of another player flies from their hand to where it hit for them, with tracer, flash, holes and blood, whether the server makes up for lag or not. A bullet that hit you on their screen hits you on yours, and one that missed you there does not hit you here.
- **Your shots count.** Each shot is told to the server as SA-MP tells it (`OnPlayerWeaponShot`): what it hit, where on it, and where it came from, with the bullet always before its damage. The sniper rifle's bullet arrives at once, as in SA-MP.
- **Hitting players does damage.** The other players' characters were proof against everything here, so your hits never reached the server (`OnPlayerGiveDamage`). Now only explosions leave them cold, as in SA-MP. They do not die on your screen before the server says so.
- **`SetPlayerTeam`** works in both directions: team mates cannot hurt each other.
- The F5 panel shows the shot compensation mode by SA-MP's own number.

## [0.75](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.75) - 2026-12-22

- **Other players hold their weapons.** Whatever the server gives them or they pick themselves is in their hands now, on foot, and they reload when their owner does.
- **Other players move as their owners do.** Dances, sitting, lying, smoking, carrying boxes and every other animation of a server or a player shows on the others, also when it began before you came near, and it ends when theirs does. Jetpack, phone, hands up, handcuffs, bottles and cigarettes in the hand show too.
- **Your own actions reach the others.** The number of your animation, your special action and where you look and aim go out as SA-MP sends them, so servers and other players see them (`GetPlayerAnimationIndex`, `GetPlayerSpecialAction`, `GetPlayerCameraFrontVector`, ...).
- **Special actions as in SA-MP.** Cuffed hands are behind the back and keep you from sprinting, a carried box keeps you from running and jumping, drinks and cigarettes are in the hand and the fire key uses them, and Enter ends a dance or raised hands.
- Shots of other players are not shown yet: they come together with damage in the next release.

## [0.74](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.74) - 2026-12-22

- **SA-MP's objects no longer need the original game.** The client took SA-MP's own models (floors, walls, furniture, the things in menus) from the folder of the original GTA San Andreas only, and without SA-MP in there half of a server's mapping was missing. Now they come from the files the open.mp launcher keeps for itself wherever that folder has none.
- **Nitro no longer flickers.** Servers with endless nitro take the bottle off and put it on again at every key of the driver. That took two frames here, so the bottle blinked. Now it stays on the car and is only filled up, and any other part that is taken off and put on again changes within one frame, as in SA-MP.

## [0.73](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.73) - 2026-12-22

- **A destroyed vehicle is reported once.** Whoever died at the wheel of a vehicle that blew up had 0.72 report it to the server again in every frame until the respawn, which a server may take for flooding. Now there is one report for each loss, and riding along with somebody else no longer makes the client forget which vehicle it drove last.

## [0.72](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.72) - 2026-12-22

- **Getting in as a passenger works at the first press.** G now does what SA-MP's key does: the player walks to the nearest vehicle whether it is locked, full or neither, tries the door, and sits down after three seconds at most (it was ten). A locked or full vehicle used to swallow the key without a word. Passengers also get out at once.
- **Strobe lights** made by scripts blink without the vehicle twitching: a light that came on again had the whole vehicle repaired and broken again, several times a second. Shutting the door of a damaged car no longer does that either.
- **A repaired wreck is whole again.** A vehicle that blew up on your screen and that the server repairs, or that another player goes on driving, is made anew instead of driving on burnt. A wreck nobody repairs goes after 15 seconds, as in SA-MP. The server's "health 300" is no longer undone by a packet its driver had sent before, which let such vehicles burn and blow up here only.
- **The radar is steady for passengers**: its scale follows the speed the driver tells, evenly, instead of jumping with every packet.
- **Only the last driver reports a destroyed vehicle**, one that sank too, as in SA-MP.

## [0.71](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.71) - 2026-12-22

- **You run where you want to on floors built of objects.** The game lets the speed of a character that stands on an object change only slowly, as on ice: in everything a server has built you slid past your stop and ran half sideways out of a turn, and so did the other players. SA-MP switches that rule off, and now this client does too.
- **Skills as in SA-MP.** Everybody starts as the best driver, pilot and rider and with 999 for every weapon, which means two pistols at once, until the server says otherwise. With the skills of a new game planes tremble and bikes throw you off sooner.
- **A gamepad does not lock on to people,** as in SA-MP: everybody aims himself.

## [0.70](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.70) - 2026-12-22

- **Other players' helicopters and planes do not jump ahead any more.** The game holds an aircraft down to 50 km/h while the controls of its pilot are off, and for every pilot but you they were: the copy fell behind and was put 8 m and more ahead, about once a second. For the same reason other players' cars and bikes braked while a server kept you from moving. Aircraft whose packets are late come to rest softly instead of stopping dead.
- **A server's NPCs wait for their floor.** Servers send them before the room they stand in, or stand them where the game has loaded no ground: they fell out of the world. Now each one stays at its place until there is something solid under it, and goes back there when that is taken away. Nobody can push them away either, as in SA-MP.
- **Parked vehicles do the same.** Those with nothing under them, in car parks that only a server knows, fell through the map, and the game piled them up on the nearest road.
- **The sky is there behind a server's interior** instead of black, in the colours of the hour and the weather, as in SA-MP.

## [0.69](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.69) - 2026-12-22

- **The game does not end when a server places wheel 1082.** The Definitive Edition's own table of models has one entry that does not fit its mesh, and making that object closed the game at once: walking into a tuning shop was enough. All 18 919 entries were compared with their files, this one is the only one.
- **Chat with the mouse.** While you write there is a cursor, a scroll bar to the left of the lines as in SA-MP, and the wheel turns the lines. A click on a line copies it, a click on a name copies the name.
- **Commands typed in the Russian layout work:** `.ьь` becomes `/mm` while you type. What follows the command stays as you write it.
- **Servers' interiors are not too bright any more,** and their windows and lamps do not blind. A few materials of the Definitive Edition shine five times as bright as paper; on servers' objects they now shine as much as the game's own rooms can take.
- **Light cones, glass and other half clear things on objects are see-through,** also when the server colours a solid material with a half clear colour. They were solid shapes.
- **Ground textures on objects lie as in SA-MP.** The Definitive Edition lays them along the world, which stretched and moved them on walls, floors and small things.

## [0.68](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.68) - 2026-12-22

- **Rooms and islands far outside the map are there.** The game took nothing that lies more than 3050 m from the middle of its map: what a server built out there had no picture and no floor, and cars fell through its roads.
- **Nothing of the outside is seen from a server's interior.** Servers make floors half see-through on purpose; under them the town and the sea came through. The town stays loaded, so the way out is as short as before.
- **Helicopters and vehicles far away move smoothly.** A server sends their places once or twice a second only, and the helicopter sank and jumped back in between. Now they fly on in the curve they were in.
- **Marks stay on the radar when the camera turns.** The game has room for 50 there and entered every mark two or three times. Empty vehicles are easier to see on the map of the menu.
- **Other players do not slide on still legs.** The game kept two players within 20 m of each other, and another player's character was the second one to it.
- **Text draws have SA-MP's signs:** "<<", "[", "]" and "*" of the Definitive Edition's fonts are other pictures. Under the mouse every text draw takes the colour the server gave, in the right order of red, green and blue.
- **The end of a connection is SA-MP's.** Closed by the server: the world stays and you walk on in it. The server restarts: everything of it goes, and the client waits for it at the place SA-MP shows then.
- **Desks and a few other things collide as in the original.** The clerks of a bank stood on their desks.
- The game's own hints for vehicles do not come up any more, on foot least of all.
- Five street lamps the Definitive Edition has in the air and on roads by mistake are gone.

## [0.67](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.67) - 2026-12-22

- **Skins, vehicles, weapons and things in servers' menus are the Definitive Edition's own.** Their pictures came from the files of the original game. Now they show the models of this game with its materials, light, paint, glass, wheels, hats and glasses, and the original game is not needed for them.
- **They have the size and the place SA-MP gives them.** The rules come from SA-MP itself, so a menu made for SA-MP fits here too. All of the almost 10 000 things of the map were compared with the original's.
- **SA-MP's own things** (helmets, radios, glasses, tubes and the like) are shown with the materials and the light of the Definitive Edition too.

## [0.66](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.66) - 2026-12-22

- **Servers' interiors have light.** In 0.65 they were black: for a room without a light of its own the game has one that it cannot draw. The client now gives such rooms an even white light, so textures are about as bright as in SA-MP.
- **A place of a server's under the open sky keeps the sky,** the sun and the time of day, also when the server calls it an interior.

## [0.65](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.65) - 2026-12-22

- **No kicks for hits that never happened.** The hunger of the single-player story took 1.6 health after two days on the game's clock, and the client told the server of a hit by an unknown weapon. The hunger is off, and the server hears of real hits only, with the amounts SA-MP sends. Team mates do no harm, and hits on actors reach the server.
- **Objects come with their materials.** The game's own look of an object was seen first and the server's materials a moment later. Now an object is seen when it is ready, the nearest first.
- **Pickups have their size from the first frame.** An arrow was big for up to a second, then small.
- **A server's interiors are real interiors.** They have the light of a room and a floor that is not see-through, and the town outside stays loaded while you are in: the way out takes a moment, not seconds.
- **What the server removed from the map is not seen while the map loads.**

## [0.64](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.64) - 2026-12-22

- **You choose your character yourself,** as in SA-MP: "<<", ">>" and "Spawn", or the arrow keys and Shift; F4 brings the choice back after the next death. Before, the client asked for the first class and the spawn on its own, and servers with a login threw the player out for it.
- **Time and weather stay as the server set them.** The game's clock ran on by itself and the sky jumped back every minute. The clock is on the screen only when the server shows it.
- **An engine that is switched off is silent.** Its old sound could play on for good.
- **The scope of a sniper rifle shows no body.** The player's own back filled it.
- **You do not get stuck in other players.** If somebody blocks the way for a third of a second, or you were put into each other, you walk through; other players do not push each other around.
- **Chat:** F6 opens and closes the line and keeps what was typed; its end shows the keyboard layout and whether Caps Lock is on.
- Street lamps the server removed do not flash up again; stools at slot machines and tables go with them; no invisible chairs and bins in emptied rooms.
- No flicker where a server lays its own copy of the ground exactly into the ground.

## [0.63](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.63) - 2026-12-22

- **The camera is SA-MP's.** With mouse and keyboard the view behind a vehicle follows the old game's rules: it hangs behind, swings into turns, comes back after a second without the mouse, and widens with speed. The mouse also looks down, for the driver and for passengers. On foot the camera stands straight behind the player, at the old distances and angle, and only the mouse turns it.
- **The picture is as wide as in SA-MP** on wide screens.
- **No grass through the server's ground.** The Definitive Edition's grass does not grow where the server laid a car park, a road or a floor over it, or took the ground away.
- **G takes the seat you stand at,** not the first free one.

## [0.62](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.62) - 2026-12-21

- **Buildings the server removed are no longer drawn.** Large parts of the map (Pershing Square, roads, hills) and some moved trees lost their collision but stayed visible.
- **What the Definitive Edition adds to a building goes with it:** lamps, flowers, chairs, cameras and roof parts no longer hang in the air where the server removed the building.
- **Text on a player is under the nick,** as in SA-MP. Nicks, health bars, chat bubbles and 3D texts follow the head and keep SA-MP's distances.
- The search for removed objects is spread over several frames: one hitch less.

## [0.61](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.61) - 2026-12-21

- **No slow motion** while you choose a weapon or a radio station: online the time runs for everybody.
- **Helicopters of other players can be heard.** Their rotor and engine were silent.
- **Removed objects really go.** Things that stand on the map in many copies (fences, trees, lamps, rubbish) were left where the server had removed them.

## [0.60](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.60) - 2026-12-21

- **The characters of the story as skins**, with the Definitive Edition's own models: 1–4, 6, 8, 42, 65, 86, 119, 149, 265–273 and 289 (The Truth, Maccer, Andre, Big Bear, Emmet, the janitor, Jethro, Kendl, Ryder, Sindacco, Big Smoke, Tenpenny, Pulaski, Hernandez, Dwayne, Sweet, Forelli, T-Bone, Zero). Before, players with them got a plain skin and actors were not shown at all.
- Three characters have no model in the Definitive Edition, so the ped most like them is shown: 5 as 4, 208 as 118, 299 as 125. Skin 74 is CJ, as in SA-MP.
- All of them walk their own way, and their pictures in menus (text draws) are not empty any more.

## [0.59](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.59) - 2026-12-21

- **The client makes SA-MP's world by itself.** SA-MP's script and empty streets come in a small mod (`zzz_sampde_world_P.pak`). Until now it had to be put into the game by hand, and without it the story started instead of the server. Now the client makes it from your own game's files at the first start for a server, in a fraction of a second, and again when the game or the client changes. No game files are shipped.
- If it cannot be made, the game says why and closes instead of starting the story.

## [0.58](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.58) - 2026-12-21

- One repository: the open.mp launcher with the Definitive Edition is now in `launcher/`, and it updates itself from these releases, the way it already updates the client. The setup brings launcher 1.7.0-de.3.
- The project is under the [SA-MP: Definitive Edition License](LICENSE); the client carries it and the [third-party notices](THIRD_PARTY_NOTICES.md).
- New README in English and Russian.

## [0.57](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.57) - 2026-12-21

- **Fixed a crash** when a player or actor uses a skin that has no model in the Definitive Edition. Skin 288 (the desert sheriff) crashed the game when it was put on another player.
- Skins the game cannot show are replaced with the nearest skin it has:
  - 288 is shown as 283 (the country sheriff);
  - the 0.3.7 police skins 300–311 are shown as the game's police skins (before, players got a plain skin and actors were not shown at all).
- If the game fails to change a skin, the client catches it, removes the broken character and creates it again.
- The log now names the game command and the code address of an error in the scripts.

## [0.56](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.56) - 2026-12-21

- The world mod (`Gameface\Content\Paks\~mods\zzz_sampde_world_P.pak`: SA-MP's script in place of the story's, SA-MP's population) is mounted only when the game is started for a server; started by itself, the client renames it to `.pak.off` before the engine reads its paks, so the plain game keeps its story mode.

## [0.55](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.55) - 2026-12-21

- Joining from the launcher works with the Steam copy: started by its exe, the game first starts itself again through Steam (and the Rockstar Games Launcher); the launch ticket now stays until the game really joins the server, then it is deleted.
- A launch ticket is good for 10 minutes (was 5), for the sign-in of the Rockstar Games Launcher.

## [0.54](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.54) - 2026-12-21

- Loading screen: the open.mp logo in the row of logos, null/code smaller beside it.
- The open.mp launcher (with Definitive Edition support) recognises the client and keeps it up to date from these releases.

## [0.53](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.53) - 2026-12-21

- Started as in SA-MP: the game goes online only when a launcher starts it for a server (a one-time launch ticket in `%LOCALAPPDATA%\samp-de\launch.ini`, or `-samp-host=` on the command line). Started by itself (its exe, Steam) it is the plain game and the client does nothing. `[boot] online=always` in samp-de.ini restores the old behaviour.
- Object models are read as the game reads them: an object's one atomic that is not its damaged version, not moved or turned by the frames in its file. Barriers such as bar_barrier16 no longer lie on their side with their broken copy across them.
- Log: a remote helicopter's rotor is also logged 3 s and 10 s after it is first seen.

## [0.52](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.52) - 2026-12-21

- Removed buildings: map props that the game draws as copies of one instanced mesh are now hidden one by one where the removal is (scale 0, no collision) instead of being left in place. Copies the game shows again are hidden again within 2 seconds.
- Log: material failures are always written (they were lost once 200 successful ones had been logged), and removals that find nothing now tell what the game draws in that place.

## [0.51](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.51) - 2026-12-21

- Engine sound after the server turns off the engine of your vehicle: if the game has not stopped the engine's sounds
  half a second later, the client stops them the way the game does, and the log tells what was still playing.

## [0.50](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.50) - 2026-12-21

- Texts on objects are seen from their front only, as in SA: a plate with a face for each side (as the ones lying on
  the ground at a car market) no longer shows its lower face's text through the upper one, a second text a little off.
- 0.49's closing of the logo film no longer floods the log: only a film that plays is closed, a few times at most.
- Helicopters of other players: the game no longer stops their engine and rotor between the syncs.
- Parked helicopters and planes are no longer started every frame against the game.

## [0.49](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.49) - 2026-12-21

- MoveObject as in SA-MP: a move starts where the object is, not where the server says it was, so a door slides back
  instead of jumping; a move still under way finishes first, and angles turn the short way.
- F5 as in SA-MP: "Client Network Stats" with its lines in its order (rates, vehicles, models, objects, slots,
  ShotCompMode, send rate, memory and RakNet's statistics), plain text in the chat's place while the key is held;
  ping, FPS, GPU, CPU and RAM follow in grey.
- The spray can of the Rockstar logo film is no longer heard after the spawn: the game's films are closed once the
  game starts.
- A respawn after lying in a vehicle no longer takes the vehicle along to the spawn (an anticheat took it for a
  teleport into a vehicle): the player leaves the vehicle first, as in SA-MP.

## [0.48](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.48) - 2026-12-21

- Radar in interiors, as in SA-MP: the HUD no longer hides it there.
- Removed buildings the game keeps as a piece of a bigger object are hidden too, with their collision.
- F5: the network figures show only while the key is held, in the chat's place.

## [0.47](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.47) - 2026-12-21

- Empty vehicles' dots on the radar bigger, easier to see.

## [0.46](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.46) - 2026-12-21

- RemoveBuildingForPlayer finds more of the DE's map: models whose pivot the DE moved up or down (trees, palms) and big pieces whose pivot is far from the original one (squares, blocks).
- Empty vehicles' dots on the radar a bit bigger again (0.45's were too small to see).

## [0.45](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.45) - 2026-12-21

- The radar no longer disappears in interiors (the DE hid the whole radar there; SA keeps it).
- The debug log no longer fills with millions of pickup checks.
- Includes 0.44: silent loading, SA-MP sized vehicle dots on the radar.

## [0.44](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.44) - 2026-12-21

- Loading is silent for real now: every sound buffer the game hands to Windows is marked silent until you are in the world (the old per-app mute let the spray can of the game's loading through).
- Empty vehicles on the radar are small dots the size of SA-MP's (half of 0.43's squares), in SA-MP's colour.

## [0.43](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.43) - 2026-12-21

- No more red cylinders at houses and doors: map icons are created the way SA-MP creates them for each style.
- Vehicle squares on the radar are smaller (a third of a player's marker).
- Model preview text draws no longer show a faint square around the model.
- Text lying on the ground is no longer doubled.
- A car whose engine the server has turned off is silent.
- The game stays silent while loading until the player is in the world.
- F5 also shows the graphics card, video memory, processor, CPU load and memory use.

## [0.42](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.42) - 2026-12-20

- Radar: squares are sized as in SA (size + 1); empty vehicles are small and faint (their colour's alpha), players stay as they were.
- The bands of headlights the Definitive Edition draws on far roads are off.
- Text draws: an outline of 255 is -1 as in SA (a thin outline, letters a bit narrower), not letters spread over the screen.
- Text on objects: a plate with the text on both faces shows each face from its own side only, no second copy.
- Red lights next to pickups are put out, whatever made them.
- The game stays silent while it loads on every sound session it opens.

## [0.41](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.41) - 2026-12-20

- Empty vehicles show on the radar as small squares, as in SA-MP; objective vehicles stay large.
- Vehicles the game makes by itself (distant traffic) are removed: in SA-MP every vehicle is the server's. Train wagons and the player's own vehicle stay.
- The red glow of some pickups is gone.
- Menu-font text draws: Н and М written with SA's menu-font codes are drawn right.

## [0.40](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.40) - 2026-12-20

- No more "teleport on foot" kicks when the server moves you through an interior door.
- Skins walk and run their own way, as in SA-MP; CJ's walk only when the server asks for it (UsePlayerPedAnims).
- Vehicles on the radar like SA-MP: empty ones within 200 m as faint blue squares, the server's objective in yellow with an arrow.
- MoveObject moves smoothly (precise timer).

Install: put version.dll into `Gameface\Binaries\Win64` of the game.

## [0.39](https://github.com/PainFrenemy2/samp-definitive-edition/releases/tag/v0.39) - 2026-12-20

Download `version.dll` and put it in `GTA San Andreas - The Definitive Edition\Gameface\Binaries\Win64\`, next to `SanAndreas.exe`. Start the game once, then set the server and your name in `samp-de.ini`.

Changes:
- When the game window is in the background, the client keeps sending sync while you or your vehicle still move, so the server sees no jump when you come back.
- Pickups have the size they have in the original game.

## Before 0.39

Builds before 0.39 were not published.
