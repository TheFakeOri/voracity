# voracity: architecture

Top-down 3D arena brawler. C++20, Vulkan 1.3 (dynamic rendering, sync2), GLFW, no engine.
Primary platform Windows 10/11 x64; Linux is also built (used for automated checks).

- `src/sim`    pure C++ gameplay library `vor_sim`. No rendering or windowing includes. Deterministic fixed 60 Hz step.
- `src/net`    library `vor_net`: Steam lobbies, connection, lobby for up to six, and keeping all their worlds the same. Knows the sim, nothing of the app.
- `src/render` library `vor_render`. Vulkan only. Knows nothing of gameplay.
- `src/audio`  library `vor_audio`: the sound device, the mixer, loading and playing cues. Knows nothing of the sim or the app.
- `src/app`    executable `voracity`: window, input, camera, HUD, turning sim state into a render scene.
  - `front` title, main menu, choosing fighters, versus, results, the gauntlet and the career. `online_menu` the lobby. `menu` the pause menu. `pages` what they share: settings, controls, lists of abilities.
  - `stage` the 3D scene behind the menus and the camera shots on it. `hud` everything over the fight. `match_stats` counts for the results. `pad_reader` reads the controllers, on Windows in a process of its own that must start before Steam; `gamepad` chooses among what both processes see.
  - `Hud::draw` starts with what belongs to places in the world (names, bars, numbers) and puts everything with a place of its own on a layer above. `HudMode::under` fades the abilities while a fighter the player can see stands behind them; it must never react to one who can't be seen. `HudMode::over` and `beside` do the same for the panel at the top and the picture of a camera.
  - `ui` draws and handles all of them: the palette (`tone`), `Ui` for shapes and text in units of its own, `Focus` for choosing with pointer or keys. Menus are laid out on 1600 x 900 and scaled.
  - `lesson` and `lesson_view` the practice of a fighter, `progress` levels, challenges, colours and titles, `replay` the last blow once more, `bindings` the keys the player has chosen, `middle_view` the prize and the calls on the screen.
- `src/launcher` executable `Play Voracity`, Windows only and on its own: downloads the assets and starts the game. See "The download".
- `assets/ui/roster.json` texts for the menus. `lessons.json` the steps of each practice, `mastery.json` what can be earned. `assets/characters/*.json` everything that makes a character: stats, model, clips, abilities.
- `assets/kits/<character id>.json` how a character with a richer set of animations moves and what it shows. Optional.
- `assets/arena/*.json` arena layout: walls, props, spawn points, lights.
- `assets/sounds/sounds.json` which recordings there are, and what plays when. See README.md.
- `third_party` vendored source (miniaudio, glfw, volk, vulkan-headers, vma, glm, cgltf, stb, json, meshoptimizer). No downloads at build time.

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
Eyelids are joints below the head that the clip `Blink` moves from open to shut. The loader keeps that clip apart from the others (`ModelData::blink`), and `Instance::blink` says how much of it shows. When somebody blinks is only a picture: `blinking()` in `mathx.h` works it out from the time and who it is, and whoever falls shuts their eyes. `tools/make_lids.py` makes the lids.

## Sound

`Sounds` (app) turns events and the state of the fighters into cues, `Audio` turns cues into voices, `Mixer` mixes them. The device calls
the mixer on its own thread; orders reach it through a ring without locks, so the game never waits for the sound or the other way round.

- **Only what is shown is heard.** `Game::handle` passes every event on exactly once, online too. Never play a sound from `src/sim`, and
  never decide anything in the fight by a sound. Steps, reloads and loops come from the fighters' state in `Sounds::frame`.
- **Things can hum.** The cue `lies.ID` plays for as long as a thing with that id lies there and can be seen.
- **Moments** (`moments.cpp`). What no event tells about is heard by comparing a fighter's state with that of the last frame: stunned, slowed, healed, shielded, an ability of the player's that is ready again after 5 s or more,
  their heart when little health is left, a wild creature that starts up. The arena's props say where there is water, a bridge or something that rustles, and `night.ARENA 1`, `2` and so on are heard now and then, from anywhere.
  A new fighter gets all of this for nothing, only `lockin.ID` (being chosen) has to be added. The words for `Sounds::menu` are the cues `menu.*`; the `audio` tests list them all.
- **Fog of war counts.** An event of an opponent who can't be seen makes no sound, or it would give the place away.
- **Music.** Each fighter has a piece in four loops of the same length, `theme.ID_calm`, `_pulse`, `_drive` and `_last`. They play together (`Sounds::play`); only how loud each one is changes, so they never fall out of step.
  In a fight (`Sounds::score`) they follow what the player can see and nothing else: music that grew when somebody hidden comes close would tell where they are. In the menus (`Sounds::menuFrame`, `Front::theme`) the fighter that is looked at is heard, else `theme.menu_*`.
  A fighter without a piece gets `theme.fight_*`, so to take a piece out again delete its lines in sounds.json and its files. One with `theme.ID_menu` alone is only heard in the menus. `triumph.ID` ends a round that was won.
  While somebody's own music plays (`Sounds::music`, Ambrose Pell), all of this is silent.
- **Late sounds.** A sound with `"late": true` in sounds.json is read when it is first asked for (`Audio::ready`, about 0.07 s for 40 s of music) and forgotten a few seconds after its last use. A piece takes 32 MB while it plays. `Clip::users` counts the voices that still have a recording; only at zero may it go.
- **Loudness.** Files are levelled to -16 dB (gun shots and blasts -13, loops -24) and cue and sound volumes set the mix from there.
  A limiter keeps the sum below -1 dB. It should hardly work: `--sound-out` prints how far it had to go down.
  `Audio::levels` sets the three buses (fight, surroundings, menus) as the player wants them, under the volume of everything.
- **Checks.** `voracity --script a.txt --sound-out fight.wav` writes what would have been heard. The `audio` tests fail when a character
  has an ability without a sound, or when a file is missing or never played.

## Keyboard, mouse and controller

- **One place.** Everything arrives in `InputLayer`. Menus ask it for `confirmed()`, `back()`, `readied()` (Y or R, for the one big button of a screen) and `way()`, never for single keys, so they work with every device.
- **Prompts.** Always give `Ui::key` and `hints` the name of the key ("LMB", "1", "Wheel"). While a controller is in use they draw its button instead, see `knobOf` in `ui.cpp`.
  In texts for the player leave out keys, "click" and "wheel". The signs are our own drawings in the game's colours; a PlayStation controller gets plain shapes, stick presses are filled and named (L3, LS), and Nintendo's buttons are shown by their place.
- **One button, one job.** X loads the weapon, or does the one thing that only this fighter can (`Input::grow`); it is never a second button for an ability. A button that changes its meaning while it is down is stale until it is let go (`Game::stale_`): after the shop, when a song begins, or as part of View with A or B.
- **Chosen keys.** The fight goes on asking for the standard keys. `Bindings::translate` turns the input into one in which the chosen keys are the standard ones, and `Ui::key` shows the chosen one wherever a `FightKeys` is in scope. A new key needs a line in the table in `bindings.cpp` and nothing else. A name that starts with "=" is shown as it is.
- **Aim.** `PadAim` turns the right stick into the point on the ground that the mouse would give. The simulation doesn't know which device it comes from. The aim help only
  gets opponents the player can see. An ability with a place of its own starts at a sensible spot (`PadAim::start`), so that a tap is enough, and while its button is held the stick moves
  that spot. The same goes for orders (`Game::proposal`). Buttons under the right thumb hand the left stick over once they are held, see `kSteers`. The mouse has no part in any of this.
- **Checks.** Scripts know `pad rt down`, `stick right 1 0` and `prints shapes`, see `script.h`. The `app_input` test covers presses, dead zones, devices and the aim.

## Online play

Up to six players, one world on each PC. `Session` (lobby, messages) runs a `Rollback` (the match) over a `Channel` (reliable and quick
messages) over a `Transport` (Steam relay, or UDP in the local network). Only commands travel: 7 bytes per step and player.

- **Everybody talks to the host only**, who passes on the commands of the others. So a guest has one connection, and Steam's lobby is only used
  to find each other and to invite.
- **Seats and wishes.** The host owns the list of seats (`Session::seats`) and the rules. A guest sends what it wants (`Wish`: fighter, side,
  ready) and shows it at once; the host's list counts. Changing a rule takes back everybody's "ready" (`edition_`).
- **Bans and picks** (`picking.cpp`) happen in the lobby. The host keeps the turns and the time, the others get them with the rest of the lobby and send only their own choice. If one of those it is about leaves, everybody has to be ready again.
- **Leaving.** The host names a step from which a bot plays the fighter (`World::leaveTo`), the same one for everybody. When the host goes, the match ends.
- **Sides.** `Fighter::team` is below `kTeams` (8). Everyone alone means a team each. `World::places` finds the places to start: two teams face each
  other, more stand in a circle and move on by one place each round.

- **Same steps, same world.** `World::step(inputs, count)` must give the same bits on every PC. In `src/sim` use `sinOf`, `cosOf`,
  `atan2Of`, `asinOf` from `trig.h` instead of the C library, no `exp` or `pow`, no global state, no iteration over unordered containers,
  and random numbers only from the world's own generator. Plain arithmetic and `sqrt` are exact everywhere.
