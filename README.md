<div align="center">

<img src="assets/logo.png" alt="Bajo Studio logo" width="128">

# Bajo Studio

A desktop app for practising bass: scales, grooves, walking bass, slap and ear training on an interactive neck, with sound, drums, a metronome and a tuner.

![Windows 10/11](https://img.shields.io/badge/Windows-10%20%7C%2011-0078D4?logo=windows&logoColor=white)
![Made with Blood](https://img.shields.io/badge/made%20with-Blood-c2410c)
![Scales](https://img.shields.io/badge/scales-59-f0a430)
![4, 5 and 6-string bass](https://img.shields.io/badge/bass-4%20%C2%B7%205%20%C2%B7%206%20strings-40d0c4)
![Languages](https://img.shields.io/badge/languages-EN%20%C2%B7%20ES%20%C2%B7%20FR%20%C2%B7%20%E4%B8%AD%E6%96%87-8a6cf0)
[![MIT License](https://img.shields.io/badge/license-MIT-3da639)](LICENSE)

<img src="assets/screenshots/slap.png" alt="Slap mode: the neck with the exercise's box shape and the rhythm grid coloured by technique" width="820">

</div>

## What it does

Bajo Studio shows the whole neck, 15 or 24 frets, and marks what to play and when. Click any note to hear it; the note that is sounding lights up in teal.

| Mode | What it is for |
|---|---|
| **Scales** | 59 scales in 8 families, plus an arpeggio family (the 4 triads and the 8 seventh chords), each in 5 positions. Play them ascending, descending, up and down, in one octave, as an arpeggio, through their inversions, along a single string, over two octaves or with the bass's 1-5-8-10 shape. Show note names, degrees or suggested fingers. Each scale shows its formula in whole and half steps, its characteristic note, the scale it comes from (or its relative) and the chord on each degree, and it can play over a chord and drum backing for improvising. |
| **Grooves** | Rock, soul, funk, blues and reggae in sixteenths, over six progressions: one chord, 12-bar blues, I–IV–V, I–V–vi–IV, ii–V–I and i–bIII–iv–V. The neck highlights the hand shape for each chord. |
| **Walking** | Walking bass over jazz forms: ii–V–I, minor ii–V–i, jazz blues, rhythm changes, Autumn Leaves, I–vi–ii–V and a custom 4-bar progression you build by picking degree and chord quality. The line can be in 2, arpeggios, scalar (up or down so it lands a step from the next chord), chromatic, guide tones (3rds and 7ths) or **mixed**: beat 1 lands on the chord and beat 4 anticipates the next, with a different approach each bar (chromatic, from the next chord's fifth, from the scale, double chromatic or enclosure), and repeated chords are attacked from the 3rd. A swing drum groove plays along. |
| **Slap** | 30 exercises on two levels: basics (thumb, octaves, ghost notes), techniques (legato, slides, double thumb, left hand) and styles (funk, disco). The grid has one colour per technique. |
| **Tuner** | Listens to the microphone (or your audio interface's input) and shows the note, the deviation in cents on a −50 to +50 meter, the nearest string and whether to tune it up or down. It reaches the low B of a 5-string. Click a string in the list to hear its reference note. |
| **Ear** | The root sounds, then a scale note inside the position. Find it on the neck; the app keeps track of your last 10 answers. |

And also:

- **Four languages**: English (default), Spanish, French and Mandarin Chinese. The button next to **Sound** switches between them. Note names, degrees and chord symbols (C, b3, Cm7) are the same in every language.
- 4-string (E A D G), 5-string (B E A D G) or 6-string (B E A D G C) bass.
- 15 or 24-fret neck, a left-handed view (the nut on the right, as you see it while playing) and fretless: no frets, faint guide lines and its own tone, with a softer attack and longer sustain.
- All 12 keys and every scale there is, from the basic ones to the rarest: pentatonics and blues, the seven Greek modes, the modes of the melodic and harmonic minors, exotic scales (Hungarian, Neapolitan, Persian, enigmatic), symmetric ones (whole tone, diminished, augmented), bebop and Asian scales (hirajoshi, in sen, pelog and more).
- Notes are spelled by key: Db major has Gb, not F#, and F# major has E#.
- Degrees are spelled the way each scale needs (#4 in Lydian, #2 and #5 in the altered scale, bb7 in Ultralocrian), and the scale's chord gets its proper name: maj7#5, m7b5, dim7, 7sus4...
- Tablature of the whole exercise below the neck, in every mode except Ear and Tuner.
- Synthesized drums in Grooves, Walking and Slap: rock, funk, shuffle, bossa, reggae (one drop), disco and swing. On «Auto» they follow the groove's style; Walking plays swing and Slap plays funk.
- A practice metronome: click on every beat, only on 2 and 4, only on 1, or with gaps (two bars with click and two silent, which also mutes the drums).
- **Timing analysis through the microphone** (TIME card > My timing): each note you play is compared with the beat, and you see whether you rush or drag, the spread in ms, the share of notes on time (±25 ms) and the last 16 notes in colour. First you calibrate by playing 8 notes with the click, so the app subtracts your system's latency. You can pick the audio input (your interface, for example) and watch the input level.
- **MIDI input** for a controller, a keyboard or a bass with MIDI output: the note you play is marked on the neck and can sound through the synth. In Ear you answer by playing, and the timing analysis uses MIDI instead of the microphone.
- 4/4, 3/4, 2/4, 5/4, 6/8 and 7/8 in Scales, with accents on 1 and at the start of each group (3+2, 3+3, 2+2+3).
- Count-in, eighth or sixteenth swing, and a tempo that speeds up by itself every two loops.
- Circle of fifths: the key can move on by itself at the end of each loop, up a fifth (C, G, D...) or a fourth (C, F, Bb...), in every mode that plays.
- Real-time synthesized sound with three tones (warm, bright and pick) and its own slap hits: thumb, pop, dead note, hammer-on, pull-off and slide.
- Every card folds and unfolds by clicking its title, like an accordion, so only what you are using stays in view.
- Your preferences, including the language and the folded cards, are saved and restored the next time you open the app.

<table>
<tr>
<td><img src="assets/screenshots/escalas.png" alt="Scales mode on a 5-string bass, F Lydian with its characteristic note marked" width="400"></td>
<td><img src="assets/screenshots/grooves.png" alt="Grooves mode over a 12-bar blues" width="400"></td>
</tr>
<tr>
<td align="center">Scales</td>
<td align="center">Grooves</td>
</tr>
<tr>
<td><img src="assets/screenshots/oido.png" alt="Ear mode with the notes to guess marked with question marks" width="400"></td>
<td><img src="assets/screenshots/slap.png" alt="Slap mode with pattern 1 of the exercise" width="400"></td>
</tr>
<tr>
<td align="center">Ear</td>
<td align="center">Slap</td>
</tr>
<tr>
<td><img src="assets/screenshots/walking.png" alt="Walking mode: a jazz blues in F with a mixed line and its tablature" width="400"></td>
<td><img src="assets/screenshots/afinador.png" alt="Tuner with the cents meter and the bass's strings" width="400"></td>
</tr>
<tr>
<td align="center">Walking</td>
<td align="center">Tuner</td>
</tr>
</table>

## How to use it

Open `bajo-studio.exe`. Pick the mode at the top; **Play**, the tempo and the metronome sit at the bottom, always in view; the neck is in the middle with its settings below.

You can also open it straight into a mode or with another bass (Spanish names work too: `escalas`, `oido`, `afinador`):

```powershell
bajo-studio.exe 5 slap      # 5-string bass, Slap mode
bajo-studio.exe 6 groove    # 6-string bass, Grooves mode
bajo-studio.exe blues       # Grooves over the 12-bar blues
bajo-studio.exe ear         # ear training
bajo-studio.exe walking     # walking bass
bajo-studio.exe tuner       # microphone tuner
```

Preferences are saved in `%APPDATA%\BajoStudio\prefs.json`.

## Building from source

Bajo Studio is written in [Blood](https://github.com/anomalyco/blood), a language that compiles to native code, and uses its interface library `pkg/ui`, which draws with Direct3D 12 on Windows.

You will need:

- 64-bit Windows 10 or 11.
- [Blood](https://github.com/anomalyco/blood) 0.0.26 or later (follow the install instructions in its repository).
- LLVM with `clang` (`winget install LLVM.LLVM`).
- Visual Studio Build Tools with "Desktop development with C++" and the Windows SDK.

Then:

```powershell
git clone https://github.com/luciopablogutierrez/bajo-studio.git
cd bajo-studio
powershell -ExecutionPolicy Bypass -File tools\build.ps1
.\bajo-studio.exe
```

`tools\build.ps1` builds the app and embeds its icon. To make a portable build with an installer that needs no administrator rights, run `tools\package.ps1`: it leaves `dist\BajoStudio-portable.zip`.

## How it is built

| File | What is in it |
|---|---|
| `theory.blood` | Notes, tunings, the 59 scales and 12 arpeggios with their families, positions, patterns, degrees and chords. |
| `modal.blood` | The formula in whole and half steps, the characteristic note, note spelling by key, harmonization by degree and the parent scale of each mode. |
| `i18n.blood` | Every text the app shows, in English, Spanish, French and Mandarin Chinese: the `tx` helper and the translated lists. |
| `groove.blood` | Sixteenth-note grooves, swing, the tempo ramp and the trip around the circle of fifths. |
| `progression.blood` | Progressions and the note of each degree over each chord. |
| `slap.blood` | The 30 slap exercises, their techniques and tips. |
| `walk.blood` | Jazz forms, the custom progression and the walking-line generator. |
| `midi.blood` | Reading the MIDI notes that come from the controller. |
| `timing.blood` | Timing analysis: deviation from the grid, statistics and history. |
| `pitch.blood` | Pitch detection (YIN) for the tuner. |
| `tab.blood` | The text tablature. |
| `drums.blood` | Drums: synthesized sounds, patterns by style and the practice metronome's logic. |
| `synth.blood` | The synth: bass notes (three tones and the fretless), slap hits, the chord backing and the metronome click. |
| `prefs.blood` | Loading and saving preferences. |
| `main.blood` | State, interface and playback. |
| `audio_win.c` | The waveOut audio mixer (bass, backing chord, metronome and eight drum voices), microphone capture with waveIn (with onset detection and a high-resolution clock), MIDI input with midiIn and the window icon. |
| `tools/` | Build, packaging, the logo (`logo.ps1`) and the tool that embeds the icon in the `.exe` (`seticon.c`). |

The sound is synthesized in Blood; the C code mixes it and sends it to the sound card in 10 ms blocks. The C code also captures the microphone and MIDI; pitch detection and timing analysis happen in Blood.

## Contributing

Every contribution helps: new grooves or slap exercises, missing scales, better sound or interface, translations, and bug reports.

The [contributing guide](CONTRIBUTING.md) explains how to set up the environment, how the code is organized, how to add scales, grooves, exercises and languages, and which conventions to follow. In short:

1. Fork the repository and create a branch for your change.
2. Before sending it, run:
   ```powershell
   blood check
   blood test
   blood lint
   ```
   All three must pass with no errors or warnings.
3. Open a pull request that says what you changed and how you tested it. If it touches the interface, add a screenshot (`bajo-studio.exe <mode> --headless-render shot.png --frames 3` makes one without opening the window).

If you find a bug or have an idea, open an [issue](https://github.com/luciopablogutierrez/bajo-studio/issues).

## License

[MIT](LICENSE) © 2026 Lucio Gutierrez. You may use, modify and redistribute the code as long as you keep the copyright notice.

<div align="center">

Made with ❤️ and a 🎸 bass by **Lucio Gutierrez**

</div>
