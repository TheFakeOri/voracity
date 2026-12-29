# Songs

Everything Ambrose Pell plays is in these folders. One file is one song. To add a song, put a file into the folder of its ability; nothing else has to be changed, not even a sound. The game finds it, plays it and puts its backing music together.

| Folder | Ability |
|---|---|
| `march` | March of the Drowned: dark, driving |
| `water` | Low Water Lullaby: slow and gentle, with long notes |
| `bones` | Loose Bones: quick dances |
| `organ` | The Unresolved: the greatest pieces, 48 beats |
| `theme` | what is heard between his songs |

Use only music that is your own or that belongs to nobody any more (the composer died more than 70 years ago), and write the notes down yourself.

## A file

```json
{
  "name": "Drunken Sailor",
  "by": "Traditional sea shanty",
  "band": "march",
  "parts": "A B C B A D C B",
  "verses": {
    "A": {
      "chords": "Dm . . . C . . .",
      "easy": "a4 a4 d4 a4 g4 g4 c4 e4",
      "hard": "a4,-,a4,a4 a4,-,a4,a4 a4,d4 f4,a4 g4,-,g4,g4 g4,-,g4,g4 g4,c4 e4"
    }
  }
}
```

- `name` and `by` are shown when the song begins. Only plain letters: the game's fonts have no others.
- `band` is who plays along, from `bands.json`: `march`, `water`, `bones` or `organ`.
- `parts` is the order of the verses. Each part that goes well makes the next one faster. Eight parts of eight beats are usual, six for the organ.
- `chords`: one for each beat. A dot goes on with the chord before. `Dm`, `Bb`, `F#`, `A7`, `Edim` and so on (after the letter: m, 7, m7, maj7, dim, dim7, m7b5, aug, sus4, sus2, 5, 6 or m6), and `C/E` for another bass.
- `easy` and `hard` are what the player plays, with the beats separated by spaces.

| Sign | Meaning |
|---|---|
| `a4` | a note: its name, `#` or `b`, and its octave (`c4` is the middle C) |
| `-` | silence |
| `a4,c5` | several notes in one beat, evenly spread. `a4,-,a4,a4` is a quarter, silence, and two more quarters |
| `d4+a4` | together, on two keys. Not in `easy` |
| `~` | the note before is held on: `a4 ~ ~ -` is a long note of three beats |
| `1a4` | on the left key (`1`, `2` or `3`) whatever the tune does |

The lanes follow the tune by themselves: higher goes to the right, lower to the left, and a leap goes to the outer lane.

`easy` can be left out. Then it is made from the notes of `hard` that fall on a beat. The band softly plays the hard notes that are missing on Easy.

The tests check every file (`vor_sim_tests music`, `vor_audio_tests cues`): whether it can be played without a mistake at every speed, whether Easy asks for one note at a time, and whether its music is neither too loud nor too soft. If a file has a mistake, the game says in which beat.

## bands.json

Each band has `layers`: `play` is a sound (`band.NAME` in `assets/sounds/sounds.json`), `tone` what it plays (`bass`, `chord`, `arp`, `tune`, or nothing for drums), `on` the beats, `of` after how many beats that comes again, `from` the level from which on it is there, `volume` in decibels. So a song grows from a few instruments to all of them.
