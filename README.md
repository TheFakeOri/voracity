# voracity

A top-down 3D arena brawler in C++20 and Vulkan 1.3. This is the first playable version: one arena, four fighters, a training dummy, a bot, and online duels through Steam.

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
| C / X | Next character / next opponent |
| Tab | Switch between the training dummy and the bot |
| Backspace | Restart |
| Esc / F11 / F3 | Menu / fullscreen / frame time |
| M | Sound on or off. The volume is in the menu |

The game starts against the dummy.

| Fighter | Plays like |
|---|---|
| Orrek | Quick sword fighter with a piercing lance and a dash that can't be hit. |
| Holgrun | Slow, tough axe fighter whose slam and charge stun. |
| Strafe | Shooter with an AK-47, a grenade, a flash and a molotov. His ultimate swaps the rifle for an AWP with five shots. Press Space again just as he lands to chain leaps; every well-timed hop is faster than the last, up to six. |
| Grudge | Rage brawler with a sawed-off shotgun and a knife. Dealing damage fills his rage meter. A full meter makes him run and reload faster and upgrades every ability for about six seconds, and only then can he use his ultimate, a leap that finishes off anyone it leaves with little health. |

Grudge's abilities:

| Ability | What it does | At full rage |
|---|---|---|
| Sawed-off (left click) | A fan of six pellets. Two shells, then he reloads by himself. | Eight pellets, faster reload |
| Barbed Knife (1) | A thrown knife that leaves a bleeding wound. Up to three wounds add up. | Three knives in a fan |
| Grit (2) | A third of the damage he takes arrives late, shown dark on his health bar. Grit wipes most of it away and shoves enemies back. | Wipes all of it away |
| Carve (Space) | A dash that cuts whoever he passes. | A shadow repeats the cut |
| Settle the Score (R) | Only at full rage: leaps to the pointer and slams down. Anyone left with a fifth of their health or less dies. | |

Look away from a flash and it blinds you for a much shorter time.

Tall walls, pillars and boulders block sight. You can't see an opponent, their attacks or their health bar behind one, and the bot can't see you either. Low walls and braziers don't hide anything.
You can't hear an opponent you can't see either. Everything else comes from the left or right and gets quieter with distance.

## Play online

Online matches are one against one and go through Steam lobbies.

1. Start Steam, sign in, then start the game. `steam_api64.dll` has to be next to `voracity.exe`.
2. Press Esc and choose "Play online".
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

## Change the arena

`assets/arena/ruins.json` holds the walls, props and lights. A wall hides fighters when its `height` is 1.8 m or more. `core` is the share of the collision size that is that tall, because a pillar is thinner than its base.

After changing a file in `shaders`, run `python tools/build_shaders.py`. That one step needs `glslangValidator` from the Vulkan SDK.

## Change the sounds

`assets/sounds/sounds.json` has two lists. `sounds` names each sound with its recordings (.ogg, 48 kHz), loudness, reach and how many may play at once. `cues` says what plays when something happens: `fire.buckshot`, `hit.rend_slash`, `step.orrek`. The second half is the ability, effect or fighter in the character's JSON. If there is no cue for `hit.bullet_ak`, the game takes `hit.bullet`, then `hit`. So a new character is never silent, and it gets sounds of its own by adding cues here. `voracity --log` prints every cue as it happens, with `(none)` where a sound is missing.

`tools/make_sounds.py` made the files from the recordings listed in `assets/CREDITS.md`. It needs Python with numpy, scipy and soundfile.

## Guesses to confirm

Nobody has decided these yet. Each one is a guess.

| Guess | Chosen for now |
|---|---|
| Online | One against one first. Bigger modes can come later. |
| Platform | Windows PC first, with mouse and keyboard. No gamepad. |
| Match format | One against one, a round ends on a kill, no lanes, minions, items or shrinking zone. |
| Controls | Direct WASD movement, not click to move. |
| Abilities | Basic attack, a dash and one to three skills per character, and an ultimate for some. |
| Fog of war | Only tall cover hides things. There is no limit on how far you can see. |
| Sound | Real recordings, no music yet. An opponent hidden by the fog of war is silent too. |
| Art style | Realistic models in a ruined courtyard at dusk. |
| Fighters | Names, abilities and numbers are made up. The models are free Sketchfab models, so other games may use them too. |
| Build tools | CMake, with all libraries kept in the project. |

## Credits

The fighter models are CC BY 4.0, so `assets/CREDITS.md` must ship with the game.
