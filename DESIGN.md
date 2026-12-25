# voracity: architecture

Top-down 3D arena brawler. C++20, Vulkan 1.3 (dynamic rendering, sync2), GLFW, no engine.
Primary platform Windows 10/11 x64; Linux is also built (used for automated checks).

- `src/sim`    pure C++ gameplay library `vor_sim`. No rendering or windowing includes. Deterministic fixed 60 Hz step.
- `src/render` library `vor_render`. Vulkan only. Knows nothing of gameplay.
- `src/app`    executable `voracity`: window, input, camera, HUD, turning sim state into a render scene.
- `assets/characters/*.json` everything that makes a character: stats, model, clips, abilities.
- `assets/arena/*.json` arena layout: walls, props, spawn points, lights.
- `third_party` vendored source (glfw, volk, vulkan-headers, vma, glm, cgltf, stb, json). No downloads at build time.

Conventions: metres, seconds, radians. glTF space: +Y up, right-handed. Ground is y=0. A sim `vec2 (x,y)` is
world `(x, 0, y)`. Facing angle `a` looks along `(sin a, cos a)` in (x,z); models face +Z at angle 0, feet at origin.
glm with GLM_FORCE_DEPTH_ZERO_TO_ONE. C++ warnings clean with -Wall -Wextra. No exceptions across library borders.

Asset contract: `.glb`, metres, +Y up, facing +Z, feet at origin, PBR metallic-roughness, embedded PNG/JPG textures,
max 4 bone weights, max 128 joints per skin. Character clips: idle, run, attack, dash, cast, hit, death (missing ones fall back to idle).
Every third-party model is listed in `assets/CREDITS.md` with title, author, source URL and licence.
