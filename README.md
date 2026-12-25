# voracity

A top-down 3D arena brawler in C++20 and Vulkan 1.3. This is the first playable version: one arena, seven fighters, a training dummy, a bot, and online duels through Steam.

## Play

Run `voracity.exe` in this folder. If you downloaded the project from GitHub there is no `voracity.exe` yet, so build it first (see below). It needs Windows 10 or 11 (64-bit) and a graphics driver with Vulkan 1.3. Nothing has to be installed.

| Control | Action |
|---|---|
| WASD or arrow keys | Move |
| Mouse | Aim. The fighter always faces the pointer |
| Left click | Basic attack |
| 1, Q or right click | First skill |
| 2 or E, 3 or F | Second and third skill, for fighters who have them |
| R or 4 | Ultimate, for fighters who have one |
| Space or Shift | Dash or leap |
| Mouse wheel or V | Next weapon (Tack). While you hold a skill with several choices, the wheel goes through them; let go to use it |
| H | Show what the abilities do |
| Esc / F11 / F3 | Menu / fullscreen / frame time |
| C / X | In training: next character / next opponent |
| Tab | In training: switch between the dummy and the bot |
| Backspace | In training: restart |
| M | Sound on or off. The volume is in the menu |

The title screen leads to the main menu. The menus work with the mouse, or with WASD or the arrow keys and Enter; Esc goes back.

- **Play** against the bot: choose your fighter and press Next, then choose the opponent, the bot's level and how many rounds win the match, and press Start fight. The levels are Easy, Normal, Hard and Brutal. They change how fast the bot reacts, how well it aims, dodges, sees traps and uses its abilities, never its health or damage.
- **Online duel**: see below.
- **Training**: no rounds and no clock, against a dummy that stands still or the bot. Another character's models load while the game goes on; the switch happens as soon as they are there.

## A match

A match is first to 3 rounds; the menu offers 1, 2, 3, 5 and 7. The camera shows both fighters before the first round (Space skips it). A round ends when somebody falls. After 90 seconds the hunger comes: both lose health, faster and faster, until the round is decided. If both fall at once, nobody gets the round. Then the results show who dealt what, and you can go straight into a rematch.

## The fighters

| Fighter | Plays like |
|---|---|
| Orrek | Quick sword fighter with a piercing lance and a dash that can't be hit. |
| Holgrun | Slow, tough axe fighter whose slam and charge stun. |
| Strafe | Shooter with an AK-47, a grenade, a flash and a molotov. His ultimate swaps the rifle for an AWP with five shots. Press Space again just as he lands to chain leaps; every well-timed hop is faster than the last, up to six. |
| Grudge | Rage brawler with a sawed-off shotgun and a knife. Dealing damage fills his rage meter. A full meter makes him run and reload faster and upgrades every ability for about six seconds, and only then can he use his ultimate, a leap that finishes off anyone it leaves with little health. |
| Tack | Builder with seven weapons. Puts up walls, traps and spring pads, patches himself up and opens crates for loot. |
| Hask | Night warden with a pistol and a searchlight. Whoever stands in his light stays marked. Then he turns into the Hush, a wolf that finds marked opponents anywhere and hurts them more. |
| Orsin Vale | Card duelist. Fights with thrown cards while the monsters, traps and spells that his deck deals him do the rest. His ultimate calls a boss. |

Grudge's abilities:

| Ability | What it does | At full rage |
|---|---|---|
| Sawed-off (left click) | A fan of six pellets. Two shells, then he reloads by himself. | Eight pellets, faster reload |
| Barbed Knife (1) | A thrown knife that leaves a bleeding wound. Up to three wounds add up. | Three knives in a fan |
| Grit (2) | A third of the damage he takes arrives late, shown dark on his health bar. Grit wipes most of it away and shoves enemies back. | Wipes all of it away |
| Carve (Space) | A dash that cuts whoever he passes. | A shadow repeats the cut |
| Settle the Score (R) | Only at full rage: leaps to the pointer and slams down. Anyone left with a fifth of their health or less dies. | |

Tack's abilities:

| Ability | What it does |
|---|---|
| Seven weapons (left click) | Brad pistol, Longspan rifle, Stitcher SMG, Twin Joist shotgun, Plumbline sniper, Wrecker launcher and Splitter maul. Each has its own magazine. |
| Nail Bloom (1) | A nail grenade. |
| Build (2) | Wall, window, doorway, floor, ramp or roof on a grid. Walls stop shots and sight until they are shot down, a window lets both through, a floor makes him faster and a ramp stronger while he stands on it, and a roof hides him below it. |
| Pocket (3) | Guard Bottle (a shield), Bandages (health), Smoke Can, Floor Teeth (a trap) or a Spring Pad that throws him ahead. |
| Crate (R) | The next of three crates with loot to pick up: a weapon with more punch for a while, stone or steel for stronger walls, ammunition, healing. |
| Dodge roll (Space) | A quick roll. |

