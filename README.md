# Pocket Groovling

![The four robots play two bars together on the screen of the instrument](media/loop.gif)

## [▶ Play it in your browser](https://findusmakesmusic.org/pocket-groovling/)

## [⬇ Download Pocket Groovling (.rfm1)](https://github.com/fmmaudioapps/pocket-groovling/releases/latest/download/pocket-groovling.rfm1)

**Never been on GitHub? Three steps on a computer:**

1. Click **Download** above. You get one file, `pocket-groovling.rfm1`. The name must end in `.rfm1`.
2. Open [remotefm1.com](https://remotefm1.com) and drag the file onto the page.
3. Hold a key. The whole band plays.

**On an iPhone or iPad:** tap Download, save the file, and open it with the RemoteFM1 app.

**Do you have a real FM-1?** Then the robots should come out to play with you: with [RemoteFM1](https://remotefm1.com/installer/) on it, your FM-1 becomes the keys, the knobs and the screen, and Pocket Groovling runs in the player on your computer. We don't have an FM-1 here and have not tried this yet. If you do, [tell us how it went](../../issues)! Installing RemoteFM1 is your own decision, please read its page first. Pocket Groovling itself is not a file to install on the FM-1, and it doesn't run there without a computer.

You don't need the "Source code" zip. It is only for people who want to change the instrument.

**New here?** Press FX while the four ask you, or GLO at any time, for a short tour. A wrong knob or button ends it at once.

## What it is

Four little robots, the Groovlings, sing and drum for you. One key, and the whole band plays. **Badum** leads with his groove, **Melo** sings your notes on his strokes, **Findi** hums the bass and shouts now and then, and **Effi** answers once a bar and bends the sound of the others.

A free instrument: open source code, our own drawings. All sound is calculated, nothing is recorded.

Made by [FMM (FindUs Makes Music)](https://findusmakesmusic.org/).

> **It is for the browser and for `.rfm1` players, programs that play FM-1 firmwares on a computer or phone.** Tried and working: the web player on [remotefm1.com](https://remotefm1.com), with keys, knobs, buttons, the tour and settings that stay after a reload (27 December 2026). An earlier version also opened and played in the RemoteFM1 app for iPhone and iPad (26 December 2026). Not tried yet: Android and Ableton Move.
>
> Unofficial. Not connected to the maker of the FM-1.

![Findi, Melo, Badum and Effi, each alone](media/four.png)

## Only want a drummer?

Turn WHO to **Badum**, press PLAY and choose a groove. He drums on without a hand. With a MIDI clock he follows your tempo, start and stop, so he can sit in your setup as a metronome that grooves. K1 decides how much he plays, K2 tunes him.

**His grooves:** Son Clave, Rumba Clave, Bossa Nova, Samba Surdo, Tamborim, Baião, Cumbia, Dembow, One Drop, Swing, Shuffle, Second Line, Standard Bell, Gahu Bell, Maqsum, Malfuf, Bulería, Keherwa, Dadra.

If your player saves the settings, he comes back with the same groove and starts with the clock.

## Play

| Control | What it does |
|---|---|
| SELECT: **WHO** | all together, Findi, Melo, Badum or Effi alone |
| ALGO: **GROOVE** | the rhythm, from son clave to dadra. Badum follows the clock, start and stop |
| PRESETS: **MOOD** | ready-made settings; each brings a groove and a voice |
| K1: **TALK** | a hum, or a syllable on every stroke. Badum: how much he plays, up to a fill in every fourth bar |
| K2: **SIZE** | babies to giants. Badum: tuning |
| K3: **SPACE** | dry to a huge hall with echo |
| K4: **ROBOT** | a person, a machine, a broken toy. Badum: loose, exactly on the beat, broken |
| SEL: **VOICE** | clear, choir, talk box |
| ARP, LFO, ENV, FX: hold | **STUTTER, WOBBLE, DROP, ECHO** on everything |
| PLAY | Badum goes on without a hand, also under a singer |
| OCT -, OCT + | deeper and higher: two octaves down, three up |
| HOME | all four again, in the normal octave |
| GLO | the short tour; once more: out |

With ROBOT far up, and while you hold STUTTER, the four jerk and hang on purpose: that is the broken toy, not your player.

Hold a key and press another one: Melo glides on one breath. Alone, Effi's keys are his four tricks; with PLAY on he bends Badum's groove.

They notice your notes and knobs, joke with each other when nothing happens, and fall asleep after the music.

**Your settings stay** when your player saves them: singer, voice, groove, mood, the four knobs and the octave. The web player on remotefm1.com does. It needs a few seconds after your last change, so don't reload at once.

**MIDI:** notes, pitch bend, clock, start, stop. Controllers 20 to 27: the settings. 28 to 31: the four tricks, on from 64. 16 to 18: a place the four look at (across, down, gone). 19: how many pictures a second somebody sees (0: our choice, 127: none).

**One finger, one voice (MPE):** channels 2 to 16 carry one finger each, with a bend range of 48 half tones and controller 74 for up and down (64: untouched). Send both before the note. Channel 1 plays as usual, with a bend range of 2.

## Build

You need Python 3 and LLVM (clang and wasm-ld with the wasm32 target; the Android NDK 27 or newer has them). Node 20 or newer for the test.

```
python build.py <folder with clang and wasm-ld> pocket-groovling.rfm1
node test/check.mjs pocket-groovling.rfm1
```

`--no-pictures` leaves the drawings out. The drawings are in here as numbers (`src/sprites.c`); the files they were made from are not public.

## What is where

| | |
|---|---|
| `src/band.c` | the voices, Effi's tricks, echo and room. Knows nothing about screens or devices |
| `src/beat.c` | the grooves and drums |
| `src/stage.c` | the four on a screen of 240 x 240 |
| `src/rfm1.c` | the connection to a player for `.rfm1` files |
| `src/sprites.c` | the drawings as numbers |

## Where it comes from

All code in here is our own. The names of the calls and the order of the places in memory follow the public description of the `.rfm1` format, or no player could open the file; the places of the buttons and knobs are the ones the web player on remotefm1.com expects. The format is by Michael Jones (Quixotic7): see [RemoteFM1.com](https://remotefm1.com) and [remotefm1format](https://github.com/Quixotic7/remotefm1format). Thank you! The vowels are rounded values as phonetics books print them, the filter is the common trapezoidal state variable filter, the room is a small feedback delay network. The rhythms are traditional; the versions and the drum sounds are ours.

## What you may do with it

- **Your music** is yours: make it, and release it if you like. We make no claim to the music you make with Pocket Groovling.
- **The code** is open source under the MIT licence: use it, change it, learn from it. See `LICENSE`.
- **The four Groovlings** may be shown, filmed and posted together with Pocket Groovling, and passed on with it, also with your changed version. They stay our characters, so not on other products or as a logo. See `LICENSE-ART`.
- **A changed version** gets its own name. It is set in one line, `ID, NAME` in `build.py`.

The words on the screen are drawn with the typeface Bungee (SIL Open Font License 1.1).

Copyright (c) 2026 FMM (FindUs Makes Music)

## Is it the real one?

The official places are [github.com/fmmaudioapps](https://github.com/fmmaudioapps) and [findusmakesmusic.org](https://findusmakesmusic.org/). Each release says the sha256 of its file, so you can check that yours is the same.

## Something wrong, or an idea?

Please open an [issue](../../issues), see `CONTRIBUTING.md`.

## More from FMM

- **[Groovling](https://findusmakesmusic.org/groovling/)**, the app these four robots come from: a touch-first MIDI looper with its own synths, drums and effects. It is a separate project and not open source.
- **[The music](https://findusmakesmusic.org/)** of FindUs Makes Music.
- On [Instagram](https://www.instagram.com/fmm.audioapps/) and [YouTube](https://www.youtube.com/@FindUsMakesMusic).

[Imprint](https://findusmakesmusic.org/impressum/)
