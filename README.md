# voracity

A top-down 3D arena brawler in C++20 and Vulkan 1.3. This is the first playable version: one arena, two fighters, a training dummy and a bot.

## Play

Run `voracity.exe` in this folder. It needs Windows 10 or 11 (64-bit) and a graphics driver with Vulkan 1.3. Nothing has to be installed.

| Control | Action |
|---|---|
| WASD or arrow keys | Move |
| Mouse | Aim |
| Left click | Basic attack |
| Right click or Q | Skill |
| Space or Shift | Dash |
| 1 / 2 | Play as Orrek or Holgrun |
| Tab | Switch between the training dummy and the bot |
| R | Restart |
| Esc / F11 / F3 | Menu / fullscreen / frame time |

The game starts against the dummy.

Tall walls, pillars and boulders block sight. You can't see an opponent, their attacks or their health bar behind one, and the bot can't see you either. Low walls and braziers don't hide anything.

## Build

You need CMake 3.21 or later and a C++20 compiler. The libraries are in `third_party`, and the shaders are already compiled, so no Vulkan SDK is needed.

    cmake -S . -B build
    cmake --build build --config Release

With Visual Studio the game ends up in `build\src\app\Release`. Run the gameplay tests with `ctest --test-dir build -C Release`.

## Add a character

Put a model in `assets/models` and copy `assets/characters/hero.json` under a new name. The JSON sets health, speed, colours, animation clips and three abilities. Each ability is a list of timed effects: `melee_cone`, `projectile`, `dash` or `area_burst`. Characters built from these need no C++. The game loads every JSON file in that folder, and the menu keys 1 and 2 pick the first two. `DESIGN.md` has the model requirements.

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
| Fighters | Names, abilities and numbers are made up. The two models are free Sketchfab models, so other games may use them too. |
| Build tools | CMake, with all libraries kept in the project. |

## Credits

The two fighter models are CC BY 4.0, so `assets/CREDITS.md` must ship with the game.