Hask's abilities, and what they are while he is the Hush:

| Key | Hask | The Hush |
|---|---|---|
| Left click | Pistol | Claws |
| 1 | A heavy claw | A long leap that crashes down |
| 2 | Trail camera: lights up opponents who come near and shows them to you | Listen: the screen goes dark, but you see every sound, even behind walls |
| 3 | Lights up all his cameras at once | Howl: slows opponents and makes him faster |
| Space | Dodge | Slip away |
| R | Hush form: turns into the wolf for 12 seconds | Turn back |

Orsin's abilities:

| Ability | What it does |
|---|---|
| Card throw (left click) | A spinning card. |
| Giant card (1) | A card the size of a door that slams down. |
| Monster card (2) | Calls the monster that was dealt: Ashmoth, Bellwarden, Briar Stag or Cairn Tortoise. While a Briar Stag stands, he can give it up for the much stronger Cathedral Stag. |
| Trap or spell card (3) | Jaw of Debts, Hanging Verdict and Mirror Grave wait for opponents or throw shots back. Ember Writ burns the ground, Ninefold Blades circle him, Borrowed Hour makes his cooldowns shorter. |
| Boss card (R) | The Ossuary Regent, Solenne or Vhal fights for him for a while. |
| Leap (Space) | A leap with his coat spread out. |

Look away from a flash and it blinds you for a much shorter time.

Tall walls, pillars and boulders block sight. You can't see an opponent, their attacks or their health bar behind one, and the bot can't see you either. Low walls and braziers don't hide anything.
You can't hear an opponent you can't see either. Everything else comes from the left or right and gets quieter with distance.

## Play online

Online matches are one against one and go through Steam lobbies.

1. Start Steam, sign in, then start the game. `steam_api64.dll` has to be next to `voracity.exe`.
2. Choose "Online duel" in the main menu.
3. Host a game for everyone or only for friends, or join one from the list. A host can invite friends who are online. They see the invitation in the game and accept it with J.
4. In the lobby, choose your fighter and press "Ready up". The host sets how many rounds win the match. It starts when both are ready.

While nobody has joined, you can go on practising. The lobby screen comes back when somebody does.

- Both players need the same version of the game. The list shows "Other version" for the rest.
- The game uses Steam's public test id (480) until it has its own, so Steam shows it as "Spacewar". For the same reason an invitation can't start the game: the friend has to have it open already.
- The connection goes through Steam's relays. Nobody has to open a port, and players don't see each other's IP address.
- The other PC hears about your moves a moment later. The game guesses in between and corrects itself, so your own fighter always answers at once.

Without Steam, two PCs in the same network can play with `voracity --host 27965` on one and `voracity --join ADDRESS` on the other.

`steam_api64.dll` belongs to Valve and isn't part of this repository. It comes with the Steamworks SDK (1.65) in `redistributable_bin\win64`. Put it next to this README, and the build copies it to the game. Building needs nothing else from the SDK.

## Build

You need CMake 3.21 or later and a C++20 compiler. The libraries are in `third_party`, and the shaders are already compiled, so no Vulkan SDK is needed.

    cmake -S . -B build
    cmake --build build --config Release

With Visual Studio the game ends up in `build\src\app\Release`. Run the gameplay tests with `ctest --test-dir build -C Release`.

## Add a character

Put a model in `assets/models` and copy `assets/characters/hero.json` under a new name. The JSON sets health, speed, colours, animation clips and three to six abilities. Each ability is a list of timed effects: `melee_cone`, `projectile`, `dash`, `area_burst`, `lob` (grenades, flashes and fire) or `swap_weapon`. `strafe.json` shows them all. `grudge.json` shows a rage meter, abilities that change at full rage, a gun that reloads, bleeding and delayed damage. Characters built from these need no C++. The game loads every JSON file in that folder, and C steps through them. `DESIGN.md` has the model requirements.

A character with more than seven animations also gets a file in `assets/kits`, named after its id. It says which clip plays when, what is in its hands, and how its walls, traps and spells look. `tack.json` shows weapons to choose from, walls, traps, chests with loot and pads. `hask.json` and `hush.json` show a light, cameras and a second form. `orsin.json` shows cards that are dealt, monsters and bosses. `DESIGN.md` explains all of it.