- **Every field counts.** Whatever a step reads or writes must be in the field lists of `state.cpp`, or checksums and saved worlds miss it.
- **Guess, then correct.** The last command of each other player is repeated until the real one arrives. If the guess was wrong, `Rollback` goes
  back to that step and plays forward again, up to 24 steps (0.4 s). After that the game waits. Your own command counts one step late.
- **Events are shown once.** Take events only from `Rollback::step` and `Rollback::correct`, never from the world of an online match,
  because steps are played several times. Deaths, won rounds and executions arrive only when they are certain.
- **The world can change between frames.** Don't keep pointers into it. `FighterView::off` lets the picture glide over a correction.
- **Checks.** Every 30 steps everybody compares a checksum with the host. If they differ, the host's world is sent over.
- **Versions.** `versionOf` hashes the JSON files and a few bot fights. Players with different hashes can't join each other. Raise
  `kProtocol` in `session.cpp` when messages change.
- **Steam** is loaded at run time through its flat C interface (`steam.cpp`), so there is no SDK in this repository. Never add SDK files.

Two scripted games on one PC: `voracity --real-time --host 27965 --script a.txt` and `voracity --real-time --join 127.0.0.1 --script b.txt`.

On the screen, more than two fighters are a crowd: `Hud::crowd` instead of `Hud::score`, `Front::drawTable` instead of `drawDuel`, and the camera shows
the whole arena before the first round. `Game::nameOf` and `Game::toneOf` give everybody's name and colour: blue is you, teal is your team, red is everybody else.

## The look of a map

An arena's optional `look` block sets sun, sky, fog and water (`LookDef` in `sim.h`, turned into an `Environment` by `placeLight` in `look.h`). None of it affects the fight.

- **Cover picture.** One picture lies over the whole map: red is moss, green is damp and puddles, blue is mist, alpha is how much open sky a place sees.
  `forward.frag` grows moss, stains and puddles on everything from it, so a wall and the ground below it match. A vertex colour's alpha says how much a surface takes on.
- **Shared textures.** Models may point to pictures outside their file (`../tex/stone_base.jpg`). Each is loaded once.
- **Water.** A material named `water` is drawn with waves, depth and reflection. One named `glass` colours the sunlight that falls through it.
- **Air.** `air.frag` walks through the air at half resolution and gathers sunlight between shadows, mist and the glow of lamps.
- **Reach.** A prop with `"reach": 42` is not drawn further than that many metres from the camera. Knellwater gives it to grass, leaves and small stones.
- **Chart.** `look.chart` is the picture for the small map (`Hud::chart`); `chart()` in `tools/knellwater/build.py` draws it from the same plan as the walls.
- **Props** may have `"shadow": false`, and `"thin": true` turns them see-through when a fighter is behind them.
- **Fires.** A light with `flicker` and a radius of 6 m or more is a brazier with flames and sound. Smaller ones are candles.

## Practice, mastery and the replay

- **Nothing in the simulation knows of them.** A practice step or a challenge names an event of the world ("hit with the ultimate", "a song has ended with this much"), and `LessonStep::counts` looks for it. `app_lessons` lets bots fight until every step and every challenge has happened at least once, so a changed ability that makes one impossible fails there.
- **The replay is played, not filmed.** `Tape` keeps the world as it was at some moments and all commands since. A second `Game` starts from one of them and runs the same steps again, seen by whoever struck the last blow. It works online too, because by then all commands are known to everybody. The rest between two rounds is longer online (`World::rest`), so that nobody has to wait for the replay.
- **Colours** are a dye in `Instance::dye`: the shader recolours clothes and metal and leaves what looks like skin or leather. What somebody wears online is in their seat of the lobby and never reaches the world.
- **The prize and calls between teammates** are part of the simulation (`prize.cpp`), as bots go for them. Calls are two values of `Input::order`.

## What the player is told

- **`MatchStats` listens to events only**, so it works online and in a replay. A `Source` says where damage came from: whose ability, which item, which wild creature, or the hunger. What a called creature does counts for the ability that called it. `Recap` is what hit the player in the last eight seconds. `Rewritten` with `pick` 1 takes a death back, with the kill and the recap.
- **Colours of the sides** (`tone::kOwn`, `kFoe`, `kMate`) can be changed in the settings, see `sides()`. Never write one of them into a constant. Where everybody is alone, `foeTone(n)` gives each opponent a colour, the same in the fight, in the scores and in the results.
- **The gauntlet** is a row of ordinary matches of one round (`Gauntlet` in `front.h`). `World::resume` makes the draft begin where the last fight ended (`ahead_`) and lets the bots catch up with items of their own. Nothing else in the simulation knows of it.
- **The career** (`Progress::past`) keeps the last 60 matches in `progress.json`. Totals come from the numbers by fighter, which were there before.
- **A new fighter** needs a line `against` in `roster.json`: one tip for whoever fights them. `app_lessons` looks for it.

## Characters with more to them

Everything that decides a fight is in the simulation and in `assets/characters`. The parts beyond plain abilities:

- **Choices.** An ability in the JSON may be a list. The wheel turns through the choices of the slot whose key is held, or through the weapons.
  `onRelease` abilities start when the key is let go, so that the player can aim them (`World::spot`).
  A cast keeps the choice it began with (`castPick`), whatever is in hand by then. `charges` saves up uses, `shells` is a magazine per weapon.
- **Ammo.** `shells` in the JSON is the plain number; `World::ammo` is the most a fighter's weapon holds with items (`Stats::ammo`, rounded up, at most `kMostAmmo`) and `World::reloadTime` how long filling it takes. Always ask those two, never `shells` itself.
  A cast costs one shell. With `perShot` every projectile of the cast costs one, and the burst ends where the magazine does. `load()` in `world.cpp` reloads by itself, and stands still while another weapon is in hand (`swapped`). When items change the number, `Ops::fill` fills up.
  Whose attack needs none may have `"ammo": true` on one ability with `charges` instead (`CharacterDef::rockets`, Fulmar): `World::charges` is the most of them with items, each comes back after the cooldown, and the counter shows those. Always ask `World::charges`, never `charges` itself.
  `World::suits` keeps items with `ammo` away from the draft and the bots of fighters without a gun; the shop sells them anyway, with a note. `Hud::ammo` draws the counter, for Orsin above his cards. A clip for the magazine needs a bone of its own, such as `weapon_ak_mag`.
