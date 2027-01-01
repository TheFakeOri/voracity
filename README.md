# voracity

A top-down 3D arena brawler in C++20 and Vulkan 1.3. This is the first playable version: two arenas, seventeen fighters, a training dummy, a bot, and online matches for up to six through Steam.

## Play

If you got the small zip, unpack it and start `Play Voracity.exe`. The first time it downloads the rest of the game, and it goes on where it stopped if you close it or lose the connection. After that it starts the game at once.

Otherwise run `voracity.exe` in this folder. If you downloaded the project from GitHub there is no `voracity.exe` yet, so build it first (see below). It needs Windows 10 or 11 (64-bit) and a graphics driver with Vulkan 1.3. Nothing has to be installed.

| Control | Action |
|---|---|
| WASD or arrow keys | Move |
| Mouse | Aim. The fighter always faces the pointer |
| Left click | Basic attack |
| 1, Q or right click | First skill. Vesna Cull: right click changes to another fly |
| 2 or E, 3 or F | Second and third skill, for fighters who have them |
| R or 4 | Ultimate, for fighters who have one |
| Space or Shift | Dash or leap. Vorago: hold to sprint |
| Mouse wheel or V | Next weapon (Tack). Turns the nose of Fulmar by a quarter. While you hold a skill with several choices, the wheel goes through them; let go to use it. Next camera (Hask). Slower or faster songs (Ambrose Pell). Next fly (Vesna Cull). Changes between the two second selves (Paradox) |
| T or press the wheel | Hask: a camera's picture on the whole screen, and back |
| Z, X, C | Use the active items |
| Tab | Hold it for the scores: rounds, damage and items of everybody |
| H | Show what the abilities do |
| Point at an ability | Its damage type, how much damage it does right now, and what it does. Works on the abilities at the bottom of the screen, on Orsin's cards, in the list under H, in the menu and where you choose your fighter |
| Esc / F11 / F3 | Menu / fullscreen / how fast the game runs (F4 copies it) |
| Page Up / Page Down | In training: next character / next opponent |
| B | In training: open or close the shop |
| Halden Roe | He plays in first person, with keys of his own: see [Halden](#halden-roe-in-first-person) |
| Ambrose Pell | The three skill keys are also his note keys: see [Ambrose Pell](#ambrose-pell-and-his-songs) |
| Any ability during another move | Waits for its turn and starts as soon as the move is over. Its box glows meanwhile. Abilities start right after the blow of an attack |
| Tab, in training | Switch between the dummy and the bot |
| Backspace | In training: restart |
| B, N | Tell your team: "go there", at the pointer, or "help me". Bots in your team follow it. With a controller: hold View and press A or B |
| M | Sound on or off. The volume is in the settings, with one more each for the fight, the surroundings and the menus |

All keys of the fight can be changed under Keys in the settings, one set for most fighters and one for Halden, who plays in first person. A key that something else had already is swapped. The game shows your keys everywhere.

### With a controller

Xbox, PlayStation, Switch Pro and most other controllers work as soon as they are plugged in. The game shows the buttons of whatever was used last, controller or mouse and keyboard, so you can change at any time. On a PlayStation controller A, B, X and Y are cross, circle, square and triangle, and LB, RB, LT and RT are L1, R1, L2 and R2.

| Control | Action |
|---|---|
| Left stick | Move |
| Right stick | Aim. The farther you tilt it, the farther away you aim. Left alone, the fighter looks where they run. While you hold a skill that puts something down farther away, it moves the spot instead, and the spot stays when you let go |
| RT | Basic attack |
| RB, LB, LT | First, second and third skill |
| Y | Ultimate. If it is put down somewhere, such as Maud's queen, a tap puts it at the opponent; hold Y and use the left stick to choose the spot |
| A, or press the left stick | Dash or leap |
| X | Grow a card (Orsin), order a piece (Maud), turn the nose (Fulmar), change to another fly (Vesna Cull), for everybody else with a gun, cards or shells: reload. A tap sends Maud's next piece through the closest opponent; hold X and use the left stick to choose where it goes |
| D-pad left and right | Next weapon (Tack). Turn the nose to one side or the other (Fulmar). While you hold a skill with several choices, go through them; let go to use it. Next camera (Hask). Next or previous fly (Vesna Cull). Changes between the two second selves (Paradox) |
| B | Orsin: hold to choose a new card for the deck. Hask: a camera's picture on the whole screen, and back. Ambrose Pell: easy or hard notes, or end a song. |
| View / Menu | What the abilities do, held down the scores / menu |
| D-pad up, D-pad down, press the right stick | Use the active items |
| Y in menus | Ready in the shop and in an online lobby, next and start fight when choosing fighters. R does the same on the keyboard |
| View / Menu on an invitation | Join / not now |

In training, the menu has the shop, the opponent and the choice of fighters.

In the menus, the left stick or the D-pad moves, A selects and B goes back. The right stick turns the fighter you are choosing. Aim help, in the settings, bends the aim a little towards an opponent you can see close to its line. With it, what you put down starts at that opponent, walls go up between the two of you, and Maud's pieces go around statues and corners to reach somebody. Without it, everything starts straight ahead. If the controller goes away during a fight against the bot, the game pauses.

The game says so when it finds a controller, and the settings name the one that is connected. If yours does nothing, press F3: the last lines on the left list every controller the game sees. The same is in `%APPDATA%\voracity\voracity.log`. On Windows a second `voracity.exe` runs beside the game and reads the controllers, because Steam keeps them from a game that has no Steam page of its own. It ends with the game.

### If the game runs slowly

On the first start the game measures the graphics card and picks a quality level. It goes down a level by itself if fights stay slow, until you choose one in the settings. Low is made for weak and built-in graphics, and shows as far as High. F3 shows how fast the game runs and whether the graphics card or the processor holds it up, and F4 copies that text. Under Picture, the settings also have the picture scale (less is faster and softer; Auto lowers it only when it must), vertical sync and a frame limit. `voracity.exe --speed-test speed.txt` measures all three levels in about half a minute and writes them to a file.

The title screen leads to the main menu. The menus work with the mouse, or with WASD or the arrow keys and Enter; Esc goes back.

- **Play** against bots: choose your fighter and press Next, then choose the opponent, the bot's level, the map and how many rounds win the match, and press Start fight. The levels are Easy, Normal, Hard and Brutal. They change how fast the bot reacts, how well it aims, dodges, sees traps and uses its abilities, never its health or damage.
  Match says how many come: a duel, everybody against everybody with three to six, or two teams of two or three with bots on your side. Every place can be chosen or left to chance.
- **Gauntlet**: eight opponents one after another, one round each. Before every fight you draft one more item, and it stays with you to the end. The level you choose is that of the bots in fights 4 to 6; the first three are one easier, the last two one harder. You have three lives. A lost fight costs one and is fought again. "Later" leads back to the menu, and the gauntlet waits until you close the game.
- **Online**: up to six players, see below.
- **Practice**, on the screen where you choose your fighter: five to nine short steps against a dummy that show what each ability is for. The game offers it the first time you take somebody new, and Enter skips a step.
- **Mastery**, on the same screen: every match with a fighter brings points, more against better bots and people. Levels bring colours for their clothes and titles, and each fighter has three challenges with a title of their own. Others see both online. None of it makes anybody stronger. It is kept in `progress.json` next to the settings.
- **Career**: your matches and wins, your record with each fighter, the longest row of wins, how far each came in the gauntlet, and the last matches.
- **Training**: no rounds and no clock, against a dummy that stands still or the bot. Another character's models load while the game goes on; the switch happens as soon as they are there.

## A match

A match is first to 3 rounds; the menu offers 1, 2, 3, 5 and 7. Before each round there is a shop, or a draft if you turn Items from Shop to Draft where you choose the fighters (see Items). The camera shows both fighters before the first round (Space skips it). A round ends when only one side is left standing. The arena does not stay whole: the hunger closes in from the edge and never stops, and only the circle inside is safe. Whoever stands outside loses health, more the longer the round lasts. The clock at the top counts down to the end of the safe area, the small map shows what is left of it, and outside a line under the clock points the way back. The place where it closes is another one each round. After two and a half minutes nothing is safe any more, so a round always ends. If both fall at once, nobody gets the round. Then the results show who dealt what, and you can go straight into a rematch.

Every fighter has music of their own, and so has the menu. In a fight it grows with the danger: calm on your own, drums and basses once somebody is close, the whole tune when blows land, and choir and brass on top after your ultimate, when you are about to fall and when the round may decide the match. A round you win ends with your fighter's last words. You also hear a fighter's music while you look at them in the menu. Ambrose Pell makes his own, because he needs his beat. Music in the settings makes it softer or turns it off.

Whoever falls sees what did it: every ability, item and creature that hit them in the last eight seconds, the worst first. Arcs around your fighter show where a blow came from. Where everybody is alone, each opponent has a colour of their own on the bars, the ground and in the table. At the end, "What did it" shows the damage by ability, and what both sides carried.

Under Display, the settings have the size of the display, other colours for the two sides for those who can't tell red from green or blue, damage numbers, camera shake, and calmer flashes.

If somebody else struck the last blow of a round, you see it once more from their side. Any key goes on, and Replays in the settings turns it off. The last blow of a match is always shown again.

### The two maps

Knellwater is large, with places to hide and creatures to hunt. The Ruined Courtyard is a small yard where you meet at once, for quick matches.

### What breaks

Most of what stands on the maps can be broken, if the attack suits what it is made of:

| | Wood | Stone | Iron | Bone |
|---|---|---|---|---|
| Swords, axes, claws | yes | no | no | slowly |
| Bullets and arrows | slowly | no | no | slowly |
| Fire | yes | no | no | no |
| Most magic | slowly | no | no | slowly |
| Heavy blows: slams, boulders, a charge | quickly | yes | slowly | quickly |
| Rockets, grenades, explosions | at once | quickly | yes | at once |

So no sword ever gets through a stone wall, but two or three rockets do. Attacks that bring down stone say "Breaks walls" when you point at them. A long wall breaks piece by piece, and a gap is a real one: you can walk, look and shoot through it, and so can bots. What a wall held up comes down with it, and a lamp that falls goes out. A wall protects what is behind it from an explosion. Everything stands again when the next round begins.

The landmarks can't be broken: the bell in the middle, the great tree, the tomb of the abbots, the light tower and the bridges.

### The prize in the middle

Every 45 seconds (40 in the courtyard) something worth fighting for appears in the middle of the map. A light and the small map say so eight seconds before. Stand next to it for three seconds, with no opponent there, to take it. None comes where the safe area is about to close, and one that lies outside is lost. It is a hoard or a shrine, by turns. The hoard has 400 gold, and half as much for each of your team. The shrine gives back 30% of your health and makes you 15% stronger and faster for 15 seconds. In a draft, where gold is worth nothing, it is always a shrine. The switch for the creatures turns it on and off too.

### Finding each other

Knellwater is large. A small map in the lower left corner, which the courtyard doesn't need, shows you, your team, the places where creatures live and, for Tack, the chests. It never shows where opponents are; you have to find them.

Whoever has not fought for a moment and has no opponent close by runs up to a third faster.

### Tollcrabs

Small groups of weak creatures live in the arena: crabs that moved into broken church bells and collect lost coins. They leave you alone until you come close or hurt one; then the whole group fights back, but doesn't follow you far.

| | Health | Damage | Gold |
|---|---|---|---|
| Tollcrab | 18 | 2 with a claw | 50 |
| Great Tollcrab | 48 | 7 around it, after a long swing | 110 |

There are twelve groups of three or four, the same on both sides of the map. Whoever strikes the last blow gets the gold, also through a called creature, and can spend it in the next shop. A group comes back 60 seconds after its last one died. In a draft gold is worth nothing, so a kill gives back 5 or 11 health instead. Tollcrabs don't count for the round or for the damage in the results, and they fill no rage meter.

Creatures turns them on and off, where you choose the fighters or, for a lobby, among the host's rules. In training there are none.

### Crates

Wooden crates and boxes with a few coins in them lie at random places, in other places every round: 26 of them in Knellwater and 3 in the courtyard. Every attack breaks them in one to four hits, and whoever breaks one gets the 15 to 30 gold that was in it, or 2 or 3 health in a draft. New ones turn up during the round, never close to anybody. They are in the way of feet, but shots and eyes pass over them. Creatures turns them off as well, and there are none in training.

## Ammo

Everyone who attacks from afar has a limited number of shots. The counter to the right of the abilities (above the cards for Orsin) shows how many are left and the most the weapon holds. Reloading starts by itself when the weapon is empty, or when you haven't fired for 1.2 seconds. Orrek, Holgrun, the Hush and Tack's maul need no ammo. Fulmar's guns have no rounds to count, but they heat the engine: the bar above the health shows how much. After three seconds of firing without a pause it is too hot, and the guns are silent for three seconds. Whoever lets go in time has a cold engine again after about two. Fulmar's rockets are counted, and come back one at a time.

| Weapon | Max ammo | Reload |
|---|---|---|
| Strafe, AK-47 | 30 | 1.6 s |
| Grudge, Sawed-off | 2 | 0.95 s |
| Tack, Brad pistol | 12 | 1.1 s |
| Tack, Longspan rifle | 24 | 1.7 s |
| Tack, Stitcher SMG | 30 | 1.5 s |
| Tack, Twin Joist shotgun | 2 | 1.6 s |
| Tack, Plumbline sniper | 4 | 1.9 s |
| Tack, Wrecker launcher | 2 | 2.2 s |
| Hask, Pistol | 8 | 1.5 s |
| Orsin, Card throw | 10 | 1.4 s |
| Maud, Pawns | 8 | 1.8 s |
| Fulmar, Heavy Rocket | 3 | 5 s for each |

Three items raise max ammo: Spare Pouch (40%), Drum Magazine (60%) and Endless Belt (120%). The most is then shown in green.

## The fighters

| Fighter | Plays like |
|---|---|
| Orrek | Quick sword fighter. His blows leave Hollow Cuts that do nothing until he puts the sword away: then all of them open at once, wherever the opponent is. With the sword in its sheath he runs faster, and the next blow is a long, strong quick draw. |
| Holgrun | Slow, tough axe fighter who makes his own battlefield. He pulls boulders out of the ground, hides behind them, bats them at people with his axe, carries people into them, and eats them. |
| Strafe | Shooter with an AK-47 that holds 30 rounds, a grenade, a flash and a molotov. His ultimate swaps the rifle for an AWP with five shots. Press Space again just as he lands to chain leaps; every well-timed hop is faster than the last, up to six. The AWP also shoots in the middle of a leap, and the chain goes on; it is as inaccurate as while running. |
| Grudge | Rage brawler with a sawed-off shotgun and a knife. Dealing damage fills his rage meter. A full meter makes him run and reload faster and upgrades every ability for about six seconds, and only then can he use his ultimate, a leap that finishes off anyone it leaves with little health. |
| Tack | Scavenger and builder. Starts every round with only a maul. Chests turn up at random places on the map, and everything else has to come out of them: six guns in four rarities, traps, grenades, bandages. He can always put up walls. |
| Hask | Night warden with a pistol and a strong searchlight, who sees nothing outside its beam. Whoever stands in his light gets lit, more and more. He watches the rest of the arena through his trail cameras. Then he turns into the Hush, a blind wolf that hunts by ear and hurts lit opponents more. |
| Orsin Vale | Card duelist. Fights with thrown cards while the monsters, traps and spells that his deck deals him do the rest. His ultimate calls a legend. |
| Maud Tessary | Siege master. Fights with carved pieces: a bishop that lights up the diagonals, a knight to ride, two rolling towers, and a queen for the end. Right click orders a standing piece somewhere else. |
| Ismene Quarl | Blade weaver, half woman, half loom. A slow, heavy blade she can charge, and throw like a boomerang that flies on until she calls it, five odd tools, a line that pulls her wherever she aims, and five wasps for the end. A well-timed blow sends shots back. |
| Halden Roe | Salvager with four guns. Whoever plays him sees the fight through his eyes, in first person, while everybody else sees it from above. A sensor in the ground shows him opponents through walls, and for a few seconds his bullets go through them too. |
| Vorago | A huge serpent that never stops crawling. Whoever touches its body gets hurt, and only its head can be hurt. It grows by eating small lights that nobody else can see, and gives up its size to sprint. |
| Ambrose Pell | Rhythm fighter with a church organ on his back. Everything he does is judged against a beat that never stops. His skills are songs whose notes you play on three keys, in time; each note you hit is an attack. |
| Phase | Portal fighter. A launcher shoots straight through walls and leaves radiation clouds behind. Phase moves everybody who stands together to another place, sets up two portals that anybody can look, walk and shoot through, and changes places with whoever the pistol hits. |
| Fulmar | A mail plane that sees the whole world as a flat picture, from the side, and flies and shoots in it. Everybody else sees a plane that hovers over the ground. Its ultimate takes it out of the world to build in an upgrade, and back at a place of its choice close by. |
| Vesna Cull | A swarm of up to five carrion flies, of which you fly one and change to another at any time. Each fly can be hit and has a health of its own. She stings a little, and does her real harm by letting a fly burst among her enemies. For half a second the world runs five times slower for her, and nobody else can tell where she is. |
| Paradox | A keeper of clocks who plays with time. His bullets take seconds from his enemies and make him faster, and whoever has lost twelve is thrown two seconds ahead. He splits in two and chooses which one was real, borrows himself from tomorrow, stops enemy shots in a bubble, and opens a window into the fight as it was five seconds ago: what he changes there changes the present. |
| Aldane | The Pallid Regent, a tall thing in torn yellow robes, with a crown of thorns, a broken mask over a mouth full of needles, and eight finger legs under the hem. Whoever looks at him goes mad, in three acts, and recovers by looking away. He writes into the script what an enemy may not do, draws a curtain nobody can see through, and leaves his empty robes behind. |
| Sexton Vane | The Pendulum, a gaunt bell-ringer with a split bell for a hood, who drags its clapper behind him on a chain. He has no attack: the clapper swings after the mouse, and only its speed hurts. He can throw it, swing himself around it, change places with it or be dragged along. |

Nobody has their ultimate when a round starts. It takes 20 seconds of fighting until it is ready for the first time, 25 for Orsin, Vesna Cull and Paradox, 30 for Fulmar, 37 for Vorago, 15 for Grudge and Ambrose Pell and 10 for Strafe, and every round starts that wait anew. Hask's starts empty and charges by light, which takes about 20 seconds in most fights. After a use it takes much longer: from 24 seconds for Grudge up to 100 for Orsin and 112 for Vorago. Grudge also needs a full rage meter, and Orsin can still sacrifice monsters to call a legend sooner.

Orrek's abilities:

| Ability | What it does |
|---|---|
| Rend (left click) | A sword blow that leaves one Hollow Cut. Up to eight fit on an opponent, and they close by themselves after seven seconds without a new one. |
| Quick Draw (left click, sword in its sheath) | A longer, wider and stronger blow that leaves three. He starts every round with the sword in its sheath. |
| Marrow Lance (1) | A lance of bone that goes through everybody, slows and leaves two cuts. |
| Still Water (2) | Puts the sword away and waits. The first blow or shot within 0.7 seconds does nothing to him; he steps to whoever it came from and strikes back. |
| Nothing Left (3) | Puts the sword away, and every cut on every opponent opens. Each one hurts them and heals him a little. All eight on one opponent also stun. |
| Famished Rush (Space) | A dash that can't be hit and leaves two cuts on whoever he passes. |
| The Last Stroke (R) | One long step through everybody in his way. Then he slowly puts the sword away, and all cuts open deeper. |

The marks on an opponent's health bar show how much of it the open cuts would take.

Holgrun's abilities:

| Ability | What it does |
|---|---|
| Cleave (left click) | A slow, heavy chop. A boulder that it hits rolls to where he points, hurts and stuns whoever it meets, and comes to rest there or breaks. |
| Fault Line (1) | A slam and a shockwave that stuns. A boulder rises where it ends. |
| Hew (2) | Pulls a boulder out of the ground. It stops people and shots until it is broken or 16 seconds are over. Two charges, and four boulders at most. |
| Stone Supper (3) | Eats a boulder next to him: some health, and a shield for five seconds. |
| Iron Charge (Space) | Carries along whoever he hits. If a wall or a boulder is in the way, they are hurt again and stunned for longer. A boulder in front of him rolls ahead. |
| The Pit (R) | Leaps and slams down. A ring of stones shuts in everybody near him, himself too, and each of the stones can be batted inwards. |

A boulder that hits another passes its push on to it. Opponents can break boulders, but not bat them.

Grudge's abilities:

| Ability | What it does | At full rage |
|---|---|---|
| Sawed-off (left click) | A fan of six pellets. Two shells, then he reloads by himself. | Eight pellets, faster reload |
| Barbed Knife (1) | A thrown knife that leaves a wound that bleeds for 8 seconds. Every knife that hits adds a stack, without a limit, and starts the 8 seconds again. | Three knives in a fan, a stack for each |
| Grit (2) | A third of the damage he takes arrives late, shown dark on his health bar. Grit wipes most of it away and shoves enemies back. | Wipes all of it away |
| Carve (Space) | A dash that cuts whoever he passes. | A shadow repeats the cut |
| Settle the Score (R) | Only at full rage: leaps to the pointer and slams down. Anyone left with a fifth of their health or less dies. | |

Tack's abilities:

| Ability | What it does |
|---|---|
| Weapon (left click) | The Splitter maul is always there. The Brad pistol, Longspan rifle, Stitcher SMG, Twin Joist shotgun, Plumbline sniper and Wrecker launcher have to be found. Each has its own magazine. |
| Nail Bloom (1) | A nail grenade. Has to be found, up to four. |
| Build (2) | Wall, window, doorway, floor, ramp or roof on a grid. Walls stop shots and sight until they are shot down, a window lets both through, a floor makes him faster and a ramp stronger while he stands on it, and a roof hides him below it. |
| Pocket (3) | What he found of these: Guard Bottle (a shield), Bandages (health), Smoke Can, Floor Teeth (a trap) and a Spring Pad that throws him ahead. Each use takes one. |
| Rift (R) | He tears the ground open, steps through and comes out 20 metres above the map, hanging from his glider. From up there the whole map is on the screen, and the view closes in on the way down. The glider flies to the place that was pointed at, from one corner of the map to the other if need be. WASD steers it by hand, and holding the left mouse button dives. Nobody can hit him up there or be hidden from him, and walls don't stop him, but everybody sees him, except Hask in his darkness, and a ring shows where he will land. Takes up to eight seconds. |
| Dodge roll (Space) | A quick roll. |

Tack's chests:

- Five wait at random places when a round starts. A new one turns up every eight seconds while fewer than five are left.
- He opens one by walking into it, and picks up what falls out by touching it. Marks at the edge of the screen show where the nearest ones are.
- Everything found is gone in the next round. Nobody else can open chests, but opponents may snatch the bandages and bottles that fall out.
- With two Tacks in a fight, both can open every chest.

| Weapon rarity | Colour | Damage | Nail Tin (small chest) | Bloom Cache (large chest) |
|---|---|---|---|---|
| Common | Grey | normal | 60% | 15% |
| Rare | Blue | +20% | 29% | 45% |
| Epic | Purple | +45% | 9% | 32% |
| Mythic | Gold | +75% | 2% | 8% |

A weapon he already has is only worth picking up if it is rarer.

Hask's abilities, and what they are while he is the Hush:

| Key | Hask | The Hush |
|---|---|---|
| Left click | Pistol | Claws |
| 1 | A heavy claw | A long leap that crashes down |
| 2 | Trail camera: three to place one after another, and each comes back after 8 seconds. Up to three stand at once. You see the picture of one of them at the side of the screen | Listen: you hear everything everywhere for a few seconds, even somebody who stands still |
| 3 | Vivid mode on or off: while it is on, all his cameras light up everything in front of them | Howl: slows opponents and makes him faster |
| Space | Dodge | Slip away |
| R | Hush form: turns into the wolf for 12 seconds. The wolf takes 40% less damage, and 30% of the damage it deals comes back as health | Turn back |

The Hush is blind. You see the arena dimly, but no opponents, shots or traps. Every noise puts a light on the place where it was made, and the light fades within a second or two. Steps carry about 8 metres, blows and dashes 14, and shots, thrown knives and explosions the whole arena. Whoever stands still and does nothing can't be found. When somebody hunts you as the Hush, pale rings on the ground show which of your noises he has just heard. A bot that plays the Hush knows no more than you would.

Hask is a fighter for the dark. You only see what his searchlight falls on and the ground right around him, and walls and pillars block the light. Opponents are not in the dark; they see as well as ever.

His cameras show you what is in front of them. The wheel changes to the next one, T or a click on the wheel gives its picture the whole screen. He stands still then. Moving, attacking or being hit brings back the usual view, but vivid mode works from there. Cameras do not uncover anything in the arena by themselves. Vivid mode stays on until you press the key again, for new cameras as well and into the next round. While it is on you see the whole area in front of them in the arena too, wherever you are, and everybody there gets a stack every second. Several cameras on the same spot count once.

Whenever somebody who is lit is behind him, his neck gets cold and he runs 27% faster, as fast as the Hush.

His ultimate charges by light. Without any it charges at a quarter of the usual speed. Every stack of Lit on any opponent makes it faster, up to three times the usual speed. The box of the ultimate shows how far it is, and glows while it charges faster than usual.

The searchlight adds a stack of Lit for every quarter of a second in it. The stacks wear off one by one, one every 3 seconds. With each you take 0.5% more magic damage from everybody. Each also makes your noises carry 5% farther and lets the Hush hurt you 2% more, but only the first 20 count for that. The Hush hears lit opponents breathe. At 40 stacks, about 10 seconds of light, you are stunned for 2 seconds, and then all of them are gone.

Orsin plays with a deck. It is put together at random when the match starts: six monsters, three traps and three spells. He holds up to five cards, begins each round with four and draws one every 5 seconds. A used card goes to the discards, which are shuffled into a new pile when the old one is empty. Every 18 seconds he is offered three new cards. Hold G and turn the wheel to choose one, or the marked one joins the deck after 12 seconds. The deck keeps its new cards for the whole match, up to 24.

| Ability | What it does |
|---|---|
| Card throw (left click) | A spinning card. One in three leaves a paper cut, which bleeds and stacks up to three times. After ten he shuffles for 1.4 seconds. This never uses up cards from his hand. |
| Grow (right click) | The card in flight grows and stays in the air for about six seconds, less while you stand on it, if nobody breaks it before. It shoves everybody away. Grow another one over it to stack them, up to three high: that works again after 2.5 seconds, and the stack stays for another six. |
| Monster (1) | Calls a monster from his hand, up to three at a time. |
| Trap (2) | Lays a trap from his hand on the ground. |
| Spell (3) | Uses a spell from his hand. |
| Legend (R) | The Ossuary Regent, Solenne or Vhal fights beside him for a while. Before it is charged, he can sacrifice the right monsters for it instead. |
| Leap (Space) | A leap. Close to a floating card he jumps onto it. Up there nothing hits him, but opponents can break the card under him, and Space is a high leap that hits whoever he lands on. The higher the stack, the farther and harder. |

Hold a card's key and turn the wheel to choose among the cards of that sort. The game shows what each one does and what it asks for.

| Monster | Kind | Asks for | What it does |
|---|---|---|---|
| Ashmoth | Winged | | Flies. While it lives, his thrown cards cut more often. |
| Inkhound | Beast | | Very fast. Its bites are paper cuts, and its howl makes him faster. |
| Briar Stag | Beast | | Charges, cuts and nearly stops enemies for a moment. |
| Candle Shepherd | Warden | | Heals him and itself. |
| Bellwarden | Warden | any monster | Rings a bell that stuns, and takes shots for him. |
| Cairn Tortoise | Stone | any monster | Very tough. Its stones burst when it is killed. |
| Cathedral Stag | Beast | a Briar Stag | Its bells stun everybody close to it. |
| Tollgate Ox | Stone | a trap on the ground and another card | Tosses enemies aside and stuns with its gate. |
| Ossuary Regent | Legend | a Warden and any other | Four arms, and a slam that shakes the ground. |
| Solenne | Legend | a Winged one and any other | Flies, throws rays from afar and calls the black sun down. |
| Vhal | Legend | a Stone one and a Beast | Bites hard and breathes fire for a long time. |

| Trap or spell | What it does |
|---|---|
| Jaw of Debts | Holds the first enemy who steps in, and leaves two paper cuts. |
| Hanging Verdict | Its chains drag enemies to the post and slow them. |
| Mirror Grave | Throws enemies away and sends their shots back for a while. |
| Bramble Cellar | Briars that reach far, cut and slow. |
| Widow Lantern | Shows enemies around it. Whoever comes close takes 25% more damage for a while. |
| Ember Writ | Burns the ground. Twice as hard for those who bleed. |
| Ninefold Blades | Nine cards circle him, then fly outward. |
| Borrowed Hour | Draws a card. Close to it his cooldowns run much faster and enemies are slower. |
| Magpie's Due | Draws two cards. |
| Wax Seal | A shield for him and all his monsters. |
| Long Winter | Freezes the ground. Enemies on it are slowed and hurt. |

Nobody takes damage from falling, Orsin included.

Bleeding, slows, stuns and the like show as small icons above the health bar of whoever has them, with the number of stacks and a line for the time that is left. Your own are also listed with names above your health.

There are two types of damage, and the numbers in a fight show which one it was:

| Type | What does it | Colour of the numbers you deal | And that you take |
|---|---|---|---|
| Physical | Weapons: everything on the left mouse button, and Strafe's AWP | Yellow | Red |
| Magical | Abilities, and all that they leave behind: traps, fire, called creatures | Violet | Purple |

Bleeding and fire have the type of the attack they came from. Some items make you deal more of one type, or take less of it.

Look away from a flash and it blinds you for a much shorter time.

Tall walls, pillars and boulders block sight. You can't see an opponent, their attacks or their health bar behind one, and the bot can't see you either. Low walls and braziers don't hide anything.
You can't hear an opponent you can't see either. Everything else comes from the left or right and gets quieter with distance.

Maud plays the ground. Her pieces stay where they are set and light up squares around them, and she sends them on with the right button.

| Ability | What it does |
|---|---|
| Pawns (left click) | Carved pawns that burst where they land. The eighth and last is promoted: a bigger burst that puts enemies in check. |
| Order (right click) | Sends the ready piece closest to the pointer there, the queen before any other. It hurts and slows whoever is in its way and lights new squares where it stops. |
| Confessor (1) | Sets a piece down, two at most. The diagonal squares around it hurt whoever steps on them, then go out. |
| Marshal (2) | A shield and a little speed. Press again within 4.5 seconds to ride the knight over walls and land on somebody. The ride shakes off every slow, stun and wound. |
| Ramparts (3) | Two towers roll out side by side, pin whoever they catch and bounce off walls. Press again to split them to the left and the right. Where they stop they stand for a while and block shots. |
| Tempo (Space) | A quick step, two charges. Each one readies the pieces for their next order a second sooner. |
| The Regnant (R) | The queen drops from above and breaks the ground open in eight directions. She takes two more orders and jumps over walls. She finishes whoever is low on health, sooner the more they are in check. |

Being in check lasts 5 seconds and adds up to three times. Each one makes every hit count for 5% more.

Ismene fights with a blade of burning thread, and most of what she does turns on where it is. While it is away she can only kick, and nothing is sent back.

| Ability | What it does |
|---|---|
| The Selvage (left click) | A cut every second. A shot that meets the blade within about a tenth of a second of the blow flies back at whoever fired it, with 80% of its damage. Earlier or later it simply hits. |
| Draw Taut (1) | Hold to charge, let go to lunge and cut. A full charge takes 0.7 s, cuts wider, harder and slows. If the cut hits, the cooldown is 4.5 s instead of 6. Holding it stops nothing; only the cut itself sends shots back. |
| Cast Off (2) | Throws the blade like a boomerang. It never stops or sticks: it cuts through people, glances off walls and comes round in wide bends for as long as you like. Press again to pull it back through walls and people. |
| Work basket (3) | Five tools, each with its own cooldown. Hold the key and turn the wheel to choose, let go to use. |
| Long Stitch (Space) | A line to the pointer that pulls her there, over water and low walls. Two charges. |
| Loose Ends (R) | Five Pinwasps with short blades tear loose and hunt for ten seconds. They fly and look over walls, share opponents out, circle them and dart in. One solid hit brings a wasp down, a dart can be sidestepped, and a dash leaves them behind for a while. |

| Tool | What it does |
|---|---|
| Moth Hole | Drags opponents in, swallows their shots, then snaps shut. |
| Distaff | Winds up for half a second, then burns across 22 metres. The beam follows the pointer slowly. |
| Thimble Cannon | A shell that bursts wide and throws everybody back. |
| Snag | A trap that hurts and holds whoever comes close. Two at a time. |
| Lacestar | Hangs in the air and fires six rays at once, three times. Lines on the ground show where. It can be shot down. |

What rolls along the ground, such as Maud's towers and Holgrun's fault line, is too heavy to be sent back.

### Vorago, the long serpent

Vorago always crawls on. It turns towards the pointer, or to where the move keys or the left stick point. The body follows the way the head took, so a fight is about where you lead it: around people, across their way, or between them and their exit.

| Ability | What it does |
|---|---|
| The Long Body (passive) | Whoever touches the body gets hurt, and can climb over it for a moment afterwards, so it can't lock anybody in. Shots stop at it. Blows, shots and blasts only hurt when they reach the head, which is long and takes 20% more damage. A full-grown body is 26 metres long, more than a metre thick, and hurts about twice as much. |
| Windfall (1) | A big orb appears right in front of the head, worth twelve small ones. |
| Undertow (2) | The jaws open and everybody close by is dragged to the head, or against the body if that is in between. Reaches 4 metres, more than twice as far when full-grown. |
| Carapace (3) | Plates snap shut around the head for 1.2 seconds. Nothing hurts it, shots stop at it, and touching it hurts like touching the body. Every 16 seconds. |
| Glowrun (hold Space or left click) | Sprints at 1.6 times the speed. The body glows and shrinks for as long as it lasts, and half of what it loses stays behind as orbs. |
| The Dry River (R) | A sandstorm blows towards the pointer for five seconds. It carries every enemy within 20 metres that way, and Vorago too. Whoever it presses against something is ground down until they get away. |

Small orbs lie all over the arena and come back after a while. Only somebody who plays Vorago sees them. The yellow bar above the health shows the size. When a Vorago dies, its body turns into orbs, and every round starts very small again.

With a controller: left stick to steer, RB for Windfall, LB for Undertow, LT for Carapace, Y for the storm (the right stick says where it blows), and hold A or RT to sprint.

### Aldane, the Pallid Regent

**Madness.** An enemy who aims towards Aldane, within 14 metres and with nothing in the way, goes mad, slowly: eighteen seconds of looking bring it to 100. A little over a second after looking away it begins to fall again, and an empty head takes twenty-five. It is an effect like Bleeding or Lit, with an icon and its number above the health bar, and two marks below the icon where the first and the second act begin. Whatever takes harmful effects off takes it off as well. The madder an enemy is, the more magical damage hurts: 30% more at 100, and half of that at 50.

The one who goes mad sees it happen: the ground breathes and doubles, black lines crawl over it, the edges of the picture fold up like a kaleidoscope, eyes open there, and stains spread in which light is dark. The third act begins with the whole picture falling into a spiral around Aldane. He, his copies and one's own fighter always stay clear enough to play. For everybody else the world twists around the one who is mad, who comes apart into three, then four, then five. Calmer flashes, in the settings, make it slower and weaker.

| Act | From | What the enemy gets |
|---|---|---|
| First | 30% | Sees two copies of Aldane beside the real one. They do no damage, but they walk about as he does, each its own way, and strike whenever he strikes. Every few seconds all of them are gone for a blink, and some come back elsewhere. |
| Second | 60% | Three copies, and he flickers from place to place. For a blink now and then the health bars and abilities show something else. |
| Third | 100% | He takes off the mask, and four copies walk around the enemy on all sides. They bleed now: whatever hits one stops there, throws it back and takes some of its health bar, which is as made up as everything else. Only the real one dies. Nothing on its screen can be believed: health bars show made-up health, abilities that are ready seem to wait and the other way round, words stand where the seconds were, pictures, keys and items are in the wrong places, names, scores, damage numbers and the clock lie, and all of it sways and melts. The keys still do what they always do. It lasts until Madness is below 75, so for as long as the enemy keeps looking. |

| Ability | What it does |
|---|---|
| Tatters (left click) | Three strips of cloth that fly out and come back, and hit both ways. Six before a reload. |
| Script (1) | Opens a page with the abilities of the enemy closest to the pointer, and the dash. Click one, or press its key. For six seconds that enemy may not use it: the first time it does so anyway costs 24 damage and 25% madness, and ends the ban. The enemy sees which one it is. The page stays open for four seconds and the fight goes on behind it. Press 1 again to close it without choosing. |
| Pallid Mask (2) | Holds up the mask for two seconds. Every hit from the front gives the attacker 13% madness. |
| Stage Curtain (3) | A curtain seven metres wide, for six seconds. Nobody on the other team can see through it. Shots and people go through. |
| Exit Stage (Space) | Collapses, and stands up again a short way off. The empty robes stay for five seconds and look like him to the enemy. |
| Lost Carcosa (R) | Two suns and black stars over 6.5 metres for six seconds. In there looking away does not lower the madness, and Tatters also come from the edges. |

Against him: glance, shoot, look away, and in the third act trust your fingers and not your eyes. Or get close, he is fragile and has only one way out.

### Sexton Vane, the Pendulum

**Momentum.** The clapper hangs on three metres of chain and follows the mouse, but it is heavy and comes along late. How fast it is when it meets somebody is all that counts: at a walk it does next to nothing, at half speed about 11 damage, and at full speed 38, a third of most health bars. The ring around his feet fills with its speed, and turns to ember at full speed. Each hit takes more than half of its speed away, and a stone wall nearly all of it. What can break is hit like with a hammer.

**How to swing.** Keep the pointer a little ahead of the clapper, about a quarter of a turn, and lead it around. A pointer that runs too far ahead pulls it back, and it stops. An even circle gets to about four fifths of full speed. The rest has to come from somewhere else: a shorter chain at the right moment, his own speed, Anchor, or Ride. If a wall is between him and the clapper, he can't pull, and after half a second it comes back by itself.

| Ability | What it does |
|---|---|
| Reel (hold left click) | Hauls the chain in to half its length, which makes the clapper faster. Let go, and it flies outwards on a long chain again. |
| Let Go (1) | Throws the clapper the way it is moving, not where you point. It hits like a swing of that speed, and lies where it stops. He has nothing to fight with until he walks over it or calls it. |
| Come Home (1, while it is away) | The clapper comes back to him in a straight line, through walls, for 12 damage on the way. |
| Anchor (2, hold) | Sinks the clapper into the ground or a wall, up to five metres away, for 10 damage and a slow close to it. He swings around it, faster and faster, for two seconds at most; the walking keys choose which way round, and left click pulls him closer. Let go, and he flies on with that speed, and so does the clapper. |
| Counterweight (3) | He and the clapper change places, and both keep their speed. Works on a clapper that was thrown, too, however far away it lies. |
| Ride (Space) | The clapper drags him along, as fast as it is moving. A slow one barely moves him. |
| Death Knell (R) | For six seconds the clapper is easier to swing, and every hit at full speed makes the next one 30% stronger. A weaker hit or a wall ends it. |

Against him: stay right next to him, where the clapper has no room. Fight close to walls. And rush him when he has let go of it.

### Phase

| Ability | What it does |
|---|---|
| Fallout (left click) | A canister that flies through walls, obstacles and people and hurts everybody in its way. At the end of its 9 metres it becomes a radiation cloud that stays for 12 seconds. Both do magical damage. Up to 10 clouds at a time, one more replaces the oldest; six canisters before a reload. |
| Displacement (1) | A charge that goes off at the pointer, or against the first thing it hits. Everybody within 3.2 metres is moved to that spot at once and slowed for a moment. That includes friends, and Phase when close enough. |
| Portal (2) | Puts up one end of a portal, then the other. Each shows what is on the other side. Anybody who touches one, from any side, comes out on the far side of the other with the same speed. Every shot goes through as well. They stay for 30 seconds, and a third one replaces the oldest. |
| Switcharoo (3) | Draws a pistol with one shot. Phase and whoever it hits change places. Friends are not hurt by it. |
| Slipstep (Space) | A short, quick dash. |
| Critical mass (R) | A slow orb that bursts. Once it has gone through a portal it does twice the damage. |

Opponents can use the portals as well. Clouds and what is left on the ground stay where they are when somebody is moved.

### Halden Roe in first person

Whoever plays Halden stands in the arena instead of looking down on it. Nobody else notices anything: they see him from above like any other fighter. He can look over low walls and shoot over them, but he has no eyes in the back of his head. An opponent behind him he has to hear.

| Control | Action |
|---|---|
| WASD | Walk forwards, backwards and sideways, seen from where he looks |
| Mouse | Look around |
| Left click | Fire |
| Right click | Look down the sights. Shots spread less, he walks slower |
| 1, 2, 3, 4, the mouse wheel or V | Levy rifle, Cutpurse SMG, Doorman shotgun, Last Word sniper |
| R | Reload |
| Q | Sounding Stake |
| E | Three Needles. Hold it and press 1, 2 or 3, or turn the wheel; let go to use |
| F | Core Rounds |
| Space or Shift | Slide |
| T | Way Out |

With a controller: right stick to look, RT to fire, LT for the sights, RB, LB and B for the three skills, Y for Way Out, X to reload, A to slide and the D-pad left and right for the guns.

| Ability | What it does |
|---|---|
| Levy rifle | Automatic, 28 rounds. Full damage up to 8 metres, 40% from 18 metres on. |
| Cutpurse SMG | 32 rounds, very fast, hardly slows him down. Full damage up to 4.5 metres, a quarter from 11.5 metres on. |
| Doorman shotgun | Eight pellets a shot, five shots. Strong up close: full damage up to 3.5 metres, a tenth from 9.5 metres on. |
| Last Word sniper | Four rounds. One goes through everybody in its way. Only true through the scope. Full damage up to 14 metres, half from 32 metres on. |
| Sounding Stake (Q) | A sensor in the ground. He sees everybody within 9.5 metres of it, through walls. Two at a time, and they can be shot to pieces. |
| Three Needles (E) | Red Draw heals and then slows him, Quickwire makes him faster but easier to hurt, Deadhand makes his guns hit harder and him slower. |
| Core Rounds (F) | For six seconds his bullets go through walls and keep about two thirds of their damage. |
| Slide (Space) | Quick and low. The gun in his hands is loaded when he gets up. |
| Way Out (T) | A green flare marks his exit, and everybody sees it. If he reaches it in time, it heals him, shields him, loads every gun and makes him hit harder for a while. |

His bullets have no maximum range: they fly until something stops them and only lose damage on the way. Every gun keeps its own bullets, and hits in the head hurt more.

### Ambrose Pell and his songs

A beat runs through the whole round. You hear it, and a ring closes on the circle around Pell with every one of them. Press the attack as the ring meets the circle. Right on the beat it does three times as much as off the beat, close to it twice as much. Holding the key or hammering on it never finds the beat.

Between his songs the organ plays music of its own, larger with every step of your run of notes. After every twelve beats it swells for four. A second ring comes closer before that, three pipes rise behind him, and while the ring burns, attacks right on the beat do 35% more: that is the moment to strike.

| Ability | What it does |
|---|---|
| Downbeat (left click) | A blast from the pipes. Right on the beat it is large, fast and goes through everybody. |
| March of the Drowned (1) | A song that attacks. The first key fires a lance, the second three shots, the third one that bursts. The last chord sends out a wall of sound. |
| Low Water Lullaby (2) | A gentle song. Every note heals him and hurts and slows whoever is close. Hold the long notes. The last chord gives a shield and pushes everybody away. |
| Loose Bones (3) | A quick song that makes him faster. Bones drop left of the pointer, on it and right of it. The last chord stuns. |
| Upbeat (Space) | A quick step, also in the middle of a song. On or close to the beat nothing can hit him on the way, and right on it the air bursts where he stood. |
| The Unresolved (R) | The great organ rises around him for the greatest pieces, with a last chord that breaks over everybody nearby. |

Every ability has many songs: eight marches, eight lullabies, eight dances and six pieces for the great organ. Which one comes is up to chance, and none comes again before you have heard the others. Some are his own, some are old tunes such as Dies Irae, Drunken Sailor, Swan Lake or Bach's Toccata. [assets/songs/README.md](assets/songs/README.md) says how to add one: it is a single file.

A song begins one or two beats after the key, with Easy a beat later still, so that there is time to find the keys. Its notes fall from top to bottom in three lanes, one for each skill key: 1, 2 and 3 (on a controller, from left to right, LT, LB and RB; RB and LT change places while a song plays). Press the key as the note reaches the line. The lanes get lighter when an opponent stands behind them. A note with a tail has to be held. The attack, the step, items and the ultimate work during a song as well; the ultimate ends it with its chord.

An organ needs wind, and mistakes let it out. The gauge to the left of the lanes shows how much is left. A wrong key costs 12 to 13% of it and jams for a moment, a note that goes by 6 to 7%, and every note right on time brings a little back. When it is empty, the song breaks down: no chord, the whole wait, your run is gone, and no song for three seconds. So pressing all the keys at once loses the song within a few notes.

You choose how you play, above your health bar. The choice is kept for the next time, and counts from the next song on.

| Choice | Key | What it changes |
|---|---|---|
| Slow, Medium or Fast | Mouse wheel or V (D-pad left and right) | A song starts with 90, 106 or 120 beats to the minute and ends with 116, 144 or 164. Medium does 5% more than Slow, Fast 12% more, and faster songs also hit more often. |
| Easy or Hard | G (B) | Easy never asks for two notes at once and forgives more: right on time is within 80 thousandths of a second, close within 130. Its notes are fewer, and each one does more. The band plays the others softly. Hard has all the notes, forgives 65 and 115, and does 6% more. |

A song has eight parts of eight beats, the ultimate six. Each part that you play at least half of makes the next one faster and everything Pell does stronger, 12% the first time and a little less with each further one, half as much again at the end, and another pipe rises behind him, for everybody to see. The lanterns and fires of the place beat with a song as well, more and more the louder it is. A weaker part changes nothing, and a song of which hardly anything is played falls apart. For two and a half seconds after a song half of that lasts, so that the next one can go on from there.

Whoever has played at least four fifths of a song well gets an encore: the song goes on, faster than ever, and its last chord goes on growing. There are up to two of them, each after four beats of rest that are counted down. End it with G before it breaks down, or lose the chord.

G (B) during a song ends it right away with its last chord. The chord is as strong as what you have played so far, and the wait for the key is shorter too: a third after a moment, all of it after the whole song. It only begins when the song is over. A whole song without any mistake shortens it by a third.

6, 14 and 26 notes or blows in a row make everything he does 5%, 10% and 15% stronger. A mistake costs one step of that, and so does silence.

If you always come a little late or early although you press with what you hear, move "Beat timing" in the settings. Wireless headphones need more of it.

### Fulmar and its flat world

Whoever plays Fulmar sees the arena cut open, like a page: north is up, tall walls are stone, and whatever only stops feet, such as a low wall or the water, is an iron grating that shots go through. It is the same arena and the same fight, only drawn differently, and only for that player. The fog of war is the same too.

The plane moves in all directions, but its guns only fire where the nose points. The mouse wheel or V turns it by a quarter: up, left, down, right (on a controller X, or left and right on the D-pad; the wheel and the D-pad go both ways). It never turns by itself or stops in between. A round starts with the nose towards the opponent's side.

| Ability | What it does |
|---|---|
| Nose Guns (left click) | Two rounds at a time, always straight ahead, up to 8 metres. No ammo and no reload, but they get hot: three seconds of firing without a pause, and they are silent for three. |
| Heavy Rocket (1 or right click) | A slow, heavy rocket towards the pointer, whichever way the nose looks. It bursts at whatever it meets. The plane carries three; one comes back every 5 seconds. |
| Air Storm (2) | The plane rolls for two seconds. The wind pushes everybody within 5 metres the way the nose points, hurts whoever it presses against something, and sends shots back. The guns keep firing. Ready again after 30 seconds. |
| Rocket Boom (3) | Sets off the rocket wherever it is, in a wide blast. Without a rocket in the air it does nothing and costs nothing. Three upgrades put something else on this key. |
| Afterburner (Space) | A short burst of speed. Nothing can hit it on the way. |
| Off the Page (R) | It climbs into the sky, where nothing reaches it, and has seven seconds to take one of three upgrades. Then it has three seconds to choose where to come back, no farther than 6 metres from where it left; meanwhile everybody sees it circle up there, faintly, and then dive to a ring on the ground. |

Off the Page is ready for the first time after 30 seconds of a round, and again after 60, and a second sooner for every 10 damage dealt. An upgrade can be taken early, which goes straight on to the choice of the place. If the time runs out, the marked one is taken. Upgrades last for the whole match:

| Upgrade | What it does |
|---|---|
| Another Barrel | The nose guns fire one more round at a time, side by side. Up to 2 times. |
| Hot Barrels | The nose guns fire 15% faster, and get no hotter from it. Up to 3 times. |
| Heavy Rounds | The nose guns hit 15% harder. Up to 3 times. |
| Spare Rocket | Carry one more heavy rocket. Up to 2 times. |
| Plating | 18 more health. Up to 3 times. |
| Patch Crew | The hull closes by itself: 0.9 health per second. Up to 2 times. |
| Bigger Engine | Flies 7% faster, and the afterburner is ready 15% sooner. Up to 2 times. |
| Warhead | The heavy rocket does 20% more damage in a blast 20% wider. Up to 2 times. |
| Twin Rack | Two heavy rockets at once. Setting them off sets off both. |
| Seeker Head | The heavy rocket bends a little towards an opponent ahead of it, by 15 degrees a second. That helps a near miss, and is easy to dodge. |
| Eye of the Storm | The air storm reaches 20% farther, hurts 25% more, and is ready 12% sooner. Up to 2 times. |
| Cluster Boom | In the place of your third ability: the rocket goes off and throws eight hot splinters to all sides. |
| Swarm Rack | In the place of your third ability: five small rockets that find their own way. |
| Sun Lance | In the place of your third ability: a lance of light straight ahead, through everybody. |
| Overcharge | Your third ability, whatever it is, does 20% more damage and is ready 15% sooner. Up to 2 times. |

### Vesna Cull and her flies

A round starts with three flies, and there can be up to five. You fly one of them. Those really close to it come along (within 1.4 metres, and until they are 4 metres behind). All others stay where they are and let you see what is around them. A fly you have sent somewhere stays there too, until you have been away from it and come back. None but the one you fly fights, except during the ultimate. The row of cells above the health bar shows every fly and how much is left of it: gold is the one you fly, pale edges mark the one a right click takes, darker ones wait somewhere. The small map shows where they are and what they see, and an eye opens under a fly that waits. It turns red when an enemy comes near.

Each fly has a health of its own, about a fifteenth of Vesna's. Whatever hurts a fly hurts Vesna as well, but never by more than the fly had left, and one blow that catches several flies costs her only as much as the worst of it. She has lost the round when her own health is gone. The bar above the fly she flies is that fly's own, and the thin strip below it is what Vesna has left; when that is less than a full fly, no fly shows more than it. If only the last fly is lost, the next one hatches by itself as soon as One More is ready.

**Dread.** Red eyes open around an enemy whom the flies frighten, up to ten of them, and each one makes everything the flies do to that enemy 5% stronger. The number also stands above their health bar. There are two ways to open them:

- **A surprise.** A sting adds two and a burst four, and they count for that very blow. It is a surprise if the enemy has had this fly in view for less than a second (it came around a wall, out of the grey cloud, or has only just hatched), or if you changed to it less than a second ago. The same enemy can be surprised every 1.5 seconds. The first blow within 1.5 seconds after Between Two Ticks is always a surprise, even for somebody who has just had one.
- **A swarm.** While two or more flies are within 3.5 metres and in the enemy's view, an eye opens every now and then: one in 2.5 seconds with two flies, one in about 0.6 seconds with five.

When the swarm is gone they close again, one every 1.6 seconds.

| Ability | What it does |
|---|---|
| Coffin Nail (left click) | A sting: the fly darts at the enemy you point at, up to 1.1 metres, and back again. |
| Switch (right click, wheel or V) | Right click changes to the fly closest to the nearest opponent; a mark on the ground shows which one that is. Pressed again right away it goes to the next closest. The wheel and V go through all of them in turn. |
| Last Rites (1) | The fly swells for half a second and bursts, with heavy damage to everybody within 2.5 metres. The fly is gone and you go on in the next one. It costs no health. Ready again after 5 seconds, whichever fly you are in. |
| One More (2) | One more fly hatches. Ready every 4.5 seconds. |
| A Place for Each (3) | Each click sends one of the other flies to the pointer, while you go on flying. The closest one goes. Pressed again, it shows the whole map, so you can send them anywhere, and a third time it calls all that have no new place yet to where you are now. Right click ends it early. |
| Between Two Ticks (Space) | For half a second you see the world five times slower, and fly at your normal speed. The next tenth of a second it runs five times faster, and then you are level with everybody else. You can only move meanwhile, and this fly can't be hurt. Enemies see a thick grey cloud with a bright edge, as wide as you can have come, and your real place after 0.6 seconds. You see its edge, too. |
| The Hundred Eyes (R) | For six seconds every fly hunts the enemies near it, stings them, and bursts when it is badly hurt, when that finishes somebody off, but then no more flies than it takes. Every other one also bursts when the hunt is nearly over. All flies take half the damage. It gets dark, and eyes open in the ground around her that close one after the other as the time runs out. |

### Paradox and his time

**Seconds.** Every bullet leaves a second on whoever it hits, shown as a dial around the feet and a number above the health bar. For each second that all your enemies carry together you shoot, dash and recover 8% faster, and your ultimate comes sooner, up to 96%. The strip above your health shows how much that is just now. They run out quickly, one after the other. Each one also makes your bullets hit that enemy 8% harder. Whoever carries twelve is thrown two seconds into the future: gone until then, and back at the same place without any seconds. The two lost seconds strike them all at once as they return, for 24 damage. You stay at full haste while they are gone, and a dial shows where and when they come back. The mark in front of you is how far your bullets go; it turns gold when somebody is close enough.

**The window.** What makes the ultimate work is that the game really keeps the last five seconds: how everything was, and every key that everybody has pressed since. The window shows the fight as it was, and for the five seconds that it stays, that fight goes on behind it as white outlines. Walk or shoot through, and you are really in it. When you have changed something there, all the presses since then are played once more in that changed past, and what comes of it takes the place of the present: health, places, cooldowns, picked up items, and who has fallen. In there everything looks like an old photograph, only you keep your colours. Lines show where your enemies are about to go, red arrows where they will strike. Touch the window or press R to go through it, either way. When it closes, what has changed flies out of it to whom it concerns, and a list says what it was. Yours is the only story that isn't told again while you are inside. The replay never opens a window, and there are never two at once.

| Ability | What it does |
|---|---|
| Borrowed Seconds (left click) | A quick pistol. Each hit leaves a second. |
| Crossroads (1) | For three seconds there are two of you, one the mirror image of the other. Both walk and shoot, for 60% of the damage each, and can do nothing else. Press again, or wait, and the one closer to the pointer is real. What the other one suffered never happened, what it hit stays hit. If one of them falls, the other is the real one. |
| Dress Rehearsal (2) | You are out of the world for three seconds and show what you are going to do. Then you are back where you began, and a second self does exactly that, with 80% of your damage, while you play on beside it. It takes only 40% of the damage. |
| Loan from Tomorrow (2, after the wheel or V) | Your self from tomorrow steps out of a window, fights beside you for four seconds the way a Normal bot does, and leaves through another. It takes only 40% of the damage. Then you have six seconds to go back to the first window. There everything waits for a second and a half, so that you see what is coming. Then you repeat what it did: white outlines show you where to be and when to shoot, a moment ahead. Each half second that you get wrong costs 4.5% of your health, at most 30% in all, and never the last of it. Not going at all costs those 30% as well. If your other self falls, you owe nothing. |
| Stopped Minute (3) | Time stops in a bubble around you for five seconds, and it goes where you go. Enemy shots hang in it. Once it is over, or its edge has moved off them, they go on along the same way at the same speed. Arrows show where each will go. Your own shots fly as ever. Enemies move at half their speed there; they can still fight, dash and be hurt. While you hold the key it grows, from 2.2 up to 7.5 metres. At 7.5 metres it stays that wide until its time is over. |
| Skipped Beat (Space) | A short dash. Nothing can hit you in it. |
| Five Seconds Ago (R) | Opens the window. |

## Items

Before each round the shop opens. Both players get gold and spend it: 1,000 before the first round, 1,500 before the second, 500 more each time after that up to 3,000, and 300 extra for whoever lost the last round. What you don't spend stays yours. Items last for the whole match.

- There are four tiers. They cost 500, 1,250, 2,500 and 4,500 gold. Items of a fifth tier are never sold, you [fuse](#fused-items) them.
- You carry up to six items, three of them active. Active items go on the keys Z, X and C in the order of their places. Passive items work by themselves, many of them with a cooldown.
- Some are built from a cheaper item. If you have that one, you only pay the difference and it makes room for the new one.
- Click your own items to sell them: for the full price while the shop you bought them in is open, later for 60% of it.
- Against the bot the shop stays open until you press Ready. If you could still buy something that suits your fighter, the first press only says so and the second one starts. Online it closes after 40 seconds (60 before the first round), or as soon as everybody is ready. You see what the others buy.
- In training everything is free. B opens the shop at any time, and the fight waits.

The shop has six pages, and Q and E go through them:

- **Recommended** has items that suit your fighter: what to buy first, then, and at the end, and some for certain opponents. "Use as my build" makes your own build out of them.
- **My build** has up to 24 items in the order you want to buy them, sorted into categories. Every fighter has a build of its own, and the game keeps them. The next item is marked, and a click buys it. A small sheet of paper on an item means that there is a note on it, which you read beside the page when you point at the item.
- **Weapon**, **Body** and **Abilities** show the items of one group.
- **Fusions** shows every fused item, its parts and its quest. Click a part to buy it right there.

Press **Edit** to change your build, and "Done" or Esc when you are finished. Until then nothing on the page changes it by accident. While you edit:

- Click an item below to put it into the category with the bright plus sign. The plus sign of another category makes that one the bright one.
- **Fusions**, below the three groups, has the fused items. Put in the fused item itself; its parts come along by themselves.
- Drag items to change their order or their category. A right click takes one out. On the other pages a right click adds an item or takes it out, and the number on an item is its place in your build.
- Click an item in the build to write a note on it, up to 100 letters.
- For an imbue item you also choose which ability it is for. The game asks when you put it into the build, and a click on the item changes it later. When you buy that item, in the shop or in a draft, the ability glows and says "Suggested". You can still take another one.
- "Add a category" makes a new one, up to six. Click its name to rename, move or delete it. The items of an optional category are for some matches only, so they are never marked as the next one.
- "Undo" takes back your last changes, "Clear" and "Paste a build" too.

A fused item in your build shows its parts as small pictures below it. The next part you lack is marked, and a click on the fused item buys that one; a click on a small picture buys that part. On the other pages, a red ring with the number of the fused item marks its parts. Once you carry all of them, you see how far the quest is, and the build goes on with what comes after it, but leaves the parts alone. When the quest is done, the item says "Fuse", and a click fuses it.

To share a build, choose "Copy to share" (or press Ctrl+C) and send the line of text to a friend. "Paste a build" (Ctrl+V) finds it in whatever text was copied, also when it was made for another fighter; it takes the place of your own build, so press Edit first if you have one. Categories, notes and the abilities for imbue items come along, the abilities only for the same fighter. The builds are in `builds.json` in the folder of the settings, `%APPDATA%\voracity`.

With a controller, LB and RB change the page. While you edit, X adds an item or takes it out, and LT and RT move the chosen item of the build back or forwards, also into the next category. On the keyboard these are F, Z and X. Categories have a few ready names to choose from, but writing needs a keyboard.

In a draft nobody has gold. Before each round you get four items to choose one from, by a click or with the keys 1 to 4: one for the weapon, one for the body, one for the abilities and one of any kind.

- Everybody's four are of the same tier: I before the first round, II before the second, III before the third and fourth, IV after that. Which items they are is different for everybody, and you never get offered what you have or a fourth active item.
- Nothing is built from anything else here, you keep both.
- Once all six places are full, the new item takes the place of your weakest one. The card says which, and you may also keep what you have.
- Against the bot you have as long as you like. Between players there are 25 seconds (37 before the first round). Whoever hasn't chosen by then gets the one that suits their fighter best.

Thirty-nine regular items:

| Tier | Group | Item | Cooldown | What it does |
|---|---|---|---|---|
| I | Weapon | Whetstone | Passive | +10% physical damage. |
| I | Weapon | Quick Strap | Passive | +15% attack speed. |
| I | Weapon | Spare Pouch | Passive | +40% max ammo. |
| I | Body | Thick Hide | Passive | +22 health. Best early on, against everybody. |
| I | Body | Worn Boots | Passive | +12% run speed, -10% dash cooldown. Best if you keep your distance. |
| I | Body | Field Dressing | Passive | +0.7 health per second, +20% healing received. Best in long fights, and if you heal yourself. |
| I | Abilities | Chipped Focus | Passive | +10% magical damage. |
| I | Abilities | Clockwork Charm | Passive | -10% ability cooldowns. |
| I | Abilities | Long Candle | Passive | Effects you cause last 15% longer, shields, fire, traps, creatures and forms last 15% longer. |
| I | Abilities | Spilled Ink | Passive | +15% ability size. |
| II | Weapon | Barbed Edge | Passive, 6 s | Your next weapon hit makes them bleed for 10 damage over 4 seconds. |
| II | Weapon | Drum Magazine (from Spare Pouch) | Passive | +8% attack speed, +60% max ammo. |
| II | Weapon | Monster Rounds | Passive | +45% damage to monsters, wild ones and those that opponents call. |
| II | Weapon | Butcher's Hone (from Whetstone) | Passive | +20% physical damage, 6% of physical damage dealt back as health. |
| II | Weapon | Hair Trigger (from Quick Strap) | Passive, 7 s | +20% attack speed. After a dash you deal 20% more damage for 2.5 seconds. |
| II | Weapon | Throwing Hatchet | Active, 14 s | +8% physical damage. Throw it for 18 damage. It slows by 40% for 1.5 seconds. |
| II | Body | Iron Ribs (from Thick Hide) | Passive | +10 health, -30% physical damage taken. Best against guns and blades. |
| II | Body | Warded Cloak | Passive | -38% magical damage taken, effects on you end 15% sooner. Best against magic. |
| II | Body | Runner's Greaves (from Worn Boots) | Passive, 8 s | +12% run speed, -30% dash cooldown. When you are hit, you run 40% faster for 2 seconds. Best against those who have to get close. |
| II | Body | Effect Veiler | Active, 60 s | +9% max health, +7% magical damage. Takes every harmful effect and all of its stacks off you. Doesn't work while you are stunned. Best against stacks, bleeding and slows. |
| II | Body | Rift Stone | Active, 15 s | -8% ability cooldowns, -8% dash cooldown. Slip up to 5.5 metres towards your aim. Nothing hits you on the way. Best to get in or out in a moment. |
| II | Abilities | Grim Primer (from Chipped Focus) | Passive | +26% magical damage, 10% of magical damage dealt back as health. |
| II | Abilities | Tide Glass (from Clockwork Charm) | Passive | -25% ability cooldowns, -12% dash cooldown, -12% item cooldowns. |
| II | Abilities | Drowned Compass | Passive | +10% magical damage, +10% ability size, +30% ability range. |
| II | Abilities | Frost Phial | Active, 16 s | +6% magical damage. Shatter it where you aim for 14 damage and a slow of 50% for 2 seconds. |
| III | Weapon | Thunder Nail (from Barbed Edge) | Passive, 11 s | +12% physical damage. Your next weapon hit strikes everybody around them for 11 damage and stuns for 0.25 seconds. |
| III | Weapon | War Drum | Active, 24 s | +12% attack speed. Beat it to run 25% faster, attack 30% faster and deal 30% more damage for 5 seconds. |
| III | Weapon | Endless Belt (from Drum Magazine) | Passive | +12% physical damage, +15% attack speed, +120% max ammo. |
| III | Body | Last Flask (from Field Dressing) | Passive, 65 s | +0.5 health per second, +40% healing received. Below 30% health it heals you for 20. Best in long fights, and if you heal yourself. |
| III | Body | Shackle Breaker (from Effect Veiler) | Active, 14 s | +15 health, effects on you end 50% sooner. Break free of every bad effect, even while stunned, get back 25 health and run 40% faster for 2 seconds. Best against stuns and slows. |
| III | Abilities | Endless Wick (from Long Candle) | Passive, 8 s | -8% ability cooldowns, effects you cause last 35% longer, shields, fire, traps, creatures and forms last 35% longer. Using an ability gives you a shield of 15 for 3 seconds. |
| III | Abilities | Widening Echo (from Spilled Ink) | Passive | +20 health, +35% ability size. |
| IV | Weapon | Gallows Edge (from Butcher's Hone) | Passive, 3 s | +45% physical damage. A weapon hit that leaves them below 15% health kills them. |
| IV | Weapon | Iron Storm (from Hair Trigger) | Passive, 3.5 s | +12% physical damage, +60% attack speed, +6% run speed. Your next weapon hit tears at everybody around them for 5 damage. |
| IV | Body | Grave Refusal (from Last Flask) | Passive, once a round | +25% healing received. A blow that would kill you leaves you with 35% health and a shield of 25 for 2 seconds. It deals 8 damage to everybody around and shoves them away. Best if one mistake is enough to kill you. |
| IV | Body | Colossus Plate (from Iron Ribs) | Passive, 6 s | +10 health, -40% physical damage taken. Whoever hits you takes 10 damage and is slowed by 35% for 1.5 seconds. Best against guns and blades. |
| IV | Abilities | Black Sun (from Grim Primer) | Passive, 8 s | +35% magical damage, 18% of magical damage dealt back as health. Your next ability hit bursts around them for 22 damage and brands everybody it reaches: 18% more magical damage taken for 5 seconds. |
| IV | Abilities | Still Hour (from Tide Glass) | Active, 35 s | +15 health, -30% ability cooldowns, -18% dash cooldown, -20% item cooldowns, effects you cause last 20% longer. Stop the hour around you: 20 damage and a stun of 1.2 seconds for everybody within 5 metres. |
| IV | Abilities | Boundless Eye (from Drowned Compass) | Passive | +30% magical damage, -10% ability cooldowns, +70% ability size, +70% ability range. |

Twenty items with a rule of their own, marked with a small golden claw in the shop:

| Tier | Group | Item | Cooldown | What it does |
|---|---|---|---|---|
| I | Weapon | Seventh Toll | Passive | Every seventh attack deals double damage. |
| I | Body | Stubborn Root | Passive | Stand still for half a second to take root: until you move, you take 45% less damage and heal 3 health per second. Best if you shoot from one spot. |
| I | Abilities | Nest Egg | Active, 1 s | +0.5 health per second, -35% damage, +4% run speed. It is worth half its price and gains 8 gold per second while a round is fought. Hatch it in the shop, or in 2 undisturbed seconds of a fight: you get its gold, and for every 50 it has gained a random bonus for the rest of the match. Later rounds give bigger ones. |
| I | Abilities | Crooked Coin | Passive | An ability has a 15% chance to be ready again at once. Doesn't work for the ultimate. |
| II | Weapon | Winner's Ledger | Passive | +8% damage. Every round you win while you carry it adds a line: 7% more damage of both kinds for the rest of the match. It holds four lines. |
| II | Weapon | Marksman | Passive | +15% physical damage, -20% attack speed. Every shot in a row that hits an opponent adds 10% weapon damage. A shot that hits nothing takes it all away again. |
| II | Body | Bitter Kettle | Active, 8 s | +5 health. Keeps half of the damage you take, up to 32. Pour it out to deal that much to everybody within 3 metres. Best against those who fight up close. |
| II | Abilities | Moth Jar | Passive | Three moths keep you company and fly at opponents within 6 metres for 6 damage each. A new one hatches every 5 seconds. |
| II | Abilities | Seeing Double (from Long Candle) | Active, 120 s | Effects you cause last 15% longer. Adds half as many stacks again to every harmful effect on the opponent closest to your aim, up to 9 metres away. No effect gets more stacks than it can have. |
| II | Abilities | Slowing Hex | Active, 70 s | +8% magical damage. Hexes the opponent closest to your aim, up to 10 metres away, for 7 seconds: they are 20% slower and can't dash, leap or use anything else that moves them. |
| III | Weapon | Late Shadow | Passive | +5% physical damage. A shadow repeats every attack 0.7 seconds later, from where you stood, with 50% of its damage. |
| III | Weapon | Duality | Passive | +10% damage. Every weapon hit that deals physical damage leaves a stack on them, up to 50. For each one they take 1.5% more magical damage. They stay until the end of the round. |
| III | Weapon | Giant Killer | Passive | +10% physical damage. Every bullet that hits an opponent also deals 1% of their max health. The pellets of one shotgun shot add up to 3% at most. |
| III | Body | Way Lantern | Active, 22 s | +15 health. Leave a light where you stand. Press again within 6 seconds to return to it and get back 75% of the health you lost since. Best to rush in and get out again. |
| III | Abilities | Escalating Exposure | Passive | +10% magical damage, -15% ability cooldowns. Magical damage you deal leaves a stack on whoever takes it, one every 0.5 seconds at most and with no limit. For each one they take 1.2% more magical damage. All stacks go once no new one came for 20 seconds. |
| III | Abilities | Trading Mirror | Active, 18 s | -12% ability cooldowns. Change places with the opponent closest to your aim, up to 12 metres away. They take 8 damage and are slowed by 40% for 4 seconds. |
| IV | Weapon | Edge of Ruin | Passive | +15% damage, 8% of damage dealt back as health. The closer you are to death, the harder you fight: up to 90% more damage of both kinds, 35% faster attacks and 20% more speed. |
| IV | Body | Turncoat | Active, 1.5 s | +40 health. Turn it whenever you like. Lead side: 35% less damage taken, 10% slower. Silk side: 25% more damage dealt, 18% faster. Best if you turn it at the right moment. |
| IV | Body | Escalating Resilience (from Warded Cloak) | Passive | +25% max health. For every 1% of your health that is missing you take 1% less magical damage, up to 99%. Best against magic. |
| IV | Abilities | Red Thread | Active, 60 s | +10 health, +20% magical damage, -12% ability cooldowns. Deals 10 damage to an opponent within 9 metres and ties them to you for 6 seconds. They suffer half of the damage you take, and can't get farther away than 6 metres. |

Three that depend on numbers:

- Escalating Exposure counts all magical damage you deal: abilities, burning, items and creatures. Everybody struck at the same moment gets a stack. It adds up with Duality and Hask's light: 10 stacks of each are 32% more magical damage.
- Ability size widens blasts, shots, blade swings, fires, traps and fields. Ability range is how far an ability, or whoever leaps with it, gets. Neither changes the weapon, the damage or how long a leap takes, and the dash only gains from a Vast Seal. Nothing gets more than three times as large. The circles on the ground and the details of an ability show the new size.
- Giant Killer's extra damage has the type of the bullet and grows with your damage bonuses. It is only offered to fighters whose weapon needs ammo.

The Nest Egg:

- It starts at half its price and gains 8 gold per second while a round is fought. In the shop, a click on it hatches it at once. In a fight its key does, but then you must not attack, use an ability, dash or be stunned for 2 seconds.
- You get its gold, and one bonus for every 50 gold it has gained. They are random and stay for the rest of the match: health (twice as likely), physical or magical damage, attack speed, cooldowns, less damage taken of one type, max ammo (only with a weapon that needs any), and, half as likely, run speed or longer effects.
- Each round makes the bonuses a quarter stronger, up to twice as strong before round five. The shop lists what you have hatched.
- Then the egg is gone, and you can buy another. A draft has no gold and no eggs.

Nine imbue items. Each is bound to one ability of yours, and changes only that one:

| Tier | Group | Item | Cooldown | What it does |
|---|---|---|---|---|
| I | Body | Moss Seal | Imbue, 5 s | Using the imbued ability heals you for 9, but never above 60% of your health. Best on an ability you use all the time. |
| I | Abilities | Ember Seal | Imbue | The imbued ability: +20% damage. |
| II | Abilities | Hollow Seal (from Clockwork Charm) | Imbue | The imbued ability: -40% cooldown. -8% ability cooldowns. |
| II | Abilities | Vast Seal (from Spilled Ink) | Imbue | The imbued ability: +60% size, +40% range. |
| III | Weapon | Magical Arsenal | Imbue, 0.5 s | +10% max ammo. After you use the imbued ability you attack 40% faster for 4 seconds, and every shot of your weapon deals 1 more magical damage. |
| III | Body | Warding Seal (from Moss Seal) | Imbue, 7 s | +10 health. Using the imbued ability gives you a shield of 30 for 3 seconds, and you run 25% faster for 2 seconds. Best to rush in with an ability. |
| III | Abilities | Winter Seal (from Ember Seal) | Imbue, 3 s | The imbued ability: +30% damage. +15 health. A hit with the imbued ability slows by 45% for 2 seconds. |
| III | Abilities | Car Battery | Imbue | The imbued ability goes off twice, +15% cooldown, +15% magical damage. When you use the imbued ability, it goes off a second time right afterwards. Only for abilities that gain something from that. |
| IV | Abilities | Crown Seal (from Hollow Seal) | Imbue | The imbued ability: +50% damage, 35% of damage dealt back as health, -40% cooldown. +35 health, +10% damage. |

- When you buy or draft one, you choose the ability: any but the basic attack that gains something from it. Each card shows its damage and cooldown before and after.
- To move it to another ability later, click the item on the shelf while the shop is open.
- Car Battery only fits abilities that do more when they are used twice, so no shields, forms or changes of weapon. The second use comes about 0.3 seconds later, from where you are by then towards where you aim. Last Rites of Vesna Cull goes off again where the fly burst, and costs no second fly.
- The key of the ability is on the item, and the item is on the ability. The details of the ability show what it gained.

### Fused items

Twelve items of a fifth tier. No shop sells them and no draft offers them: you fuse them out of finished items, once you have done their quest. Each of them does something that none of its parts can.

| Group | Item | Fused from | Quest | Cooldown | What it does |
|---|---|---|---|---|---|
| Weapon | Stormcaller | Thunder Nail + Hair Trigger | Deal 200 damage with your weapon | Passive, 10 s | +20% attack speed, +10% physical damage. A weapon hit hangs a storm cloud over them for 6 seconds. It drifts after the closest opponent, slower than they can run, and every 0.8 seconds lightning does 6 damage to whoever is below it. Every further hit makes it larger and last longer. |
| Weapon | The Last Bell | Gallows Edge + Seventh Toll | Take down 2 opponents | Passive, 7 s | +35% physical damage, 8% of physical damage dealt back as health. A weapon hit starts a countdown of 5 seconds over their head. When the bell tolls, they take 60% of all damage you did to them meanwhile once more. If that kills them, everybody within 8 metres of them takes as much. |
| Weapon | Second Self | Late Shadow + Quick Strap | Land 8 hits within 1.5 seconds of a dash | Active, 5 s | +20% attack speed, -25% dash cooldown. A dash leaves a second you behind for 5 seconds. It looks just like you and makes every attack of your weapon too, at the same target and with 50% of the damage. If your weapon needs to be close, it jumps to them. The key changes places with it. |
| Weapon | Long Verdict | Endless Belt + Marksman | Land 10 weapon hits from 6 metres or more | Passive | +150% max ammo, +15% attack speed, +35% physical damage. Your shots bounce off walls up to 2 times, towards the closest opponent they can reach from there. Each bounce adds 35% damage. |
| Body | Undying Oath | Grave Refusal + Field Dressing | Let Grave Refusal save your life | Passive, 90 s | +1 health per second, +30% healing received, +15 health. A blow that would kill you makes you a ghost for 4 seconds. Nothing can hurt a ghost. Deal 35 damage before the time is up and you are back with 50% health. If you don't, you die. Once a round. |
| Body | Old Rampart | Iron Ribs + Warded Cloak + Bitter Kettle | Take 200 damage | Active, 22 s | +20 health, -25% duration of effects on you, -25% damage taken. A ring of old walls rises around you for 4.5 seconds, 10 metres wide. Nobody gets in or out, and no shot does. Opponents inside are 15% slower. |
| Body | Heartwood | Last Flask + Stubborn Root | Get back 80 health, in any way | Active, 24 s | +1 health per second, +40% healing received, +10 health. Plant a heart tree for 12 seconds. It gives your team 4 health per second within 6 metres. Every 2.5 seconds its roots hold the closest opponent for 0.9 seconds: 6 damage. It can be cut down. |
| Body | Riftwalkers | Rift Stone + Runner's Greaves | Run 400 metres in fights | Active, 15 s | +15% speed, -30% dash cooldown. Step out of the world for 2.5 seconds. Nobody sees or hurts you, and you run through walls, 30% faster, but you can't attack. When you come back, or press the key again, everybody you walked through takes 20 damage. |
| Abilities | Winter Eclipse | Black Sun + Frost Phial | Deal 200 magical damage | Passive, 11 s | +40% magical damage, 10% of magical damage dealt back as health, -15% ability cooldowns. An ability hit hangs a black sun over the place for 4.5 seconds. Opponents below it get colder and colder, and after 1.6 seconds they freeze solid. The next blow shatters the ice for 28 damage. |
| Abilities | Broken Hour | Still Hour + Clockwork Charm | Stun opponents 4 times | Active, 20 s | -30% ability cooldowns, +20% duration of your effects, +25 health. For 4 seconds none of your abilities needs more than half a second to be ready again. Then you pay for it: all of them rest for 5 seconds. Doesn't work for the ultimate. |
| Abilities | Loaded Coin | Endless Wick + Crooked Coin | Use 25 abilities | Passive | +30% duration of your effects, +30% duration of abilities, -20% ability cooldowns, +15% magical damage. Every ability but the ultimate rolls a die. 1: its cooldown is 30% longer. 2 or 3: a shield of 18. 4: 14 health. 5: 40% more damage for 3 seconds. 6: it goes off a second time and is ready again at once. |
| Abilities | The Long Curse | Escalating Exposure + Slowing Hex | Put 15 stacks of Exposed on opponents | Active, 15 s | +25% magical damage, -15% ability cooldowns, +20% duration of your effects. Tear a doll out of an opponent within 10 metres. It stands where you aim for 7 seconds, and 90% of the damage that you or your team do to it hits them as magical damage, wherever they are. |

- The quest counts while you carry all the parts, in the fights of the match you are in, and against opponents and not creatures. What you have done stays done, also if you sell a part and buy it again.
- Beside your gold you see how far the quest is. Once it is done, fuse the item on the page **Fusions** or in your build, before any later round. That costs no gold, uses up the parts and leaves you with a free place or two.
- Sold again, it brings back what its parts would.
- In a draft, a part of something you have begun turns up more often among the four, and fusing doesn't use up your choice. In a gauntlet, quests go on from fight to fight.
- In training they are free like everything else, without parts or quests.

## Play online

Up to six play together, through Steam lobbies: everyone alone, or in two teams.

1. Start Steam, sign in, then start the game. `steam_api64.dll` has to be next to `voracity.exe`.
2. Choose "Online" in the main menu.
3. "Quick match" joins an open game, or opens one if there is none. You can also host a game for everyone or only for friends, or join one from the list. Everybody in a lobby can invite friends who are online. They see the invitation in the game and accept it with J, or View on a controller.
4. In the lobby, choose your fighter and press "Ready up". The match starts a few seconds after everybody is ready.

The host decides how many places there are (2 to 6), whether everyone fights alone or in two teams, how many rounds win the match, whether there is a shop or a draft before each round, the map, and whether tollcrabs live in the arena and a prize comes to its middle. The host can also fill places with bots, choose their fighter and level, and send somebody away. If a person joins a full lobby with bots, a bot makes room.

"Ban and pick" is off unless you turn it on, for one lobby in its rules, or under Game in the settings for every lobby you open. With it on, everybody first takes one fighter out of the match, one after the other, and then in the opposite order chooses one of those that are left. Nobody can play the same as another. There are 20 seconds for a ban and 30 for a pick; whoever does nothing bans nobody and gets the fighter they stood there with, or another that is free.

- With more than two, a round ends when one player or one team is left. Whoever has fallen watches the others; a click goes to the next one.
- In teams nobody can hurt their own side.
- If a player leaves in the middle of a match, a bot plays on for them. If the host leaves, the match is over.
- You can join while a match is on. You wait in the lobby and are in the next one.
- While nobody has joined, you can go on practising. The lobby screen comes back when somebody does.

- All players need the same version of the game. The list shows "Other version" for the rest.
- The game uses Steam's public test id (480) until it has its own, so Steam shows it as "Spacewar". For the same reason an invitation can't start the game: the friend has to have it open already.
- The connection goes through Steam's relays. Nobody has to open a port, and players don't see each other's IP address.
- The other PCs hear about your moves a moment later. The game guesses in between and corrects itself, so your own fighter always answers at once.

Without Steam, PCs in the same network can play with `voracity --host 27965` on one and `voracity --join ADDRESS` on the others.

`steam_api64.dll` belongs to Valve and isn't part of this repository. It comes with the Steamworks SDK (1.65) in `redistributable_bin\win64`. Put it next to this README, and the build copies it to the game. Building needs nothing else from the SDK.

## Build

You need CMake 3.21 or later and a C++20 compiler. The libraries are in `third_party`, and the shaders are already compiled, so no Vulkan SDK is needed.

    cmake -S . -B build
    cmake --build build --config Release

With Visual Studio the game ends up in `build\src\app\Release`. Run the gameplay tests with `ctest --test-dir build -C Release`.

To give the game to somebody, merge into `main` first, build that, and run `python tools/make_download.py build voracity.zip`. The zip is a few megabytes: Play Voracity fetches the assets from this repository, so it has to stay public. Whoever has an older version nearby on the PC only downloads what changed.

## Add a character

Put a model in `assets/models` and copy `assets/characters/hero.json` under a new name. The JSON sets health, speed, colours, animation clips and three to six abilities. Each ability is a list of timed effects: `melee_cone`, `projectile`, `dash`, `area_burst`, `lob` (grenades, flashes and fire) or `swap_weapon`. `strafe.json` shows them all. `warmup` is how many seconds of a round have to pass before an ability can be used for the first time. `grudge.json` shows a rage meter, abilities that change at full rage, a gun that reloads, bleeding and delayed damage. Characters built from these need no C++. Every attack from afar should have ammo: `shells` is how much the weapon holds and `reload` how many seconds it takes to fill again. An attack that fires several bullets a click also gets `"perShot": true`, so that each bullet counts. If something else than the attack is what runs out, such as Fulmar's rockets, that ability gets `"charges"` and `"ammo": true`: the counter shows it, and items for max ammo add to it. `"inLeap": true` on `alt_attack` lets the other weapon shoot in the middle of a leap with `hop`, without ending the chain. The game loads every JSON file in that folder, and Page Up steps through them. `DESIGN.md` has the model requirements.

Any effect of an ability can also leave lasting effects, in stacks if you like:

    "apply": [ { "what": "bleed", "stacks": 1, "time": 8, "power": 1.5 }, { "what": "haste", "power": 0.2, "time": 3, "self": true } ]

`what` is `stun`, `slow`, `blind`, `bleed`, `lit`, `haste`, `boost`, or one of your own from the same file:

    "lasting": { "rot": { "name": "Rot", "icon": "ui/lasting/rot.png", "stacks": 4, "time": 5, "wear": "one_by_one", "damage": 1, "slow": 0.05, "frail": 0.05 } }

`stacks` is how many fit on one fighter; with 1, a new one only renews the old, and with `"any"` there is no limit. A `time` of `"any"` never runs out: the stacks stay until the round ends or something takes them off. `wear` says whether the stacks end `together` (each new one starts the time again) or `one_by_one`. `damage` (per second), `slow`, `haste`, `rate` (faster attacks), `boost` (more damage dealt) and `frail` (more damage taken) count for each stack, times the `power` in `apply`. `"weak": { "magical": 0.005 }` is like `frail`, but for only one type of damage. `stun`, `blind`, `root` (can neither walk nor dash) and `anchor` (can walk, but use nothing that moves whoever uses it) are `true` or `false`, and `good` marks what helps. `gauge` is for an effect that only shows a number the game keeps elsewhere, as Aldane's Madness does. `"full": { "what": "stun", "time": 3.5 }` sets off another effect when all stacks are there; when that is over, the stacks are gone. `chance` in `apply`, from 0 to 1, makes it happen only now and then. The game shows all of them with their icons and stacks by itself. `tools/make_lasting_icons.py` draws the common icons.

Damage has a type. The effects of `attack` and `alt_attack` are `physical`, everything else is `magical`, and so is all that creatures do. `"type": "physical"` or `"type": "magical"` in an effect changes that, also for what a shot leaves behind. A character can be stronger or tougher with one type: `"bonus": { "physical": 0.1 }` deals a tenth more of it, `"resist": { "magical": 0.2 }` takes a fifth less, and with `"leech": { "physical": 0.3 }` three tenths of the damage dealt come back as health.

What an effect can break on the map follows from its kind: swings and dashes cut like a blade, shots are bullets or magic, whatever has `splash` and everything thrown is an explosion. `"force"` says otherwise: `none`, `blade`, `bullet`, `blunt`, `blast`, `fire` or `magic`. `"wreck": 2` breaks things twice as fast as its damage says. See "What breaks" above.

A character with more than seven animations also gets a file in `assets/kits`, named after its id. It says which clip plays when, what is in its hands, and how its walls, traps and spells look. `tack.json` shows weapons and items that have to be found, chests with random loot, walls, traps and pads. `hask.json` and `hush.json` show a light, cameras and a second form. `orsin.json` shows a deck of cards, monsters and bosses. `hero.json` (Orrek) shows a sheath, stacks that are called in at once and a blow that answers, `rival.json` (Holgrun) shows boulders, a ring of them and a dash that carries people. `halden.json` shows a fighter who is played in first person, with `eyes`, `sights` and a second kit for his hands (`halden_arms.json`). `phase.json` shows portals, a weapon that leaves clouds and a pistol that is only drawn for one shot. `vane.json` shows a weapon on a chain (`bell`). `DESIGN.md` explains all of it.

`python tools/import_models.py ART_FOLDER` turns the original art of Tack, Hask, Orsin, Maud, Ismene, Halden, Vorago, Pell, Fulmar, Vesna and Paradox into the smaller files in `assets/models`, following `tools/character_models.json`. It needs Pillow. Run `python tools/make_lids.py` afterwards (it needs numpy), or the new models can't blink; a new fighter with eyes gets an entry in `EYES` there. Phase comes out of scripts: `python tools/phase/make.py BLENDER WORK_FOLDER` builds, paints and writes the models and icons, and `python tools/aldane/make.py BLENDER WORK_FOLDER` does the same for Aldane. So does `python tools/vane/make.py BLENDER WORK_FOLDER` for Vane; `cpu` at the end is for a PC without a graphics card.

`assets/ui/roster.json` holds what the menu says about a character: title, role, a few sentences, four ratings and a line for every ability. Without an entry the game shows the name and the names of the abilities.

Every portrait shows the fighter in a scene of their own. `tools/portrait_scenes.py` describes the scenes: pose, light, things around the fighter, and what is painted behind and in front. `python tools/portraits.py shoot WORK_FOLDER [ID]` takes the layers from the game's models with Blender (`pip install bpy`, about a minute for each fighter), and `python tools/portraits.py paint WORK_FOLDER assets/ui/portraits [ID]` puts them together (needs numpy and opencv). `--quick` is for trying things out. `close` in `roster.json` says where the face is in the picture, so that small portraits in a fight show the face alone.

Until a new fighter has a scene, there is a quick way: `voracity --portraits FOLDER` takes pictures of everybody, and `python tools/cut_portraits.py FOLDER assets/ui/portraits ID` makes a portrait with nothing behind it, which the menu lays over the fighter's `color`. `face` in `roster.json` says what such a picture shows, with a fourth number for how far the fighter turns if something hides their face.

Whoever points at an ability gets a sheet with its damage type, its damage at that moment, stuns, slows, cooldown and range. The game reads all of that from the effects, so there is nothing to write twice. Only the description is yours: `"about"` of the ability in the character's file, or else the line for it in `roster.json`.

To look at one character, start the game with `--character tack --versus orsin --zoom 2`. `--zoom` goes from 1 to 6. Options like these skip the menu; `--menu` brings it back, and `--rounds 3` or `--level hard` starts a match against the bot (`--no-camps` without tollcrabs).

## Add an item

Everything the shop sells is in `assets/items.json`, and so are the prices, the income (`gold`: `start`, `round`, `more`, `most`, `lost`, `back`) and the time (`seconds`). `draft` holds the tier of each round of a draft (`tiers`, the last one counts for all later rounds) and its `seconds`. Up to 200 items fit. Add an entry to `items`, and the game, the shop, the bots and online matches know it:

    {"id": "iron_nail", "name": "Iron Nail", "tier": 2, "group": "weapon", "from": "whetstone", "about": "Your next weapon hit slows by 30% for 1 second.",
     "stats": {"damage": {"physical": 0.15}}, "power": {"when": "weapon_hit", "cooldown": 6, "strike": {"slow": 0.3, "slowTime": 1, "fx": "steel_nail"}}}

- `group` is `weapon`, `body` or `abilities`. `from` names the cheaper item it is built from. `about` describes the power; the shop writes the lines about `stats` by itself. `best` says in a few words when the item pays off ("against magic"); the shop puts "Best" in front of it.
- `stats`: `health` and `regen` in points; as fractions `vigor` (more of the full health), `speed`, `damage`, `resist` and `leech` (one number, or one for `physical` and one for `magical`), `rate` (attacks and reloads), `ammo` (max ammo, rounded up; such an item is only offered to fighters who need ammo), `cooldown`, `dash` and `items` (shorter waits), `effects` (what you put on others lasts longer), `abilities` (shields, fire, traps, creatures and forms last longer), `size` and `range` (abilities are larger and reach farther; not the weapon), `tough` (what others put on you ends sooner), `mend` (healing received) and `monsters` (damage to every creature; only offered where there are some). Several items add up.
- `power` is what it does now and then. `when` is `key` for an active item, or what sets a passive one off: `hit`, `weapon_hit`, `ability_hit`, `hurt`, `low` (below `share` of the health), `fatal` (a blow that would kill leaves `share` of the health), `cast`, `dash` or `start`. `cooldown` is in seconds. `effects` are done by the owner and are written like those of an ability. `strike` is one effect for whoever was hit, or who hit the owner; with a `radius` it also reaches everybody around them. `stunned` lets the key work during a stun. `bot` says when a bot presses it: `near`, `far`, `hurt` or `held`, with a `range`.
- `lasting` at the top of the file defines new lasting effects, as in a character.
- `boons` at the top of the file are the lasting bonuses that come out of an egg, each with its `stats` and, if you like, its `odds`.
- `imbue` binds the item to one ability of whoever buys it. It holds what that ability gains: `damage`, `leech`, `cooldown`, `effects`, `abilities`, `size` and `range` as in `stats`, and `twice` to have it go off a second time. A `power` with `cast` or `ability_hit` then only answers to that ability. `"imbue": {}` is enough if the power is all there is.
- `fuse` makes an item of tier 5, which has no `from` and no price: `from` lists the two or more items it takes, `quest` what to do and `amount` how much of it, `about` says so in the shop. Quests are `harm`, `weapon` and `magic` (damage dealt), `taken`, `healed`, `kills`, `ambush` (hits within `range` seconds of a dash), `far` (weapon hits from `range` metres), `saved` (a `fatal` power of a part), `walk` (metres), `stuns`, `casts` and `stacks` (of the lasting effect `what`). Up to 16 fused items fit.
- `trick` picks one of the rules written in C++ (`enum class Trick` in `src/sim/sim.h`). If it puts something into the world, `relic` names a thing in `assets/characters/relics.json`, a character nobody can play that only holds the clouds, walls, trees and dolls of items. `every`, `time`, `range`, `amount` and `most` are its numbers, and `does` is the blow it deals, written like an effect of an ability.
- The picture is `assets/ui/items/ID.png`, an ink drawing that `python tools/item_icons/make.py ID` makes from a 3D model: add a function below `@item("ID")` to `weapon.py`, `body.py` or `abilities.py` there. It needs `pip install bpy==5.3.1 scipy scikit-image shapely Pillow opencv-python-headless` (with the Python version bpy asks for) and, once, `python tools/item_icons/models.py`, which downloads the models that some pictures start from. `--size 360 --samples 10 --out FOLDER` gives a quick look. Any square picture will do instead, and without one the item still works. A sound of its own is the cue `item.ID` in `sounds.json`.

## Recommend items for a fighter

`assets/builds.json` holds what the shop recommends, by the id of the fighter. It is only advice, so two players may have different files.

- `tip` is one line above the items.
- `start`, `core` and `late` are the three rows, by the ids of the items. In this order they should fit into six places without selling anything, with three active ones at most, and `start` should cost no more than the gold of the first round.
- `other` are items for certain opponents or plans, each with a few words about `when`.

A fighter without an entry gets plain items that suit everybody. `ctest -R builds` checks the file.

## Change the arena

The fights take place in Knellwater, an abbey that sank into its lake. Its bell lies cracked where the tower dropped it, in the middle of the map.
Around it are a chapel without a roof (north-west), a cloister with a pool (north-east), a boat quay (south-west) and a graveyard (south-east).
A moat with bridges closes the abbey in. Outside it are a village (west), a foundry (east), a wood with standing stones (north), a market (south), the tombs of the abbots (north-west), a light tower (south-east), a fallen stone giant (north-east) and a boatyard (south-west). All of it measures 132 by 92 metres.
Every wall has a twin on the other side of the bell, so both players start with the same map. Canals stop fighters but not shots.

Scripts make the whole map from nothing: textures, models, ground, sky and layout. The plan of the abbey is in `tools/knellwater/build.py`, that of everything outside the moat in `outskirts.py`. `kit.py` and `town.py` make the single pieces, `ground.py` the ground. To change it:

    pip install numpy scipy pillow shapely trimesh embreex
    python tools/knellwater/textures.py assets/models/tex      # about a minute, only after a change to the textures
    python tools/knellwater/sky.py assets/env/knellwater.hdr   # only after a change to the sky
    python tools/knellwater/build.py .                         # a minute

`map_view`, built next to the game, takes pictures of chosen places without playing.

`assets/arena/knellwater.json` is what the game reads: walls, props, lights and the `look` (sun, sky, mist, water). A wall hides fighters when its `height` is 1.8 m or more. `core` is the share of the collision size that is that tall, because a pillar is thinner than its base. The older, smaller arena is `ruins.json`.

Large arenas may also have `knell` (every so many seconds a bell shows everybody where the others are), `stride` (how much faster somebody runs who is alone, 0.35 = 35%), `limit` (seconds until the safe area has closed completely) and `look.chart` (the picture for the map in the corner). A prop with `reach` is left out of the picture further than that many metres from the camera; small things on the ground have it. `ruins.json` has none of these. The game falls back to it if Knellwater is missing.

`camps` in the arena's file says where groups of creatures live: `{"at": [0, -8.9], "who": ["tollcrab", "great_tollcrab"]}`. Up to eight fit in a group, and a match has room for 64 fighters and creatures in all. For Knellwater the list is in `tools/knellwater/build.py`. `"crates": {"start": 26, "most": 30, "every": 6}` has so many crates lie about when a round begins, and a new one turn up every so many seconds while there are fewer than `most`. A creature for a camp is a file in `assets/characters` like any other, with `"creature": {"life": 3600, "enter": 1.1, "kind": "wild", "gold": 50}`. `tools/make_tollcrabs.py` makes the models of the tollcrabs with Blender's Python module (`pip install bpy`).

What can be broken is in the same file: a wall with `"stuff": "stone"` (or `wood`, `iron`, `bone`) and `"health": 45`, which is what each piece of about 1.8 m of it stands. A prop has `"stuff"` and `"on": [12]`, the numbers of the walls that it shows or hangs on, or `"stuff"`, `"health"` and `"size"` (its radius) if it stands in nobody's way. `"of": 7` on a light is the prop it goes out with. `python tools/make_breakable.py` writes all of that, going by the names of the models; the table at its top says how much each kind of thing stands. Run it after `build.py`.

After changing a file in `shaders`, run `python tools/build_shaders.py`. That one step needs `glslangValidator` from the Vulkan SDK. Without it, `python tools/build_shaders.py --shaderc "C:/Program Files/Blender Foundation/Blender 5.3/blender.shared/shaderc_shared.dll" composite.frag` compiles the shaders you name with the library that comes with Blender.

## Change the sounds

`assets/sounds/sounds.json` has two lists. `sounds` names each sound with its recordings (.ogg, 48 kHz), loudness, reach and how many may play at once. `cues` says what plays when something happens: `fire.buckshot`, `hit.rend_slash`, `step.orrek`. The second half is the ability, effect or fighter in the character's JSON. If there is no cue for `hit.bullet_ak`, the game takes `hit.bullet`, then `hit`. So a new character is never silent, and it gets sounds of its own by adding cues here. `voracity --log` prints every cue as it happens, with `(none)` where a sound is missing.

`tools/make_sounds.py` made the files from the recordings listed in `assets/CREDITS.md`. It needs Python with numpy, scipy and soundfile. The sounds of the menus and the match are calculated by `tools/make_menu_sounds.py`, those of Aldane with his music by `tools/make_aldane_sounds.py` inside Blender, those of Vane with his music by `tools/make_vane_sounds.py` (from recordings as well), those of Maud, Ismene, Vorago, Fulmar and Vesna by `tools/make_maud_sounds.py`, `tools/make_ismene_sounds.py`, `tools/make_vorago_sounds.py`, `tools/make_fulmar_sounds.py` and `tools/make_vesna_sounds.py`. The music of the menu and of the fighters is written as notes in `tools/music/themes.py` and played by `tools/make_themes.py`, which also needs FluidSynth and the sound library MuseScore General (`apt install fluidsynth musescore-general-soundfont-lossless`); `tools/music/check.py` reads it and points out notes that don't get on with each other. `tools/make_fight_music.py` composes the plain music for a fighter who has none. `tools/make_halden_sounds.py` makes those of Halden out of sounds that are already there. `tools/make_pell_sounds.py` calculates the stops, drums and bells of Ambrose Pell's band. The game itself puts his music together from them, so nothing has to be run again after changing a song; only his music in the menu and his victory chord are recorded, by `tools/pell_theme.cpp`. All of them need numpy, scipy and ffmpeg. `tools/make_phase_sounds.py` calculates those of Phase and runs in Blender, without anything else.

## Guesses to confirm

Nobody has decided these yet. Each one is a guess.

| Guess | Chosen for now |
|---|---|
| Online | Up to six in one match, everyone alone or in two teams, as the host likes. Bots take over for whoever leaves. |
| Platform | Windows PC first, with mouse and keyboard or a controller. |
| What breaks | Which attack breaks what, how much each object stands, that everything is back in the next round, and which landmarks stay. |
| Match format | First to 3 rounds, a round ends when one side is left, no lanes. Against bots up to six, as online. |
| Prize | Every 45 seconds from the 30th on, three seconds to take it, 400 gold. `prize` in the file of the arena, the rest at the top of `src/sim/prize.cpp`. |
| Mastery | Ten levels, five colours, three titles and three challenges for each fighter, in `assets/ui/mastery.json`. How many points a match brings is in `src/app/progress.cpp`. |
| Ban and pick | One ban for each, picks in the opposite order, and the seconds for both. |
| Items | Six places, three keys, and all prices, incomes, effects and numbers in `assets/items.json`. A shop before each round and a draft with four options were decisions, the rest is a guess: the tiers of the rounds, 25 seconds, and that everybody gets four of their own. The quests and the strength of fused items were set after bot fights: a bot needs two or three rounds for most quests, and about half of the longer matches see one fused. |
| Builds | The recommended items, chosen after bot fights with every item, 24 places and six categories in a build, notes of up to 100 letters, optional categories, the ability an imbue item is for, one build for each fighter, and sharing as a line of text. |
| Tollcrabs | Their look and name, 50 and 110 gold for the last blow, how many groups there are, that they come back after 60 seconds, and health instead of gold in a draft. The numbers are in `assets/characters` and at the top of `src/sim/wild.cpp`. |
| Crates | 15 to 30 gold in each, 26 at the start of a round and a new one every 6 seconds while there are fewer than 30, and that one switch turns off creatures, crates and the prize. `crates` in the file of the arena, the rest at the top of `src/sim/crates.cpp`. |
| Safe area | It shrinks without a break and is gone after `limit` seconds (in the file of the arena, 150 for Knellwater, 90 if it says nothing). Outside, a fighter loses 2% of full health per second at first and 10% in the end, whatever shields it has. The numbers are at the top of `src/sim/maw.cpp`. |
| First ultimate | Ready 10 to 25 seconds into a round, `warmup` in `assets/characters`. That it must not come at the start was a decision, the seconds are a guess. |
| Look of the menus | Black, bone and brass with a fang as the sign of the game. |
| Fighters' titles and stories | Made up for the menu, in `assets/ui/roster.json`. |
| Controls | Direct WASD movement, not click to move. |
| Abilities | Basic attack, a dash and one to three skills per character, and an ultimate for some. |
| Fog of war | Only tall cover hides things. There is no limit on how far you can see. |
| Sound | Real recordings. The music is written for the game and played by `tools/make_themes.py`. An opponent hidden by the fog of war is silent too. |
| Art style | Realistic models in a ruined courtyard at dusk. |
| Fighters | Names, abilities and numbers are made up. The models of Orrek, Holgrun, Strafe and Grudge are free Sketchfab models, so other games may use them too. Tack, Hask, the Hush, Orsin Vale, Maud Tessary, Ismene Quarl, Halden Roe, Vorago, Ambrose Pell, Phase, Fulmar, Vesna Cull, Paradox, Aldane and Sexton Vane were made for this game. Pell's songs are new or old enough to belong to nobody (their files say which), and all of them are played by the game itself. |
| Phase | The numbers, the dash, the name and look of everything, and that friends, opponents and Phase itself can be moved by the displacement and use the portals. |
| Aldane | The numbers, the name, the look of everything, that a forbidden ability still works at a price, and that the menu lists the dash next to the abilities. The King in Yellow and Carcosa come from stories by Robert W. Chambers (1895) and Ambrose Bierce. |
| Sexton Vane | The idea was a decision. The numbers, the name and look, that a pointer too far ahead stops the clapper, that it comes back by itself from behind a wall, that the ultimate makes it easier to swing, and the way bots play him are guesses. `bell` in `assets/characters/vane.json`. |
| Fulmar | The numbers, the dash, the name, look and story, the upgrades and that they stay for the whole match. |
| Vesna Cull | The numbers, the name, look and story, that a burst costs no health, that one blow on several flies counts once, and all about Dread but that it grows with surprises and with many flies close by. |
| Paradox | The numbers, the look and the story, that nothing but walking and shooting works while he is two, that the debt is paid in the present with the other world laid over it, that enemies can fight and be hurt in his bubble, and the strike on whoever returns. Of the two second selves probably only one will stay. |
| Build tools | CMake, with all libraries kept in the project. |

## Credits

The models of Orrek, Holgrun, Strafe and Grudge are CC BY 4.0, so `assets/CREDITS.md` must ship with the game.
