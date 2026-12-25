# voracity: architecture

Top-down 3D arena brawler. C++20, Vulkan 1.3 (dynamic rendering, sync2), GLFW, no engine.
Primary platform Windows 10/11 x64; Linux is also built (used for automated checks).

- `src/sim`    pure C++ gameplay library `vor_sim`. No rendering or windowing includes. Deterministic fixed 60 Hz step.
- `src/net`    library `vor_net`: Steam lobbies, connection, lobby for two, and keeping two worlds the same. Knows the sim, nothing of the app.
- `src/render` library `vor_render`. Vulkan only. Knows nothing of gameplay.
- `src/audio`  library `vor_audio`: the sound device, the mixer, loading and playing cues. Knows nothing of the sim or the app.
- `src/app`    executable `voracity`: window, input, camera, HUD, turning sim state into a render scene.
- `assets/characters/*.json` everything that makes a character: stats, model, clips, abilities.
- `assets/arena/*.json` arena layout: walls, props, spawn points, lights.
- `assets/sounds/sounds.json` which recordings there are, and what plays when. See README.md.
- `third_party` vendored source (miniaudio, glfw, volk, vulkan-headers, vma, glm, cgltf, stb, json). No downloads at build time.

Conventions: metres, seconds, radians. glTF space: +Y up, right-handed. Ground is y=0. A sim `vec2 (x,y)` is
world `(x, 0, y)`. Facing angle `a` looks along `(sin a, cos a)` in (x,z); models face +Z at angle 0, feet at origin.
glm with GLM_FORCE_DEPTH_ZERO_TO_ONE. C++ warnings clean with -Wall -Wextra. No exceptions across library borders.

Asset contract: `.glb`, metres, +Y up, facing +Z, feet at origin, PBR metallic-roughness, embedded PNG/JPG textures,
max 4 bone weights, max 128 joints per skin. Character clips: idle, run, attack, dash, cast, hit, death (missing ones fall back to idle).
Fighters always face the aim. The legs turn towards the run on their own and the joints between hips and head turn the upper body
back, so name them `waist`, `spine` or `chest` (any prefix or number), the head or neck `head`/`neck`, and the upper legs `thigh` or `upleg`.
For a character with `rage`, the emissive map is what glows with it: the game multiplies it by the meter, so paint it at full strength.
Pictures for icons, the rage meter and effects share one image in the renderer (`loadPicture`), in cells of 128 pixels.
Every third-party model is listed in `assets/CREDITS.md` with title, author, source URL and licence.

## Sound

`Sounds` (app) turns events and the state of the fighters into cues, `Audio` turns cues into voices, `Mixer` mixes them. The device calls
the mixer on its own thread; orders reach it through a ring without locks, so the game never waits for the sound or the other way round.

- **Only what is shown is heard.** `Game::handle` passes every event on exactly once, online too. Never play a sound from `src/sim`, and
  never decide anything in the fight by a sound. Steps, reloads and loops come from the fighters' state in `Sounds::frame`.
- **Fog of war counts.** An event of an opponent who can't be seen makes no sound, or it would give the place away.
- **Loudness.** Files are levelled to -16 dB (gun shots and blasts -13, loops -24) and cue and sound volumes set the mix from there.
  A limiter keeps the sum below -1 dB. It should hardly work: `--sound-out` prints how far it had to go down.
- **Checks.** `voracity --script a.txt --sound-out fight.wav` writes what would have been heard. The `audio` tests fail when a character
  has an ability without a sound, or when a file is missing or never played.

## Online play

Two players, one world on each PC. `Session` (lobby, messages) runs a `Rollback` (the match) over a `Channel` (reliable and quick
messages) over a `Transport` (Steam relay, or UDP in the local network). Only commands travel: 7 bytes per step and player.

- **Same steps, same world.** `World::step(inputs, count)` must give the same bits on both PCs. In `src/sim` use `sinOf`, `cosOf`,
  `atan2Of`, `asinOf` from `trig.h` instead of the C library, no `exp` or `pow`, no global state, no iteration over unordered containers,
  and random numbers only from the world's own generator. Plain arithmetic and `sqrt` are exact everywhere.
- **Every field counts.** Whatever a step reads or writes must be in the field lists of `state.cpp`, or checksums and saved worlds miss it.
- **Guess, then correct.** The opponent's last command is repeated until the real one arrives. If the guess was wrong, `Rollback` goes
  back to that step and plays forward again, up to 24 steps (0.4 s). After that the game waits. Your own command counts one step late.
- **Events are shown once.** Take events only from `Rollback::step` and `Rollback::correct`, never from the world of an online match,
  because steps are played several times. Deaths, won rounds and executions arrive only when they are certain.
- **The world can change between frames.** Don't keep pointers into it. `FighterView::off` lets the picture glide over a correction.
- **Checks.** Every 30 steps both compare a checksum. If they differ, the host's world is sent over.
- **Versions.** `versionOf` hashes the JSON files and a few bot fights. Players with different hashes can't join each other. Raise
  `kProtocol` in `session.cpp` when messages change.
- **Steam** is loaded at run time through its flat C interface (`steam.cpp`), so there is no SDK in this repository. Never add SDK files.

Two scripted games on one PC: `voracity --real-time --host 27965 --script a.txt` and `voracity --real-time --join 127.0.0.1 --script b.txt`.