- **Heat** (`AbilityDef::Heat`, Fulmar's guns) is the other way to limit an attack without ammo. `burst`: seconds of firing without a pause until `Fighter::heat` is 1; then it is `seized` and doesn't fire until it is cold again, which takes `seize` seconds (`World::wait` tells how long). Left alone for `rest` seconds before that, it cools down within `cool`. Heat counts the time and not the shots, so a higher rate of fire is all gain.
- **Things** (`ThingDef`, `Thing`, `things.cpp`): walls, traps, cameras, chests, loot, smoke, spells that stay. A thing arms, waits for its trigger, fires its
  effects, can be shot to pieces and wears off. A thing with `loot` throws other things out: after arming, or, if it has a `trigger`, once somebody who
  looks for such things has opened it (`World::opens`). An entry of `loot` may be a list, of which one is picked. Walls of things are in `World::built()`; ask `World::ground()` for the arena with them.
- **Finds.** An ability with `found` isn't there until somebody picks it up: a thing with an `aid` effect whose `what` names the ability puts it into `Fighter::bag`.
  A weapon is found once and keeps its rarity, which `finds.damage` turns into damage. Of anything else `found` can be carried, and each use takes one. Ask `World::owns`.
  `finds` in the character's JSON lets chests turn up at random places (`Ops::stock`). `odds` of a chest are the chances for common, rare, epic and mythic weapons.
  `anywhere` places something at a random reachable spot. The bag is emptied every round.
- **Rifts** (`glide.cpp`, `GlideDef`, app `rift.cpp`). An ultimate with a `rift` effect takes its fighter out of the world for `glide.inside` seconds and lets them out
  `glide.height` metres above it. While `Fighter::height` is over 0, `Ops::glide` moves them instead of `control`: the move keys steer, without them they make for the pointer, and the held attack dives.
  Above `kHigh` nothing hits them, no wall stops them, and they and everybody else see each other, except that whoever plays in the dark still needs light to see them. `Fighter::aloft()` covers both the rift and the flight. They always come down on free ground.
  `ViewCamera::climb` shows the whole arena from the top (`whole`, for any shape of window) and closes in on the way down. Because the view changes under the pointer,
  the place that was pointed at stays the goal until the pointer moves (`Game::goal_`). `Camera::passing` keeps this short look from lowering the resolution of slow graphics cards.
- **Decks** (`cards.cpp`, `DeckDef`). Every card is an ability with a number of its own, slot * `kCarried` + choice. `Fighter::library` is the deck, `pile` what can still be drawn,
  `hand` what he holds; `bag` counts the hand per ability, so `World::owns` works as for finds. A cast takes its card when it starts. `Input::draft` (G) and the wheel choose from `offer`.
  The deck lasts for the match, hand and pile start anew every round. Only its owner is shown the cards; the rollback of an opponent knows them all the same.
- **Prices.** `needs` of an ability names what it costs besides its card, `early` what lets a boss come before its cooldown is over: ids of creatures, kinds of creatures (`creature.kind`),
  `any` creature, `trap` (one lying out there) or `card` (the oldest other one in the hand). `World::pays` finds the cheapest way and never counts anything twice.
- **Growing cards** (`grow`). `Input::grow` turns the owner's flying projectile into the thing named there. Things of that kind within `near` of each other stack up to `most` storeys.
  Whoever leaps onto one has `Fighter::perch` and `storey` set. `lift` is the height that is drawn. The simulation is flat, so height is a rule and not a coordinate:
  while `up()`, nothing hits the fighter. Blows, shots and bursts hit the card instead, which has little health, and when it breaks or its time is over he stands on the ground again. Falling never hurts anybody.
- **Pieces** (`pieces.cpp`). A thing with `orders` waits for its owner: `Input::grow` sends the ready one closest to the pointer there (`World::piece`, `World::bound`), the highest `rank` first.
  It glides and hits whoever it passes with `pass`, or it `leaps`. Its effects go off whenever it comes to a stand. A character has either `grow` or pieces with orders, because both use the right button.
- **Squares** (`EffectKind::Squares`, `Board`). A fan of squares along the lines of a chess piece, 4 diagonals or all 8 lines, that open one after the other and end at tall walls. Each goes out under the first one who
  steps on it, or, with `once`, all of them strike everybody once. `Board::cells` has a bit for each that is left. Bots see them and walk around them (`bot.cpp`).
- **Second presses.** `again` on an ability keeps its key open for that long; the choice that is `from` "again" then takes its place, without a cooldown of its own. `last` are the effects of the last shell in the magazine.
- **Shots that stay.** A projectile with `bounces` comes back off walls, and with `what` it stands there as that thing in the end. `apart` lets a volley fly side by side, and a `trigger` effect turns it off to both sides.
- **A weapon that leaves the hand** (`blade.cpp`). A projectile with `wielded` is the weapon itself. It never comes to rest: past `range` from its owner it comes round by `turn` degrees a second, it glances off walls and
  things, and hits somebody again once it has been away from them (`Ops::roam`). `World::away` tells whether it is gone. Then abilities
  with `wields` can't start and the choice that is `from` "away" takes the place of the attack. A `recall` effect brings it home, whenever its owner likes, and so does a parry.
- **Charging.** An ability with `charge` begins when its key goes down (`Fighter::charging`) and is cast when it comes up or after `most` seconds. `peak` are the effects of a full one; a shorter one is weaker, down to `weak`.
- **Sending shots back.** `guard` of an effect turns projectiles and lobs around (`Ops::parry`): around a blow for so many seconds, or with an `aid` effect as a ward. The shot changes its owner, team and id. Off a blow it does 80% of its damage and at most 26, off a ward half and at most 16.
  `Projectile::def` keeps the character it came from, so its look, sound and name stay the same; use that instead of the owner's. `heavy` ones can't be sent back.
- **Lines.** `beam` lasts for `duration` and follows the aim by `turn`; `World::beam` is the one that is on and `World::ray` how far it gets. `rays` leave a thing in `lines` directions. `pull` of a thing drags opponents in and swallows shots. `web` on a dash pulls to the aimed point.
- **Choices with a wait of their own.** `rest` counts for one choice, `cooldown` for the whole key. Ask `World::wait` with a pick.
- **A blow that hits.** `struck` of an ability is the share of its cooldown that it costs once it has hit an opponent, given back at the first hit of each cast (`Memory::repaid`).
- **A blow that meets nothing.** `missed` of an attack is how long it then has to rest, 0 = off. Nobody uses it for now: it was 3.5 for Ismene's Selvage, and that number in `ismene.json` brings it back. `Memory::vain` runs from the blow until its `guard` is over, and whatever it meets ends it (`Ops::met`): an opponent, a thing with health, a shot, beam or ray it stops. The wait goes on the same clock as `rest`, so other choices of the key don't wait. `World::missed` tells what is left of it.
- **A sheath** (`sheath.cpp`, `CharacterDef::sheath`). `Fighter::sheathed` says whether the weapon is put away; rounds begin that way. `blade` of an effect ("in" or "out") changes it, and the choice that is `from` "sheathed" takes the place of the attack
  while it is. The kit has a stance for each of the two.
- **Calling in stacks.** A `reap` effect takes all stacks of the lasting effect in `what` off every opponent, whatever the distance: `damage` and `heal` for each stack, and `stun` if they had all of them. `World::due` is what it would do now; the health bars show that.
- **Answers.** `answer` of an `aid` effect is how many seconds the next blow or shot does nothing (`Fighter::answer`, looked at first in `applyHits`). The choice that is `from` "answer" is then cast at whoever it came from, without a key and without a cooldown of its own.
- **Boulders** (`boulders.cpp`). A thing with `roll` turns into that projectile when its owner's melee_cone with `bats` hits it, his dash runs into it, or another one of his `heavy` projectiles does (`Ops::knock`, `Ops::nudge`). With `what` it comes to rest as a thing again; `brittle` ones
  break on whatever they hit instead. `Ops::knock` moves it clear of tall walls first. `ring` of a `place` effect puts `count` things in a circle around the aim. An ability can ask for one with `needs`; it has to lie within `kAtHand` (`World::atHand`).
- **Carrying.** `carry` on a dash with hitOnPass pushes along whoever was hit (`Ops::haul`). A wall or a thing in the way ends the dash and does `slam` damage and `slamStun`. A boulder of his own breaks on them.
- **First person** (`eyes.h`, `EyesDef`). A character with `eyes` (metres above the ground) is played from there; everybody else keeps the view from above, and the simulation is the same for all. `Eyes` in the app turns
  the mouse into `Input::aim` and `Input::rise`, how steeply they look up, and shows the hands: a second kit, named after the character with `_arms`. Recoil moves the view, so it is felt and counts, but it is the app's; only what arrives in the `Input` decides.
  `sights` of an attack says what looking down them does (`Input::sights`), and `Input::grow` reloads. `head` of a projectile multiplies the damage of a hit in the head.
- **Damage lost on the way.** `drop` of a projectile: all of its damage up to `from` metres, `least` of it from `to` metres on, evenly less in between. Without a `range` it then flies until something stops it (`kEndless`).
  Whoever sends it back sends what it had left (`Ops::spend`). Bots stand as if it reached halfway between `from` and `to`.
- **Height of shots.** Only shots of a fighter with eyes have one (`Projectile::level` is false, `height`, `climb`). They fly over what is lower, hit the ground, and can miss above a head. A wall with a slim `core` stops them with its foot up to 0.9 m and with the core above.
  All other shots stay at no height in particular and hit whatever they pass.
- **Shots through walls.** `bore` of an `aid` effect lasts that many seconds. A shot fired meanwhile goes through walls and has `boreLeft` of its damage left behind the first (`Projectile::bore`).
- **Eyes elsewhere.** `sight` of a thing shows its owner everybody within that distance. With `piercing`, walls don't matter, and `World::canSee` counts them as seen; the app draws them through the stone.
- **Loading at once.** `loads` of an `aid` effect fills the weapon in hand (1) or all of them (2).
- **Long bodies** (`coil.cpp`, `CoilDef`, app `serpent.cpp`). With `coil` in its JSON the fighter itself, with its `radius`, is only the head. `Fighter::trail` is the way it took, a point every `kLink` metres, and `World::along` walks back on it.
  A long head reaches `ahead` and `behind` of where the fighter stands: `World::skull` is its middle line, cut off at walls. Whatever hurts by touching a fighter asks `World::brushes` (shots) or `World::flesh` (areas and blades) and not `pos`,
  which for everybody else is the same. `head` says how wide it is. Keep them in line with the model and the `head` pair in the kit, which is how large that is drawn. The head is never wider than the body, whose shape along its length is `coilShape` in the rules and in the picture.
  `Fighter::bulk` is the size in orbs; everything given as a pair (`length`, `thick`, `turn`) lies between no size and `most`. `Ops::crawl` replaces `move`: always onwards, the aim or the move keys only steer.
  The attack has a `touch` effect, which is what the body does to whoever it meets (again after `again` seconds); it is never cast, and its key sprints. `World::scales` finds the first body in the way of a shot. Anything that moves the head more than `kLeap` at once lays the body out anew (`Ops::uncoil`).
  `feed` lays an orb ahead, `drag` pulls opponents in and reaches farther with size (`World::extent`), `sprint` belongs on the dash and is held.
  The body holds nobody up: whoever it has hurt (`Fighter::stung`) has at least `kOver` seconds to get across before it can hurt them again. `soft` is how much more damage the head takes.
  `hood` shuts the head for a while (`Fighter::hood`): it can't be hit, and `scales` and the touch count it as body. `storm` is an ultimate (`Ops::blow`, `Fighter::storm`, `wind`): it moves its owner and all opponents within `World::stormReach`, and hits those who can't give way every `kScour` seconds.
  Orbs (`World::orbs`) exist only while somebody with a coil is in the match. They are part of the saved world, but the app may show them only to whoever plays such a fighter.
  The picture is rings of three body pieces along the way (`Coils`, `emitBody`), bent through `Instance::bones`; the kit's `coil` says which models, how long and how far apart. The winding from side to side (`Game::coil`) is only drawn and stays well within the thickness. The head is the character's own model.
- **Creatures** (`creature.cpp`) are fighters with `Brain::Creature`. `World::seat()` adds the seats of everyone who can summon, `pack` for monsters and one for
  a boss, before the match begins, so ids never change. An empty seat is `Act::Dead`. Fighters 0 and 1 are the players. `falls` are bursts for when one is killed, `cuts` makes
  what its owner inflicts by chance more likely.
- **Swarms.** A `summon` effect with `count` calls that many around the caster, one shortly after the other. Creatures with `hover` circle their target that many metres away until they can strike again. They share opponents out (`Ops::quarry`),
  leave wild creatures alone, keep apart in the air and look over walls up to 12 m away, though what they strike with still needs a clear line. Give them little health: one blow each is the answer to them.
- **Forms** (`EffectKind::Become`) change `Fighter::def`; `self` is the character that was chosen. Cooldowns of the other form wait in `rest`.
- **Lasting effects** (`lasting.cpp`). `Fighter::lasting` is the list of what somebody has, `LastingDef` says what a kind does, and `Effect::apply` puts it on people.
  Only `inflict`, `wear` and `cure` change the list. `stunned`, `slowAmount`, `boost`, `lit` and the like are added up from it by `sum`, so never set those yourself.
  The common kinds are in `lasting.cpp`, the rest in the character files. `EventKind::Afflicted` tells when a stack was added.
- **Damage types.** `Effect::type` is physical or magical. The loader sets it: weapons physical, the rest magical, unless the JSON says otherwise. Shots, fire, shadows and
  wounds carry it with them, and `Event::type` tells it with every hit. `World::bonus` and `World::resist` are the only places that make a fighter stronger or tougher
  against one type. Both count the fighter's items, and creatures get
  what their owner has (`Fighter::owner`).
- **What abilities say about themselves** (`src/app/ability_info.cpp`). `describe` turns the effects of an ability into lines, notes and facts; `drawAbility` and `drawMoveDetails` in `pages.cpp` draw them.
  It uses the same factors as `Ops::applyHits`, except those that depend on who is hit. A new field of `Effect`, or a new way to deal more damage, belongs there too:
  `ability_tests.cpp` compares what is told with what arrives.
- **Light.** `beam` lights opponents up, a stack of Lit after the other. Each lets in more magic damage (`LastingDef::weak`), and all 40 together stun (`LastingDef::full`). `hunts` characters hurt them more for every stack.
  With `dark` the character sees opponents only in its beam, closer than `near` or where one of its team's cameras lights up (`World::canSee`). `charge`, `idle` and `most` of a beam make the
  ultimate charge by the stacks on all opponents together (`World::charging`). `chased` is a lasting effect for as long as somebody lit is behind the character.
- **Cameras.** A thing with `glare` can be looked through. An ability with a `trigger` for it is a switch (`Fighter::vivid`): while it is on, every such thing of the fighter lights up what lies
  in front of it (`World::vivid`, `World::covers`), also one that is set up later. Opponents there are shown to the team and get `rate` stacks a second. Which camera a player looks at is no
  business of the simulation; `Game::watched` and `Game::through_` have it.
- **Going somewhere without the way** (`warp.cpp`). Everything goes through `Ops::bring`, which finds a free spot and tells the camera and the effects with `Moved`. `gather` on a projectile brings everybody around the place
  where it ends there, `trade` changes the places of the shooter and whoever is hit, and a thing with `portal` leads to its newest twin (`World::mate`). `Fighter::through` and `Projectile::through` name the portal somebody
  has just come out of: they have to be out of both before one works again. What counts is the oval as it is seen from above (`middle` and `depth` in `warp.cpp`, `half` in the JSON, which also draws it), so change
  both together. `Ops::exit` puts people down clear of the other end. A shot keeps its speed and its hits, and `warped` makes it stronger once. `through` in an effect makes a shot fly over everything to the end of its range.
- **Looking through a portal** (`Game::views`, `FrameScene`, `shaders/energy.*`). Each open portal on the screen gets a picture of its own, drawn from where the camera would be at the other end, before the main picture.
  It is an ordinary scene with the same fog of war, so a portal never shows more than its owner may see. Clouds, the orb and the rims are drawn by the energy shader.
- **Noise** (`noise.cpp`). Every step the events and the feet of the fighters turn into `World::noises()`, but only while somebody hunts by ear: a `blind` character, or one that listens
  (`hearing`). `Noise::ears` says who heard it. `canSee` is false for a blind fighter whatever happens, for bots too, so everything about an opponent has to come from the noises.
- **A flat world** (`CharacterDef::flat`, `flat_view.cpp`, `shaders/page.frag`). The rules don't know about it, but for the nose: `Fighter::nose` counts quarter turns, only `Input::turn` changes it (`Ops::heading`), and an ability
  with `forward` goes where the nose points. For its own player `Game::onPage` is true. The ship jumps from one quarter to the next there, and its moves keep the nose level. The camera then looks straight down from very far away, `flat::lay` turns every model, spark and trail so that what was up in the world is up on the screen,
  and `page.frag` draws the arena instead of its models: it only needs `Page`, a picture of the distance to the next wall, made from the same `Wall`s the rules use. Low walls are gratings there, because shots pass over them. New effects work without
  extra care as long as they are made of particles, trails, lights or decals. A model that already lies flat, such as a shot seen from above, says so with `Instance::fromAbove`.
- **A hangar** (`HangarDef`, `hangar.cpp`). The effect `refit` takes a fighter out of the world (`Fighter::bay`): `Choosing` one of `kOffered` cards, `Placing` the spot (at most `reach` from where it left, which `Fighter::pos` still is until then), `Arriving`. Meanwhile it is `aloft`, `canSee` is false for it (what everybody sees circling in the sky is only a picture, `Game::soar` in `wing.cpp`), and its player sees no opponents
  (`Game::docked`), so that choosing a place is no way to look at the map. `refits` in the character's file are `stats` for the fighter, a `gift` for one `slot`, more shots, or with `use` another choice for a key; those choices are written with
  `"from": "fitted"`. `charge` is the time a point of damage takes off the wait. `detonate` sets off the fighter's own shots with a `splash`, wherever they are.
- **A swarm** (`SwarmDef`, `swarm.cpp`, `swarm_view.cpp`). The body a player flies is the `Fighter` itself. The others are creatures of the character `fly` with seats of their own, and to take over another one the two change places (`Flown` says so),
  so everything that works on a fighter works on whichever body is flown. `World::swarms` is true for the owner. The number of bodies is not a rule anywhere but in `most`. A body that is hit passes the loss on to its owner, never more than it had left, and one blow is counted
  once. `spends` in an effect uses up the body that does it. Without any body the owner is nowhere (`Bay::Gone`), which every question about its place has to leave out, like a fighter in its hangar.
  While `Fighter::posting` runs, each click gives one of the other bodies its `post`, at the pointer (`World::toPost`: the closest that has none yet). The same key again shows the whole map (`charted`), and once more gives a place next to the player to all that are left. `lunge` in an ability carries the body towards whoever it is about to strike and part of the way back (`Ops::lunge`, `darting`). `Ops::company` decides who is `along`: bodies within `joins` of the one that is flown, until they are farther away than `loses`. One that was sent somewhere is `kept` and doesn't join before the player has been away from it. `World::nextBody` is the one a right click takes: the closest to the nearest opponent. The next one never hatches outside the safe area unless nothing is safe any more, and bodies that nobody flies lose only their own health out there.
  *Dread* (`SwarmDef::dread`, `World::startles`) is an ordinary lasting effect, so items that remove or stretch those work on it. `Ops::dread` keeps how long everybody has had each body in view (`Fighter::noticed`) and lets the
  stacks grow while several bodies are close. Only what the victim can see counts there, or the number would tell where hidden bodies are. `Ops::startle` adds the stacks of a surprise just before the blow lands. `Game::dread` draws an eye (`DecalShape::Eye`) for each stack.
  What is only there for the eyes and ears, and can be taken out piece by piece: `Midges` (the cloud of tiny flies; every place that wants some is a `Hive`, and they stream from one that has too many to one that has too few), `Game::hundredEyes` and `night_` (the ultimate),
  `Game::watches` (the eye under a fly that waits), `FighterView::drowned` (ten Dread), `ViewCamera::glide` (the way to the next body), `Game::pins` (signs on the whole map) and the loop `dreading.ID` (the heart of whoever is afraid).
- **A slow second** (`slip`, `World::slipTime`, `Game::take`, `behind` and `lag` in `swarm_view.cpp`). The rules always run at one speed, or players would drift apart. Only the picture of the one who slips is slowed: for `slow` seconds it shows the world `slows` times slower, from the steps it has kept,
  and then the same factor faster until it has caught up, after `slow * (1 + 1 / slows)`. Its own body is always drawn where it is now. That is why it can only move and can't be hurt meanwhile: whatever it sees is already up to 0.4 seconds old. Opponents don't get its place at all,
  only a cloud with the radius it can have flown since.
- **Music** (`song.cpp`, `MusicDef`, `SongDef`). A character with `music` has a beat that runs through the round: every `World::beat` steps of `Fighter::pulse`. Time is counted in steps, never in seconds of sound, so a press is judged the same on
  every PC and in a rollback. `World::judged` turns steps beside the beat into a `Verdict`: `Sharp`, `Near` or `Off`. An ability with `near` and `sharp` does something else for each (`AbilityDef::list`). The verdict belongs to the press and not to the
  blow that follows; of several presses for one blow the worst counts, and a key that is only held counts as off.
  The player chooses one of `speeds` (steps for each beat, one number for each level) and of `hands` (easy or hard notes, and how far beside them a press may be). The choice travels as `Input::tune`, always the whole of it and until the rules agree, so a lost
  or repeated command does no harm. It waits for the end of a song, and the pace only changes on a beat, when `pulse` begins again from 0: nothing brings a beat closer.
  A `song` opens on the next beat after its cast, at least `lead` beats later, and `lead` of the chosen hand more. Its `pieces` is a folder in `assets/songs` with one file for each piece (`notation.cpp`, `assets/songs/README.md`). `Ops::openSong` takes one at random out of those not heard yet (`Fighter::heard`).
  The loader refuses easy notes that sound together, and makes a `Sheet` in steps for each hand and pace; `Sheet::worth` makes every piece worth the same however many notes it has: as much as `notes` times the effects of a key. While `Fighter::playing()`, the three skill keys go to `Ops::playKey`, everything else works as always.
  A part of which `good` was played raises `Fighter::level` (faster, and stronger by `levels`), one below `poor` ends the song. The next part begins a few steps before its first beat, with `songAt` below 0, as a key may be early. The last `encores` of the levels are for whoever has played `ovation` of the whole song (`World::applauded`, `World::again`).
  Mistakes let the wind out (`Fighter::bellows`): `stray` for a wrong key, `miss` for a note that goes by, and a note right on time brings `mend` back. Without wind `Ops::leak` ends the song with nothing: that is what makes pressing all keys worthless. The test `pressing_every_key_breaks_the_song` holds it to that.
  `keys` are the effects for a note of each key, `sustain` those of every half beat it is held, `finale` those of the last chord, times `World::earned` (how much of the song was played, and how well; more than 1 with encores). `kEndSong` sounds that chord at any time.
  The wait stands still during a song and starts from `cut` of it for a song that ends at once. Half of the level lasts `carry` seconds. Notes don't hold the fighter up: they go through `Ops::sing` and not through a cast. A stun silences the keys, but the song goes on.
  `World::flair` is what choice, level and the run of notes (`stages`) do to all damage and healing. Between the songs, blows right on one of the last `beats` of every `every` beats do more (`MusicDef::Swell`, `World::untilSwell`).
- **What a musician sounds like** (`band.cpp`, `src/audio/score.cpp`). No song is recorded. `assets/songs/bands.json` says for each band which stops, drums and bells play what (bass, chord, broken chord, tune) on which beats and from which level on. `Band::score` turns a verse with its chords into strokes at the pace that is needed,
  and `Audio::compose` mixes them down on a thread of its own, a part ahead. So a new song or a new pace costs no download. Tones come from recordings a third apart that are bent to pitch. `Sounds::music` keeps the result at the place where the beat is (`Audio::follow`). `"when": "swells"` marks what is only heard in a swell.
  The app gets `Noted`, `Missed` and `Sung` events. `SongView` draws the falling notes, the wind and the pace, `Hud::music` the choice and the parts, `Choir` (`choir.cpp`) the pipes behind the player, and `Effects::sway` makes all lamps of the arena beat with the loudest song around (`Choir::swing`),
  and `note.ABILITY_TONE` is the note itself. The setting "Beat timing" moves only picture and music (`Game::ahead`), never the rules.
  Bots play from the notes, a little beside them, and choose by their level: `kHabits` in `accompany`. `DecalShape::Arc` is a piece of a ring that gets thinner towards its ends.
- **A clock** (`ClockDef`, `clock.cpp`, `clock_view.cpp`). All of it rests on what online play needs anyway: the same presses in the same world always lead to the same end. While somebody with a clock is in the fight, the world keeps its last seconds
  as a few copies of itself and every press since (`Chapter`, `Moment`), and `World::recall` makes any step of them again. A copy of a world shares the arena and the character files, so it costs microseconds.
  - *The window.* `then_` is the world as it was, and runs on beside the present from the presses that are known. Whoever goes through is taken out of here (`Bay::Then`) and is a real fighter there. As soon as something has gone in, another copy (`again_`) plays
    everything since the window opened once more, `kCatchUp` steps for each step of the present, takes what went through from `passages_`, and when it has caught up `retell` puts it in the place of the present. Presses never change, only what they lead to, so there is
    nothing that could contradict itself: whoever was inside is the one thing the replay doesn't touch, and a replay never opens a window. `World::Course` says which of these a world is.
    What was refused because of a window has to be refused in the replay too, although none is open there: `Moment::bars` notes that for each step, and `World::timely` and `untold` ask it. Any new rule that looks at the window or at the known past needs the same.
  - *Two selves* (`Fighter::twin`). A second body has a seat of its own from the start of the match, so numbers of fighters never change. Its presses are its owner's, mirrored (Crossroads), a bot's (Loan from Tomorrow) or the ones that were shown (Dress Rehearsal).
    `Fighter::track` keeps what it did, step by step. Repeating it is judged against that every half second. Nothing is played again for these three, and the one that isn't real is simply taken away.
  - *A bubble* (`World::halted`). Shots, fires and other things of opponents aren't stepped in it. A shot hangs as long as it is inside (`Projectile::caught`) and simply goes on after that. One that flies in while the edge draws back is stopped again and again; `met` keeps that to one event, and `Game::hangs` to one picture. Fighters are, but `World::drag` leaves them a share of their speed (`gait`), except its owner and the owner's selves; dashes are as fast as ever. The bubble is wherever its owner is, so `Fighter::stillAt` moves every step.
  - *Thrown ahead* (`LastingDef::skip`, `Bay::Later`). Any lasting effect can do this with all its stacks. Nothing about that fighter goes on until then. `LastingDef::strike` is what the lost time does to it as it returns, and `ClockDef::heavier` how much each stack adds to the weapon before that. Set to 0, each of them is gone.
  - *Outlines.* The picture of another world is a `Shades`: bodies posed by that world and drawn as pale edges. The window and the track to repeat all use it.
  - *The past* (`past_view.cpp`). `Game::annal` notes where everybody was and when they struck, `Game::fates` draws that ahead of them. `Environment::past` makes the picture an old photograph (`composite.frag`), except around `Environment::present`. `altered_` adds up what a window has changed, so that it can arrive in one blow when that closes; `Hud::report` lists it.
  - *The works* (`Sounds::works`). Three loops of clockwork over his music, in its time (120 beats a minute, see `tools/make_paradox_sounds.py`) and at the same place in it, more of them the closer an opponent is to its twelfth second. Each new second is the next note of the scale his music is in.
  Going back in time makes events happen again. `Event::then` marks those of the past, and `Game` and the sounds leave out what the player has seen already. `MatchStats` counts only what the one who went through does there. Online, a changed present is one more thing that every PC arrives at by itself; nothing is sent for it.
- **A court** (`CourtDef`, `court.cpp`, `court_view.cpp`). `Fighter::madness` belongs to the one who looks, `madBy` says at whom. `Ops::gauge` shows it as the lasting effect `CourtDef::madness`, a stack for every hundredth; the number on the fighter stays the one that counts, because it moves far less than a stack in one step. `World::beholds` decides who is looking, from `facing` and `canSee`, so it is the same on every computer. The copies are no fighters: `World::figment` calculates where they stand from the tick and the two ids, and bots aim at that. What a player sees is made up on its own PC and never touches the simulation: `Game::wander` lets each copy walk with a body of its own (`Actor::mimic`: the moves of the real one, legs of its own) at the speed and distance the real one keeps. New ones appear only while all of them, the real one too, are out of sight for a blink. Shots, masks, footsteps and what a controller aims at come from every copy (`Game::astray`), or they would give the real one away. In the third act the copies can be hit, too, and again only for the eye: `Game::graze` follows every shot, blow, explosion, dash and fire after each step and calls `Game::wound` for the copy it meets, with the blood, sound, number, push and flinch (`Actor::reel`) of a real hit. A shot that ends in a copy is no longer drawn, and what it does afterwards is not shown (`Game::swallowed`), though it counts. `Lies` keeps a bar for every head, and `Lies::hurt` takes the blow off it. Bots fall for them now and then as well (`kTricked`).
  `EffectKind::Script` opens the choice (`scripting`, `scriptFor`), and the press that chooses is an ordinary `Input`. What is forbidden sits in `Fighter::cue` and lasts as long as its mark in `Fighter::lasting`; `Ops` punishes it in the place where every ability begins. `ThingDef::veil` blocks sight but no shot, `stage` keeps madness from falling, `robes` is the decoy that the other team sees as him. A training dummy looks at the nearest regent (`regentFor`), or nobody could practise.
  What madness does to the picture is in `composite.frag` and never touches the simulation. `Environment::mad`, `trance` and `jolt` say how far gone the player is, `twists` are places where the picture is wound up (around everybody who is mad), and inside `stills` it keeps its shape. The regent and every copy get a still and a twist of the same size, or the picture would give away who is real; so do the player's own fighter and whoever Aldane's side drives mad, for no twist reaches into a still.
  In the third act (`Fighter::undone`) the interface lies. `Lies` (`lies.cpp`) makes up the bars, waits, pictures, keys and names, and `Hud` draws a made-up copy of the fighter (`Lies::told`) in place of the real one; nothing else reads it, so what the keys do is untouched. `Environment::bent` and `wrench` pull everything drawn over the picture out of shape in `ui.vert`, for which each piece is drawn in `kBentColumns` columns. Bots have no screen, so they hold keys back that they think aren't ready (`kFooled`).

- **A clapper on a chain** (`BellDef`, `bell.cpp`, `pendulum.cpp`, `bell_view.cpp`). `Fighter::bob` and `bobVel` are a weight that `Ops::chain` moves once per step, after everybody has walked: the arm pulls it sideways towards the pointer, hardest when that is about a quarter of a turn ahead and less and less beyond (`kAhead`, `kBehind`), a chain that gets shorter adds speed, and a taut one turns what flies outwards into a swing. The speed of whoever holds it is part of it, which is why Anchor, Ride and running help. `clapper` says where it is: held, loose, on its way home, sinking or moored.
  The attack is an effect of the kind `swing` that is never cast. `World::clapper` finds it, `BellDef::share` says how much of its damage a speed is worth, and `Ops::ringAll` hits along the whole way of the step, so nothing is skipped at 23 metres per second. The `fx` of a hit ends in `_graze` or `_full`, for sounds and effects. Items that look for attacks see it as one, except for touches that do next to nothing. While he is moored, `Ops::orbit` moves him instead of `move`, and afterwards `glide` lets him keep more speed than his legs have.
  `Pendulum` only draws: a chain of 15 points from the hand to the clapper that has weight of its own, both arms bent to hold it, and the smear behind a fast one. The sound of the swing follows the speed as well (`swinging.vane`, in `Sounds::fighter`), so that a full one can be heard. Bots lead the pointer around by a fixed angle (`Ops::toll`) and plan nothing, so win rates of bots say little about him.

## How moves follow each other

The rules are in `World::Ops::control` and count for every fighter, so both players of an online match see the same.

- **A press is not lost.** During another move or a stun it waits for its turn, up to `kPatience`. An ability that is nearly ready takes a press up to `kBuffer` early.
  `World::queued` tells the ability bar. An `onRelease` ability goes where the pointer was when the key came up (`Memory::wish`).
  Several go in the order they were pressed, except that a dash goes first.
  Only the press waits. A key still down from the last blow repeats an attack once that is over, but never counts as a second click.
- **Before the blow nothing gives way.** Up to `castTime` a move ends only by a stun. So whatever must not be cut short belongs before `castTime`, and `recover` is only the follow-through.
- **After it, moves flow** (`Ops::gives`). `recover` holds up the same key and further attacks. Any other ability starts at once, and an attack comes right out of a dash.
- **Interrupted is not used up.** Whatever ends a cast from outside calls `Ops::breakOff`. If none of its effects has happened, shell, charge, cooldown and `rest` come back, a second press can be made anew, and `EventKind::Broken` tells.
- **The body follows** (`Actor`). Once the feet move, a move for the whole body goes on in the upper body and the legs run. Moves with `fit`, `hop`, `drop` or `away` keep their legs.
  What a move replaces fades out below it. `app_motion` in the tests checks that no pose jumps, however fast the moves follow.

How it looks is in `assets/kits` and in `src/app`, and decides nothing:

- `Kit` (`kit.h`) reads the JSON. Unknown keys and names are errors, models or clips that don't exist are logged and left out.
- A kit's `edge` names a model and points along it that burn: in the hand, in the air and in the ground. `source` is the node beams and lines come out of, `charge` the pose while strength is gathered, and `shotTurn` and `shotOffset` lay a model straight that flies.
- `Actor` (`actor.h`) plays one fighter: legs, upper body, a full-body move on top, turning the torso towards the aim, things in the hands.
- `Props` (`props.h`) draws the things of the simulation, and what moves leave in the world for show. It follows the state and only uses events for how something ended,
  because online a thing can vanish or come back with a correction.

| Part of a kit | What it says |
|---|---|
| `stances` | Idle and run clips per way of holding something. Four runs (forward, left, back, right) make a character strafe. `strides` are metres per loop, so feet don't slide at any speed. |
| `upper`, `torso`, `hand` | Where the upper body starts, which joints turn to the aim, and the node that holds things. |
| `weapons` | In the order of the choices of `attack`: model, stance, firing and reloading. |
| `abilities` | The move for each ability id. `strike` is when it lands in the clip; the clip is shifted so that this meets the first effect. `sweep` says which way a swing goes, 1 from the fighter's right to the left and -1 the other way, so that the light of the blade follows it (`either` clips go the opposite way). |
| `things` | How each thing of the character looks: its model, clips for arming, waiting, triggering and ending, height, a glow. `rate` speeds the trigger clips up, `drop` lets it fall from that high while it arms, `strike` is the clip for a piece that comes to a stand, `icon` marks the way to it. |
| `rings` | Four models for the ground under a found weapon: common, rare, epic, mythic. |
| `props` | What moves can leave behind for show. |
| `enter`, `arrive`, `swap`, `hit`, `stunned`, `death`, `win`, `jump`, `order` | Moves for these moments. |

A move's times (`at`, `from`, `strike`) are seconds into its clips.

Rendering for them: an instance can play any number of masked clip layers, ride on a node of another instance, hide nodes, and thin out where it hides the player (`Instance`).
`FrameScene::hearing` switches to the wolf's hearing: the arena goes dark except for faint outlines, and every sound becomes a light that falls on the ground around it, gold for enemies who have been lit.
While he listens, an echo sweeps over the outlines. `Game::inView` is false everywhere for a blind player, so anything that would give an opponent away has to ask it first.


## How bodies carry themselves
All of this is only a picture: the simulation knows nothing of it, and it needs no new clips, so every fighter whose model has the usual joints gets it.

- **`manner.h`** works out once a frame what a body does on top of its clips: it breathes, turns its head to an opponent it can see, gives way to blows, recoils, bends its knees when it lands, reels when stunned, shields its eyes when blinded, hunches when slowed, pulls when rooted, holds its side when badly hurt and is out of breath after rolls. On the spot its feet stay where they are and step one after the other when it turns. Coats, hair, tails and ribbons hang on springs. `Rig::of` finds the joints by their names; what a model lacks is left out.
- **Gestures** (`Gesture`) are short tables of poses in `manner.cpp`: drinking, throwing, raising a hand, pointing at a ping, cheering, getting ready before a round and, for whoever stands about, a few out of boredom. A move of the rules always takes the hands back at once.
- **`Instance::shift`, `bends` and `reaches`** carry it to the renderer. `giveWay` in `gltf.cpp` moves the hips, bends the joints and lets hands and feet reach their places with two bones, after the clips.
- **`bearing.cpp`** tells `Manner` about a fighter and picks the gesture of an item. In a kit, `"upright": true` is for a long weapon that shouldn't tip over when the arm goes up.
- **`ailments.cpp`** shows what ails or helps somebody: circling lights for a stun, cold mist for a slow, flames after standing in fire, drops of blood, streaks behind whoever is hurried, embers for more damage, a shimmer for a shield. It also has water, leaves and dust under the feet.
- **`life.h`** has what lives in the arena: crows, moths around the fires, leaves, glow-worms, rings on the water. `tools/make_life.py` makes the crow and the leaves.

Rule for all of it: only fighters in sight count. A head never turns to somebody the player can't see, and no crow flies up because of one.

## Items

`ShopDef` is `assets/items.json`, and the world gets it when it is made. `items.cpp` holds the rules, `src/app/shop.cpp` the page. The version check of online matches covers the file.

- **Phases.** With `Market::Rounds` a `Phase::Shop` comes before the countdown of every round. It ends when everybody is `done`, or after `World::shopTime()` if two people play. `Market::Open` is training: free, at any time.
- **Pages.** `ShopPage` draws one tab at a time. The groups are in `shop.cpp`, the recommended items and the player's build in `build_pages.cpp`. What a choice on the screen stands for follows from its id (`kPlaces` and the ones beside it), and `itemAt` turns it into an item.
- **Builds** (`builds.cpp`) know nothing about the screen: the file, the text to share and the advice of `assets/builds.json`. None of it reaches the world or the version check. A `Plan` is what the player puts together: categories with items, and notes and the slots for imbue items by the item. `suggested` only returns such a slot if the fighter could use it, and `ShopPage::choose` hands it to the page in `imbue.cpp`. `nextOf` says what to buy next and what for: for a fused item that is its first missing part (`lacking`), one that only `waits` for its quest is skipped, and nothing comes next that would use up the parts of one that waits. `wanted` is the fused item of the plan that an item is a part of. `Plan::tidy` makes a proper one out of anything that was read. The text holds the names of the items, with `[categories]` "notes" and `(on ability 2)` between them; `readShared` also takes ids and ignores what chats do to quotes and spaces. A build without any of these is written as versions before them did, in the text and in the file. `main.cpp` lends `Builds` the clipboard. A script starts without builds and saves none, as with the settings.
- **Writing.** `InputLayer::strokes()` has the letters and the repeating keys of a frame, and `TextField` makes text out of them. While `Game::writing()` says so, `main.cpp` calls `InputLayer::hush()`, so that no letter also mutes the game or closes the shop. The sheet to write on is `build_sheet.cpp`; it works on a copy of the plan until it is done. The fonts only have ASCII, so nothing else gets in (`plainWords`). Scripts write with `type some words`.
- **Orders.** Buying, selling and being ready are one byte in `Input::order`, so they travel and roll back like every other key. An order counts in the step in which it changes, so there has to be a 0 between two of them. `World::deal` says whether something can be bought, and if not, why.
- **Draft.** `Market::Draft` uses the same phase. `Ops::offer` puts four items into `Fighter::choices`, drawn from the world's own random numbers, so nothing about them has to be sent. An order (`buying(item)`) for one of them takes it and makes the fighter `done`; `kDone` takes whatever suits the fighter (`suited`), which is also what bots do and what happens when the time is over; `kNotDone` keeps everything once all places are full. The page is `src/app/draft.cpp`, a part of `ShopPage`.
- **Numbers.** `World::stats` adds up the `Stats` of the items a fighter carries, tricks included. Never read a character's `health`, `cooldown` or cast times directly when a fighter is meant: `most(f)`, `cooldown(f, slot, pick)` and `pace(f, slot)` include the items.
- **Powers.** `trigger` is told what happened (`When`) and `release` does the effects through the same `fire` as abilities, but beside the cast that is going on (`perform`). Hits of items have slot -1, and nothing an item did sets off another one, so there are no loops. A `fatal` power is asked in `deaths`.
- **Tricks** are the items with a rule of their own. What they remember is in `itemTally`, `itemTime`, `itemSpot` and `itemMate`, by place. A new one needs a word in `Trick`, its rule in `items.cpp`, a line in `press` if a bot has to use it, and, if it can be seen, something in `Game::carried`.
- **Relics** are what the fused items do (`relics.cpp`, and `relic_view.cpp` for how it looks). Things they put down belong to the hidden character `relics` (`ShopDef::relics`), with slot -1, so nothing takes them for an ability of whoever owns them. `World::relic` finds one, `Ops::relic` is its step and `Ops::begin` starts a power of this kind. The doll is the odd one: its owner is the victim, `Thing::by` is who made it, and `strike` passes the damage on. `World::ghostly` and `World::walks` say who can't be hurt at the moment; whatever asks if somebody can be hit or seen has to ask them too. The second half of a power, such as the toll of the bell or the way back from being a ghost, is another `ItemSprung` with `pick` 1, which plays the cue `item.ID_after`.
- **Gold during a round** goes through `Ops::earn`, which also shows it. An egg (`Trick::Egg`) keeps its gain in `itemTally`; `World::laid` and `World::brood` say what it is worth and how many bonuses are in it, and `Ops::hatch` pays both out. The bonuses are `ShopDef::boons`, counted in quarters in `Fighter::boons`, and `World::stats` adds them.
- **Monsters.** `Fighter::monster()` is true for whatever nobody plays. `Stats::monsters` counts against them in `applyHits`, and `World::prey` says whether there are any to hunt, so that bots and drafts leave such items out otherwise.
- **Imbue items** (`ItemDef::imbue`) are bound to one ability, `Fighter::imbued` by place. `imbuing(place, slot)` is one more order; until it comes the item is bound to `bestFor`, and in a draft a player who took one is only `done` once it has come. `World::imbues` says which abilities fit, `World::gift` what an ability gains; `cooldown`, `applyHits` and the durations ask for it. A creature or a thing remembers the slot that made it (`Fighter::called`). `twice` repeats an ability through `late_` (`Ops::twice`), and `doubles` in `items.cpp` lists what is worth repeating: a new kind of effect needs a word there. The page for the choice is `src/app/imbue.cpp`.
- **Fused items** have a `FuseDef` and tier `kFused`. Fusing is the ordinary order `buying(item)`, `World::deal` answers `Parts` or `Quest` while something is missing, and `World::fuses` is false in training, where they are free. `Ops::strive` is told what somebody did (`Quest`) and adds it to `Fighter::quests`, by `FuseDef::place`, if all parts are there. A new quest needs a word in `Quest` and a call of `strive` where it happens. `World::meant` names the fused item that a complete set waits for, so that bots don't sell or build on it; `Ops::forge` is how they fuse. The gauntlet carries the quests from match to match like the items. The page is `src/app/fusions.cpp`.
- **Bots** buy what suits a fighter with a taste of its own each match (`furnish`), and press keys in `press`.

Bot fights with one item against none, over all pairs of fighters, gave the balance: about 53% for no item, then on average about 59, 66, 70 and 91% for the four tiers.

## Large arenas

Knellwater is 132 by 92 m with about 400 walls and 3900 props. What keeps that cheap and playable:

- **Walls.** `WallMap` (`sim.h`, `collide.cpp`) sorts the walls of an arena into squares of 4 m once. Every question about walls goes through `nearby()`, which looks only at the squares it crosses and gives the same answers in the same order as looking at all of them. The test `the_map_of_walls_changes_nothing` compares the two. Things that were built are few and still looked at one by one.
- **Bots.** The grid for `A*` has 128 squares along the longer side at most. A bot that loses sight of its opponent searches around the place where it saw them last.
- **Finding each other.** Players get no hint where opponents are: a rule of the game. `ArenaDef::knell` is off in Knellwater for that reason; where a file sets it, `Ops::knell` sets everybody's `Fighter::shown` and tells bots where their target is; the event `Knell` rings the bell. `ArenaDef::stride`: `Ops::strides` makes whoever is alone run faster, after 2.5 s without a blow and with no opponent in view within 15 m. `Hud::chart` shows teammates, never opponents.
- **Chests.** `Ops::stock` keeps the usual number within reach of whoever looks for them, and adds some far off at the start of a round, more on a larger arena.
- **Time.** `ArenaDef::limit` replaces the usual 90 s. The safe area takes that long to close.

## What breaks

`src/sim/ruin.cpp` decides it, `src/render/shatter.cpp` and `src/app/wreckage.cpp` show it.

- **Pieces.** `World::pieces` lists what can be broken: each wall in parts of about 1.8 m (`Wall::parts`), and each prop that is in nobody's way. Walls have a `Stuff` and `health` per part, from the arena's file.
- **Forces.** `forceOf(effect)` says how an effect hits: by its kind, or as `"force"` in the character's file says. `breaking(force, stuff)` is the table. Damage times that, times `"wreck"`, comes off the health of the piece. Items and rage don't count. To let a new kind of effect break things, call `Ops::blast`, `swing`, `brush` or `batterWall` where it hits.
- **State.** Only `World::damage_` is saved and sent: the pieces that aren't whole, in order. `collapse()` works out the rest: a bit for each missing part (`Ground::holes`) and the squares that bots can use now. `standing()` calls back for each stretch that is left of a wall, and `nearby()` goes through it, so movement, shots, sight and bots all see the same gaps. Whoever asks about walls must use `World::ground()` or `World::standing()`, never `arena().walls`.
- **Pieces of a model.** `shatter()` finds what isn't joined to the rest of a mesh, single stones and planks, and cuts large blocks of stone in two until they are small. Each becomes one of up to 96 `ModelInfo::chunks`. A whole model is drawn as before. An `Instance` of it with `bones` is drawn from `ModelData::shards`, one matrix per chunk. `FrameScene::gone` takes the whole one out of the scenery.
- **Rubble.** `Wreckage` compares the damage with what it showed last, so it is right after a rollback, in a replay and in a new round. Events only add which way things fly, dust and sound. Each chunk belongs to the closest piece; one between two pillars falls with either. Trees and lamp posts go over in one piece. Nothing here reaches the simulation.
- **Fulmar's page** is mended around the gap by `flat::redraw`.

## The safe area

`src/sim/maw.cpp` closes the arena in while a round goes on. Code calls it the maw, players read "the hunger" and "safe area".

- **One movement.** `safeIn` is all of it: a circle around the whole arena shrinks without a break towards a place drawn for the round, fast at first and slower later, and its middle moves along. The place can be walked to and lies near the middle of the arena, or whoever starts on the right side would get it as a gift. At `roundLimit()` nothing is left and the bite grows every second, so a round always ends. Nobody is told where it closes to.
- **The bite** is a share of full health and passes shields. Dummies and creatures are spared (camps outside just don't come back), and so is whoever is in Fulmar's hangar until the very end.
- **Asking.** `World::safe`, `safeIn(seconds)`, `closedIn`, `outside(place)`, `bitten(fighter)`. Anything that sends somebody to a place should ask `outside` first.
- **Bots.** `Ops::haven` tells them where to go. They leave in time for the way they have, look for nobody and nothing where the edge will soon be, and only fight on when the opponent is close.
- **Events.** `EventKind::Hunger`: `pick` 0 when it begins to shrink, 1 when nothing is left.
- **Looks.** `FrameScene::maw` goes to `composite.frag`, which draws the edge from the depth of the picture, so it lies on every ground and costs no geometry: `jaw` the burning line with its cracks and curtain, `eaten` what is outside. Fulmar's flat page gets a row of teeth, the Hush hears the line. `src/app/maw_view.cpp` adds the fangs that rise where the edge is near. All of it is the same at every quality level.

## Wild creatures

`ArenaDef::camps` says where groups of creatures live that belong to nobody. `World::camps(true)`, before `seat()`, turns them on: `Ops::settleCamps` gives each one a seat for the whole match, behind those of the called creatures, and `wild.cpp` holds the rest.

- **What they are.** A `Fighter` with `Brain::Creature`, the team `kWild`, a `camp` and **no owner**. `Fighter::wild()` asks for that; check it before using `owner`. They are nobody's, so they don't count for a round, fill no rage and don't show up in the results.
- **Their day.** `lurk` lets them appear, first a moment into the round, then `kCampReturn` after the last of the group died, and never outside the safe area. `prey` picks whom they fight: whoever hurt one of the group, or came within `kNear`; beyond `kLeash` from home they let go, walk back and recover (`graze`).
- **Gold.** `bounty` pays the `gold` of the character's file to whoever struck last through `Ops::earn`, or heals it by a tenth as much where there is no shop.
- **Bots** go for them early in a round and only while no opponent is close and in sight (`worthwhile`), and keep their ultimate and items for people (`spare`).
- **Online** the switch is `Session::Rules::camps`, sent with the other rules and again when a match begins.

## Crates

`ArenaDef::crates` says how many crates there are, `World::crates(true)` turns them on, and `crates.cpp` holds the rest.

- **Where.** `stow` tries random cells that can be reached on foot, with room to walk around the crate, away from starting places, camps, the prize and other crates, and out of sight of everybody once the fight is on. It uses the random numbers of the world, so all players get the same crates.
- **In the way.** They are low round walls in `World::built()`, with the id `~Crate::id` in `builtBy_`, and no `Thing`s, because they belong to nobody.
- **Breaking.** The same calls that hurt the objects of the arena (`batterAll`, `brush`, `ram`) hurt crates, but never less than in full, so every fighter gets them open. `Dented` and `Smashed` tell about it, and `spoils` pays, as it does for creatures.
- **Bots** go a few steps out of their way for one while they see nobody (`crateFor`).
- **On screen** `Wreckage::crates` compares the crates with those of the frame before. One that is gone falls apart into its boards, and stands again if an online correction brings it back.
- **The switch** is the one for creatures, `Session::Rules::camps`.

## Loading and speed

- **Loading.** `Renderer::fetch` reads models on several threads, `Content::proceed` hands them to the graphics card a few milliseconds' worth per frame, and nothing ever waits for the card. `Content::begin(fighter, true)` lets one overtake the rest. `Content::state` tells whether a fighter is there, on the way or failed, and `problem` why.
- **Textures** are compressed while loading (`texture.cpp`): BC7 for colours, BC5 for normals and for roughness with metal, a quarter of the memory. Shaders read only x and y of a normal. Software drivers get plain pixels unless `VORACITY_COMPRESS` is set.
- **Quality** is a table in `Renderer::Impl::level()`: smoothing, how rough far models may be, shadow map, most pixels in the scene, effort for shadows, air and creases, texture sizes. With `RendererConfig::adaptive` the scene, never the interface, loses resolution while frames take more than 15.5 ms, and `composite.frag` enlarges it.
- **Low is lean.** The shaders know the level as a constant (`LEVEL`), so a driver leaves out what a level does not use. Low has one sample per pixel with smoothed edges, simple light from lamps, and `haze()` in place of the ray-marched air. It must show as far and as clearly as High: quality may never be an advantage.
- **Fog of war is settled once a picture, not once a pixel.** `veil.frag` draws a small map of the ground (`Targets::veil`, 128 x 128 for 48 m) that says where nothing hides a square and where one wall hides all of it.
  `hiddenFromPlayer` only goes through the walls where the map is unsure. The map may be unsure, but never wrong, so the picture stays the same; whoever changes `cutBy` has to change `veil.frag` too.
- **Noise is one look at a picture.** `valueNoise` reads `uNoise`, made at the start, instead of working out eight corners. Fire, energy, the edge of the safe area and the air on High all live from it.
- **The last step has a short version.** `composite.frag` is built twice, with `SPECIAL` off and on; the short one leaves out lamps in the dark, cameras, blind hunters, the closing edge and other times, and `record` picks it when a picture has none of them.
  A new full-screen look must be added to `special` there. Without `RendererConfig::pictures` the finished picture goes straight into the window, which saves copying it; only scripts can take screenshots.
- **What Low gets for free.** The creases baked into the metal and roughness texture (`tex[3].o.w` is 2 when they share a picture), and sharpening from the four neighbours that smoothing the edges has looked at anyway (`SHARP`).
- **What shaders cost on real cards** can be read without one: Mesa's driver for AMD compiles for any of its cards with `RADV_FORCE_FAMILY=raven` and tells the number of instructions through `VK_KHR_pipeline_executable_properties`. The software renderer here only tells the rest.
- **Versions of the lighting shader.** `forward.frag` is compiled for four purposes (`Part` in `pipelines.cpp`): the solid arena, which is most of the picture, figures, what is cut out or falls apart, and anything at all (blended things, water).
  Each leaves out what it never meets, which keeps it short. `DrawItem::plain` says what the arena's version may draw. Put new effects behind `ANY`, `FIGURE` or `!ARENA` when the arena doesn't need them, and call long functions such as `sunShadow` and `settle` in one place only: every call is a copy of the code.
- **Reflections.** `mirrored` in `forward.frag` follows a ray from water or a puddle through the depth of this picture and takes the colour from the last one (`uLast`, `Targets::lastVp`). `Level::looks` is how closely it looks; Low, and pictures without smoothing, only reflect the sky.
- **Half the size.** `ao.frag` also writes how far away every spot is, and both `ao_blur.frag` and `air_blend.frag` read that instead of the full depth.
- **Vertices** lie in two rows on the graphics card, first all places and then the rest (`kPlace`, `kLooks`), because depth and shadows only read places.
- **Picking a level.** On first start `Renderer::suggested()` picks one from the kind of card, its memory and a short measurement (`probe.frag`). While the player has not chosen, the game goes one level down between fights when the lowest resolution is still too slow.
- **Simpler models.** `simplify` (`lod.cpp`, with meshoptimizer) gives every model up to four simpler versions while loading. They are extra index ranges, and mostly share the vertices. `scene.cpp` takes the roughest one whose error stays under a part of a pixel.
- **Scenery** goes to the renderer once, with `setScenery`. It is sorted into squares of 12 m, and squares and props out of view cost nothing. `Instance::reach` ends small things such as grass at a distance.
- **Behind walls.** At the height of a person (`Renderer::Impl::drawBlinds`), the big still parts in view are drawn into a depth picture of 256 by 144 on the processor (`hide.cpp`), and scenery that lies wholly behind it is left out. It may only ever leave out what nobody could see: a new kind of part that is not solid must not get into `solidsOf`.
- **Under the fog of war** `forward.frag` works out the light only roughly, as next to nothing of it gets through the veil. `allFour` keeps the four pixels of a block on the same way through a branch, which textures need.
- **Thinning.** Walls that open up in front of the player (`Instance::seeThrough`) are only drawn that way where they can be in the way (`inTheWay`), and never in first person.
- **Kept shadows.** Instances marked `still` are drawn into a shadow map of their own, and only again when the light's view moves on by a stride. Each frame mends the map in use where something moved and draws the moving things over it. Mark nothing `still` that moves.
- **Occluders** for the fog of war and the lamps are picked per instance (`nearOccluders`), so a pixel looks at a few instead of 64.
- **The dark** is laid over the finished picture in `composite.frag` (`underLamps`): `Vision::lamps` are the cones of light in which something is seen, each with the walls that can stand in it. A lamp with `beyond` lifts the fog of war too.
- **The second picture.** `Renderer::draw` takes an inset, a small scene of its own that the interface shows as `kInset`. It has no sun and no shadows, and is redrawn 16 times a second (`Game::inset`). `Game::compose` puts both pictures together, seen from above or through a camera (`Lens`).
- **Measuring.** `Renderer::report()` has the time of every part of the picture. `BENCH=40 QUALITY=medium map_view assets out 960x540 name,0,6` prints it for a moving camera; `VALIDATE=1` checks the use of Vulkan. `voracity --speed-test speed.txt` plays a match between bots on each level and writes how fast it ran. F3 shows the same in plain words, and F4 copies it.
Only the chosen characters, with their creatures and forms, are loaded (`Content::prepare`). Together they would not fit on many graphics cards.

## The download

`tools/make_download.py` packs `Play Voracity.exe` and a folder `game` with the program and `files.txt`: the address of one commit on raw.githubusercontent.com, and the git name (SHA-1), size and path of every asset.

- `files.cpp` compares the folder with the list. A file with the right content is kept, one from an older copy nearby is copied, the rest is needed. It has no Windows in it and is tested by `launcher_files`.
- `download.cpp` fetches with WinHTTP on six threads. A file grows as `.part`, goes on with a `Range` request, and gets its name only once its SHA-1 is right. A lost connection, or a server that asks for a break, is waited out for as long as it takes.
- `installed.txt` is the list of the last finished download. If it matches `files.txt` and the sizes are right, the game starts without a window. It also tells which files an update has to remove, because the game reads whole folders.
- `logo.ttf` is written by `tools/make_logo.py`.
