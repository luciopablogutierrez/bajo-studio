# Contributing to Bajo Studio

Thanks for joining in. This guide explains how to set up the environment, how the code is organized and what to check before sending a change. If something is unclear or missing, open an [issue](https://github.com/luciopablogutierrez/bajo-studio/issues): improving this guide is contributing too.

## What you can contribute

- Missing scales, grooves or slap exercises.
- Better sound: tones, slap hits, the metronome.
- Improvements to the interface, the texts or accessibility.
- Translations: fixes to the existing languages or a new one.
- Bug reports, with the steps to reproduce them.
- Ideas for new features. For something big, open an issue first so we can talk it over before you write the code.

## Setting up

You need 64-bit Windows 10 or 11 with:

- [Blood](https://github.com/anomalyco/blood) 0.0.26 or later.
- LLVM with `clang` (`winget install LLVM.LLVM`).
- Visual Studio Build Tools with "Desktop development with C++" and the Windows SDK.

Then:

```powershell
git clone https://github.com/<your-user>/bajo-studio.git
cd bajo-studio
powershell -ExecutionPolicy Bypass -File tools\build.ps1
.\bajo-studio.exe
```

`tools\build.ps1` builds with `blood build studio.main -o bajo-studio.exe` and then embeds the icon with `tools\seticon.exe`. If you do not care about the icon, `blood build` is enough.

If you have never used Blood, `blood guide` sums up the syntax, `blood guide std` lists the standard library and `blood guide ui` explains the interface library.

## Workflow

1. Fork the repository and create a branch whose name says what it does: `bebop-major-scale`, `fix-count-in`, `bossa-groove`.
2. Make the change in small commits, each with a message that says what changes and why.
3. Before sending it, run the three checks. They must pass with no errors or warnings:
   ```powershell
   blood check
   blood test
   blood lint
   ```
4. Try the app. If you touched the interface, take a screenshot of each affected mode without opening the window:
   ```powershell
   .\bajo-studio.exe slap --headless-render shot.png --frames 3
   ```
   The first argument is the mode (`scales`, `groove`, `walking`, `slap`, `ear` or `tuner`), and you can also pass `4`, `5` or `6` for the bass. The language comes from your preferences; to shoot another one, point `APPDATA` to a folder with a `BajoStudio\prefs.json` such as `{"lang": 2}`.
5. Open a pull request against `master`. Say what you changed and how you tested it, and add the screenshots if it touches the interface.

If you cannot test the sound, say so in the pull request, so someone else listens before it is merged.

## How the code is organized

| File | What is in it |
|---|---|
| `theory.blood` | Notes, tunings, the scales with their families, positions, patterns, degrees and chords. |
| `modal.blood` | The formula in whole and half steps, the characteristic note, spelling by key, harmonization and the parent scale. |
| `i18n.blood` | Every text in four languages: `tx` and the `_L` lists. |
| `groove.blood` | Grooves, swing, the tempo ramp and the `Hit` struct, which is one hit inside the bar. |
| `progression.blood` | Chord progressions and the note of each degree over each chord. |
| `slap.blood` | Slap exercises, their techniques, tips and suggested tempos. |
| `walk.blood` | Jazz forms, the custom progression and the walking-line generator. |
| `drums.blood` | Drums: sounds, patterns by style and the practice metronome. |
| `tab.blood` | The text tablature. |
| `staff.blood` | The bass clef staff. Each system is one canvas of at most 16 notes, to stay under the canvas budget (256 strokes). |
| `technique.blood` | Finger orders and the spider: chromatic, one finger per fret. |
| `ear.blood` | Ear-training exercises and their four levels. |
| `practice.blood` | Practice sessions and the seven-day log (9 bits per day, packed in one number). |
| `pitch.blood` | Pitch detection (YIN) for the tuner. |
| `timing.blood` | Timing analysis: deviation from the beat, statistics and history. |
| `midi.blood` | Reading MIDI notes. |
| `synth.blood` | The synth: bass notes, slap hits, the chord backing and the metronome click. |
| `prefs.blood` | Loading and saving preferences in `%APPDATA%\BajoStudio`. |
| `main.blood` | The app state, the messages, the interface (`draw`) and playback (`on`). |
| `audio_win.c` | The waveOut audio mixer, microphone capture with waveIn, MIDI input with midiIn, today's local date for the practice log, and the window icon. It is the only C code in the app; a new C function must also be listed in `ffi.symbols` in `package.blood`. |
| `tools/` | Build, packaging, the logo and the tool that embeds the icon. |

The musical logic lives in files with no interface or audio, with its tests next to it (`test "..." { ... }`). If you add logic, add the test that proves it too.

## Recipes

### Translating a text

Texts live in two places:

- **Lists** (scale names and tips, pattern names, selector options) are in `i18n.blood`, as `NAME_L` constants with one list per language, in the order English, Spanish, French, Chinese. Code reads them as `SCALE_NAMES_L[lang][i]`. Use `NAME_L[0].len()` for the number of options; `NAME_L.len()` is the number of languages.
- **Single texts** go through `tx(lang, "English", "Español", "Français", "中文")` where they are used. The order of the four arguments is fixed; `blood-lint.json` allows that four-string signature on purpose.

Functions that build sentences take the language as their first argument (`slap_tip(l, cat, ex)`, `parent_text(l, root, scale)`, `feel_text(l, stats)`). Tests check the Spanish wording with `LANG_ES`, and `i18n.blood` has a test that no list entry is empty in any language.

### Adding a language

1. Add its code to `LANG_NAMES` in `i18n.blood` and a `LANG_XX` constant.
2. Add one more list to every `_L` constant (the compiler points at each one, because the array sizes change).
3. Add one more parameter to `tx` and one more argument to every call (search for `tx(`).
4. Take screenshots of every mode: long words can push the top bar or the label column (84 pt).

### Adding a scale

Scales are in three parallel lists: `SCALE_MASKS` in `theory.blood`, and `SCALE_NAMES_L` and `SCALE_TIPS_L` in `i18n.blood`. To add one:

1. Add it **at the end** of the mask list and of each language's name and tip lists, and raise the sizes (`[u64; 71]` becomes `[u64; 72]`, `[[str; 71]; 4]` becomes `[[str; 72]; 4]`) and `SCALE_COUNT`. Do not reorder the existing ones: each scale's number is saved in the preferences and used by the progressions.
2. The mask has one bit for each semitone that sounds, counting from the root: bit 0 is the root, bit 1 the b2, bit 2 the 2, and so on up to bit 11, the 7. To compute it:
   ```powershell
   (0,2,3,5,7,9,10 | ForEach-Object { [math]::Pow(2, $_) } | Measure-Object -Sum).Sum   # Dorian: 1709
   ```
3. The tip is one short line saying how the scale sounds or which chord it goes over, in all four languages.
4. Add the scale's number to a family in `family_scales`. The test "every scale has a mask, a tip and one family" checks that it is in exactly one.
5. If it has a note that gives it its colour (the #4 of Lydian, the b2 of Phrygian), add it to `char_note` in `modal.blood`. If it is a mode of another scale, place it in `mode_family` so the app says where it comes from.
6. Check how its degrees are spelled (`scale_degrees`) and its chord's name (`chord_name`). If they come out wrong, adjust `degree_name`, `chord_third`, `chord_fifth` or `chord_seventh`, and add the case to the test "rare scales are named and spelled".

### Adding a groove

In `groove.blood`, add the name to `GROOVE_NAMES` and its bar to `groove_hits`. Each hit is `hit(start, length, degree)`, measured in sixteenths (a bar has 16). Degrees are symbolic (0 root, 1 third, 2 fifth, 3 seventh, 4 octave, 5 sixth, 6 fourth, 7 leading note), so the same groove works for any scale and chord.

### Adding a slap exercise

In `slap.blood`, each category in `SLAP_CATEGORIES_L` has three exercises (`SLAP_PER_CATEGORY`), easiest first. A new exercise needs its name in `slap_names`, its bar in `slap_hits` and, if needed, the tip in `slap_tip` and the tempo in `slap_bpm`. Hits are written with shortcuts: `th` thumb, `po` pop, `gh` dead note, `ha` hammer-on, `pu` pull-off, `sl` slide, `up` thumb upstroke and `lh` left-hand slap. `tied` makes each note last until the next hit.

If you add a category, also place it in one of the three groups in `group_cats`.

### Publishing a release

1. Raise the version in `package.blood` and in `APP_VERSION` (`main.blood`, shown in About). They must match.
2. Run `powershell -ExecutionPolicy Bypass -File tools\package.ps1`.
3. Create a GitHub release tagged `v<version>` and attach `dist\BajoStudio-portable.zip`. The README's download link always points to the latest release's zip, so keep that file name.

## Conventions

### Code

- Comments and code names are in English, as in the rest of the project.
- Keep functions small, with a `///` comment that says what they return.
- `blood lint` is strict on purpose. For example, it does not accept a `catch` that swallows the error without naming it. Do not disable a rule to make it pass: if you think the rule does not apply, explain it in the pull request.

### App texts

- Every text the user sees goes through `tx` or an `_L` list, in all four languages. English is the default.
- Spanish uses Argentine *voseo*: "Tocá", "Elegí", "Buscala en el mástil".
- Short, concrete sentences. A playing tip fits on one line.
- Notes in English notation (C, D, Eb, F#) and degrees as written in harmony (1, b3, #4, b7), in every language.

### Interface

The interface follows the Windows design principles (Fluent):

- A single accent colour, amber, for what can be played and what is selected. Teal is reserved for "sounding now". Do not add other colours for buttons.
- Type on the Windows scale: 14 for body text and 12 for supporting text.
- 4 pt corners on controls and 8 pt on cards.
- Controls do not move between modes. If something does not apply to a mode, it is hidden, but the rest stays put.
- The window is 960 x 720 and the transport bar at the bottom must always be visible. Cards fold like an accordion when space runs out.

## Reporting a bug

Open an issue with:

- What you did, step by step.
- What you expected to happen and what happened.
- The mode, bass, root, scale and language you had selected.
- Your Windows version and, if you can, a screenshot.

## License

Bajo Studio uses the [MIT license](LICENSE). By sending a pull request you agree that your contribution is published under that same license.
