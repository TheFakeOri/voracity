# voracity

A top-down 3D arena brawler in C++20 and Vulkan 1.3. This is the first playable version: one arena, five fighters, a training dummy and a bot.

## Play

Run `voracity.exe` in this folder. It needs Windows 10 or 11 (64-bit) and a graphics driver with Vulkan 1.3. Nothing has to be installed.

| Control | Action |
|---|---|
| WASD or arrow keys | Move |
| Mouse | Aim |
| Left click | Basic attack |
| Right click or Q | Skill |
| Space or Shift | Dash |
| 1 – 6 | Play as Orrek, Holgrun, Hask, the Hush, Orsin Vale or Tack |
| F | Next weapon (Tack) |
| E | Do the action shown in the lower right corner |
| Mouse wheel or Z / X | Choose another action |
| C | Next group of actions |
| G | Reload |
| Tab | Switch between the training dummy and the bot |
| R | Restart |
| Esc / F11 / F3 | Menu / fullscreen / frame time |

The game starts against the dummy. Another character's models load while the game goes on; the switch happens as soon as they are there.

## The fighters

| Fighter | In a fight | Actions (E) |
|---|---|---|
| Orrek, Holgrun | The two from the first version | None |
| Tack, builder | Seven weapons, a grenade, a dodge roll | Bandages, Guard Bottle, Smoke Can, Floor Teeth, Spring Pad, 18 build pieces, three caches with loot to pick up |
| Hask, night warden | Searchlight, pistol, a claw, a dodge | Turn into the Hush, trail cameras |
| The Hush, his wolf form | Claws, a launch, slipping away | Listen (a dark view of sounds only), howl, turn back |
| Orsin Vale, card duelist | Card throws, a giant card, a leap | Five monsters, three traps, three spells, three bosses, draw, draft, shuffle, bow |

What E does is for show so far. Walls, monsters, traps, items and light have their models, animations and effects, but they don't block, hurt or heal anybody, and nothing costs anything. The abilities of the new fighters deal damage like those of the first two, with made-up numbers.

Tall walls, pillars and boulders block sight. You can't see an opponent, their attacks or their health bar behind one, and the bot can't see you either. Low walls and braziers don't hide anything.

## Build

You need CMake 3.21 or later and a C++20 compiler. The libraries are in `third_party`, and the shaders are already compiled, so no Vulkan SDK is needed.

    cmake -S . -B build
    cmake --build build --config Release

With Visual Studio the game ends up in `build\src\app\Release`. Run the gameplay tests with `ctest --test-dir build -C Release`.

## Add a character

Put a model in `assets/models` and copy `assets/characters/hero.json` under a new name. The JSON sets health, speed, colours, animation clips and three abilities. Each ability is a list of timed effects: `melee_cone`, `projectile`, `dash` or `area_burst`. Characters built from these need no C++. The game loads every JSON file in that folder, and the number keys pick them in order. `DESIGN.md` has the model requirements.

A character with more than seven animations also gets a file in `assets/kits`, named after its id. It says which clip plays when, what is in its hands, and what its actions leave in the world. `DESIGN.md` explains it.

`python tools/import_models.py ART_FOLDER` turns the original art of Tack, Hask and Orsin into the smaller files in `assets/models`, following `tools/character_models.json`. It needs Pillow.

To look at one character, start the game with `--character tack --versus orsin --zoom 2`. `--zoom` goes from 1 to 6.

## Change the arena

`assets/arena/ruins.json` holds the walls, props and lights. A wall hides fighters when its `height` is 1.8 m or more. `core` is the share of the collision size that is that tall, because a pillar is thinner than its base.

After changing a file in `shaders`, run `python tools/build_shaders.py`. That one step needs `glslangValidator` from the Vulkan SDK.

## Guesses to confirm

Nobody has decided these yet. Each one is a guess.

| Guess | Chosen for now |
|---|---|
| Players | Single player against a dummy or a bot. Online play would change the most, so decide it early. |
| Platform | Windows PC first, with mouse and keyboard. No gamepad. |
| Match format | One against one, a round ends on a kill, no lanes, minions, items or shrinking zone. |
| Controls | Direct WASD movement, not click to move. |
| Abilities | Basic attack, one skill and a dash per character. |
| Fog of war | Only tall cover hides things. There is no limit on how far you can see. |
| Art style | Realistic models in a ruined courtyard at dusk. |
| Fighters | Names, abilities and numbers are made up. The models of Orrek and Holgrun are free Sketchfab models, so other games may use them too. Tack, Hask, the Hush and Orsin Vale were made for this game. |
| Build tools | CMake, with all libraries kept in the project. |

## Credits

The models of Orrek and Holgrun are CC BY 4.0, so `assets/CREDITS.md` must ship with the game.