`python tools/import_models.py ART_FOLDER` turns the original art of Tack, Hask and Orsin into the smaller files in `assets/models`, following `tools/character_models.json`. It needs Pillow.

`assets/ui/roster.json` holds what the menu says about a character: title, role, a few sentences, four ratings and a line for every ability. Without an entry the game shows the name and the names of the abilities. `face` says what the portrait shows; `voracity --portraits assets/ui/portraits` takes all of them again.

To look at one character, start the game with `--character tack --versus orsin --zoom 2`. `--zoom` goes from 1 to 6. Options like these skip the menu; `--menu` brings it back, and `--rounds 3` or `--level hard` starts a match against the bot.

## Change the arena

The fights take place in Knellwater, an abbey that sank into its lake. Its bell lies cracked where the tower dropped it, in the middle of the map.
Around it are a chapel without a roof (north-west), a cloister with a pool (north-east), a boat quay (south-west) and a graveyard (south-east).
Every wall has a twin on the other side of the bell, so both players start with the same map. Canals stop fighters but not shots.

Scripts make the whole map from nothing: textures, models, ground, sky and layout. The plan is in `tools/knellwater/build.py`. To change it:

    pip install numpy scipy pillow shapely trimesh embreex
    python tools/knellwater/textures.py assets/models/tex      # about a minute, only after a change to the textures
    python tools/knellwater/sky.py assets/env/knellwater.hdr   # only after a change to the sky
    python tools/knellwater/build.py .                         # half a minute

`map_view`, built next to the game, takes pictures of chosen places without playing.

`assets/arena/knellwater.json` is what the game reads: walls, props, lights and the `look` (sun, sky, mist, water). A wall hides fighters when its `height` is 1.8 m or more. `core` is the share of the collision size that is that tall, because a pillar is thinner than its base. The older, smaller arena is `ruins.json`. The game falls back to it if Knellwater is missing.

After changing a file in `shaders`, run `python tools/build_shaders.py`. That one step needs `glslangValidator` from the Vulkan SDK.

## Change the sounds

`assets/sounds/sounds.json` has two lists. `sounds` names each sound with its recordings (.ogg, 48 kHz), loudness, reach and how many may play at once. `cues` says what plays when something happens: `fire.buckshot`, `hit.rend_slash`, `step.orrek`. The second half is the ability, effect or fighter in the character's JSON. If there is no cue for `hit.bullet_ak`, the game takes `hit.bullet`, then `hit`. So a new character is never silent, and it gets sounds of its own by adding cues here. `voracity --log` prints every cue as it happens, with `(none)` where a sound is missing.

`tools/make_sounds.py` made the files from the recordings listed in `assets/CREDITS.md`. It needs Python with numpy, scipy and soundfile. The sounds of the menus and the match are calculated by `tools/make_menu_sounds.py`, which needs numpy, scipy and ffmpeg.

## Guesses to confirm

Nobody has decided these yet. Each one is a guess.

| Guess | Chosen for now |
|---|---|
| Online | One against one first. Bigger modes can come later. |
| Platform | Windows PC first, with mouse and keyboard. No gamepad. |
| Match format | One against one, first to 3 rounds, a round ends on a kill, no lanes, minions, items or shrinking zone. |
| Round clock | After 90 seconds both fighters lose health until one falls. The numbers are `kRoundLimit` in `sim.h` and `Ops::hunger`. |
| Look of the menus | Black, bone and brass with a fang as the sign of the game. |
| Fighters' titles and stories | Made up for the menu, in `assets/ui/roster.json`. |
| Controls | Direct WASD movement, not click to move. |
| Abilities | Basic attack, a dash and one to three skills per character, and an ultimate for some. |
| Fog of war | Only tall cover hides things. There is no limit on how far you can see. |
| Sound | Real recordings, and a dark drone behind the menus. No music in the fight yet. An opponent hidden by the fog of war is silent too. |
| Art style | Realistic models in a ruined courtyard at dusk. |
| Fighters | Names, abilities and numbers are made up. The models of Orrek, Holgrun, Strafe and Grudge are free Sketchfab models, so other games may use them too. Tack, Hask, the Hush and Orsin Vale were made for this game. |
| Build tools | CMake, with all libraries kept in the project. |

## Credits

The models of Orrek, Holgrun, Strafe and Grudge are CC BY 4.0, so `assets/CREDITS.md` must ship with the game.
