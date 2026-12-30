# iris

A chord instrument for the OP-1 Field, after the Telepathic Instruments Orchid: chord buttons under the left hand, one root key under the right, a voicing dial, a bass, and performance modes. [The manual](manual.md) says how it is played.

It plays whatever synth sound the unit is on. It brings no sounds of its own: the sound is yours to choose.

![C7 held in block mode: the chord's name, the buttons held, and an iris in bloom for each note](img/chord.png)

An arp on A minor 9 with the bass and hold on, and the question the page asks the first time the bass is switched on:

![An arp on Am9 in the key of C minor, the bass on and hold set](img/arp.png)

![The page asking which sound the bass plays on](img/bass-asked.png)

The pictures are the pack's own page, painted by its code on a computer (`make pictures`): the unit's screen shows the same pixels.

## Status

**Version 1. The pack loads and plays on an OP-1 Field (OS 1.7.3+1, open-field 0.58).** Tried by hand in short sessions, not tested thoroughly there.

| What | State |
| --- | --- |
| Chord engine (`iris/iris_core.h`) | Tested on the host: `make test` |
| The knobs, setting keys and settings file (`iris/iris.cpp`) | Tested on the host: `make test-pack OPEN_FIELD=<a checkout of open-field>` |
| `iris/iris.pack` | Built and committed by the [`pack` workflow](../.github/workflows/pack.yml) from the sources beside it |
| On a unit | It loads, plays chords, takes its knobs and steps through its performance modes: the keys, knobs, page, the bass on a synth sound of its own, the quick key select and the note outside the key work, and says so when the unit cuts the bass |

Still open on the unit:

- **How long the pack keeps the unit masked** in its key and tick callbacks: no fault heard, not measured.

What is not here: the Orchid's sounds and effects (its synth engines, chorus, reverb and the rest: the unit's own engines and effects do that work) and its looper.

## What follows the Orchid, and what does not

Checked against the Orchid Operation Manual, version 4.0.1.

- **As the manual has it**: the eight buttons in two rows, types and extensions; extensions stacking; a single note with no button; the six secret chords; the voicing dial's rule (lowest note up, highest note down); key mode with a held type overriding it, and a press of the key dial for on and off; the quick key select (hold the key dial, press a note, min for minor); the bass as a part of its own with a sound of its own, a press for on and off; the list of performance modes; the chord names ("what you play is what you get", JAZZ for three extensions, WTF for four).
- **A reading of the manual**: a note outside the key. The manual says it moves to the nearest note of the scale and gives one example (C# in C plays Csus). This pack moves it to the scale's note under it and plays that note's sus chord when the key holds all of it, else its triad of the key.
- **Not as the Orchid**:
  - An extension with no type plays on a major chord; on the Orchid it plays nothing outside key mode.
  - Three secret chords (min + dim, maj + dim, maj + min) need no extension held; the Orchid's table has 6, 6 and m7 held with them.
  - A press of the voicing knob goes back to 0; on the Orchid it switches between split and octave for single notes.
  - The performance mode's variation is `shift` and a turn; on the Orchid the mode is picked from a list and the dial then sets it.
  - The bass's sound is one of the unit's synth sounds, picked by the owner; the Orchid has bass sounds of its own and a bass voicing dial (here: a turn of the bass's knob). The bass's level is how hard it is played (its velocity), not a volume.
- **Left out**: the play styles simple and free (iris plays the advanced one) and the bass modes unison, single notes and solo (the bass plays under chords). The manual's "extension addition" choice (add the note, or play the whole chord again) is not here.
- **Not from the Orchid at all**: the natural minor for minor keys; every timing value; the eleven patterns; hold.

## What is where

| Path | What |
| --- | --- |
| `iris_core.h` | The chord engine: chords, voicing, key mode, bass, performance modes. Calls nothing of the unit |
| `iris.cpp` | The pack: the sequencer's callbacks, the knobs, the page, the settings file |
| `recipe.json` | What the pack is built from and what its card asks of the base |
| `manual.md`, `changes.json` | The manual and the notes of each version, in the form open-field's install page reads |
| `tests/` | The host tests: `make test` and `make test-pack` at the repository's root |

The chord engine keeps to what on-device code may do (no library, no division, no floating point), so the same file runs in the pack and in the tests. Why it is shaped this way is in [docs/design.md](../docs/design.md).
