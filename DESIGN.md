# voracity: architecture

Top-down 3D arena brawler. C++20, Vulkan 1.3 (dynamic rendering, sync2), GLFW, no engine.
Primary platform Windows 10/11 x64; Linux is also built (used for automated checks).

- `src/sim`    pure C++ gameplay library `vor_sim`. No rendering or windowing includes. Deterministic fixed 60 Hz step.
- `src/render` library `vor_render`. Vulkan only. Knows nothing of gameplay.
- `src/app`    executable `voracity`: window, input, camera, HUD, turning sim state into a render scene.
- `assets/characters/*.json` everything that makes a character: stats, model, clips, abilities.
- `assets/kits/<character id>.json` how a character with a richer set of animations moves and what it shows. Optional.
- `assets/arena/*.json` arena layout: walls, props, spawn points, lights.
- `third_party` vendored source (glfw, volk, vulkan-headers, vma, glm, cgltf, stb, json). No downloads at build time.

Conventions: metres, seconds, radians. glTF space: +Y up, right-handed. Ground is y=0. A sim `vec2 (x,y)` is
world `(x, 0, y)`. Facing angle `a` looks along `(sin a, cos a)` in (x,z); models face +Z at angle 0, feet at origin.
glm with GLM_FORCE_DEPTH_ZERO_TO_ONE. C++ warnings clean with -Wall -Wextra. No exceptions across library borders.

Asset contract: `.glb`, metres, +Y up, facing +Z, feet at origin, PBR metallic-roughness, embedded PNG/JPG textures,
max 4 bone weights, max 128 joints per skin. Character clips: idle, run, attack, dash, cast, hit, death (missing ones fall back to idle).
Every third-party model is listed in `assets/CREDITS.md` with title, author, source URL and licence.

## Characters with a kit

The simulation knows fighters, abilities, weapons and forms. Everything else in a kit is for show and stays in `src/app`:

- `Kit` (`kit.h`) reads the JSON. Unknown keys and names are errors, models or clips that don't exist are logged and left out.
- `Actor` (`actor.h`) plays one fighter: legs, upper body, a full-body move on top, turning the torso towards the aim, things in the hands.
  It answers with cues (a prop appears, something is thrown, a weapon changes, it becomes someone else), which `Game` carries out.
- `Props` (`props.h`) holds what moves leave in the world. Each kind has steps with a clip, a time, a speed and so on. Nothing here blocks or hurts;
  when that is wanted, a prop's place in `Props::spawn` is where the simulation has to take over.

| Part of a kit | What it says |
|---|---|
| `stances` | Idle and run clips per way of holding something. Four runs (forward, left, back, right) make a character strafe. `strides` are metres per loop, so feet don't slide at any speed. |
| `upper`, `torso`, `hand` | Where the upper body starts, which joints turn to the aim, and the node that holds things. |
| `weapons` | In the order of the simulation: abilities[0] first, then `loadout` in the character file. |
| `abilities` | The move for each ability id. `strike` is when it lands in the clip; the clip is shifted so that this meets the first effect. |
| `actions` | Moves the player picks with E. `group` puts them in the groups of C. |
| `props` | What moves can leave behind. `under` puts a second model below, `fills` replaces what stands in the same place, `limit` is how many may stand. |
| `enter`, `arrive`, `swap`, `hit`, `stunned`, `death`, `win` | Moves for these moments. |

A move's times (`at`, `from`, `strike`) are seconds into its clips. `World::setWeapon` and `World::changeForm` are the only calls from a kit into the simulation.

Rendering for them: an instance can play any number of masked clip layers, ride on a node of another instance, hide nodes, and thin out where it hides the player (`Instance`).
`FrameScene::hearing` switches to the wolf's hearing: a faint outline of the surroundings that an echo sweeps over, and a rough smudge for every sound, gold for enemies who have been lit. It never shows an exact model.

Models are read on another thread (`Renderer::fetch`) and handed to the GPU a few milliseconds' worth per frame (`Content::proceed`), so choosing a character doesn't stop the game.
