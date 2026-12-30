# iris

A chord instrument for synth sounds, after the workflow of the Telepathic Instruments Orchid. Your left hand holds chord buttons, your right hand plays one root key, and the whole chord sounds. A dial moves the voicing, a bass plays under the chord, and eight performance modes strum, arpeggiate or pattern it.

## Turn it on

`shift` + `sequencer`

1. On a synth sound, hold `shift` and press the `sequencer` key: the unit's list of sequencers.
2. Pick **IRIS**.
3. Press the `sequencer` key once: iris's page comes up. Press it again for plain notes.

## The keys

The keyboard's left octave is the chord buttons and four keys that set things while you play. The right octave is the root.

| Key (left octave) | What it is |
| --- | --- |
| white `F` `G` `A` `B` | the chord types: **dim**, **min**, **maj**, **sus** |
| black `F#` `G#` `A#` | the extensions **6**, **m7**, **M7**: **m7** sits beside **min**, **M7** beside **maj** |
| white `C` | the extension **9**, under the thumb |
| black `C#` | bass on and off |
| black `D#` | hold: the chord rings on, or not |
| white `D` `E` | voicing down a step, voicing up a step |

The page draws this octave with each key's name, and lights the buttons you hold.

- **A right key alone** plays its single note.
- **Hold a type, press a right key**: the chord. **maj** + `C` is C major.
- **Add extensions**, as many as you like: **maj** + **M7** + `C` is Cmaj7. An extension with no chord type plays on a major chord: **m7** + `C` is C7, **M7** + `C` is Cmaj7.
- **Press the key first or the buttons first.** While you hold a type the chord follows the buttons; let every button go and the chord stays.
- **Two types together** are a secret chord: **dim** + **sus** a power chord (C5), **maj** + **sus** augmented, **min** + **sus** m(add4), **min** + **dim** m(b6), **maj** + **dim** (b6), **maj** + **min** 7#9. Of three, the first two you pressed count.
- **Two right keys**: the newest is the chord. Let it go and the one still held sounds again.
- **The arrows** are the unit's octave, as always.
- **MIDI notes** from outside are all roots, whatever their octave.

The unit's synth has six voices. A chord with more tones than that loses its fifth first, then its sixth. With the bass on the same sound, the chord keeps five.

## The knobs

One rule for all four: **a press is on or off, a turn is which, `shift` + a turn is how.**

| Knob | Press | Turn | `shift` + turn | Hold down + turn |
| --- | --- | --- | --- | --- |
| `blue` | voicing back to 0 | the voicing, -6 to +6 | | |
| `ochre` | **block**, or the mode you last used | the performance mode | the mode's variation | |
| `grey` | bass on or off | the bass's octave | the sound the bass plays on | the bass's level |
| `orange` | key mode on or off | the key | right **hold**, left **free** | transpose |

- Every turn is heard at once on a chord you hold, without striking it again.
- A turn of `grey` or `orange` while the bass or the key mode is off switches it on, and changes nothing else.
- `grey` and `orange` have one thing more, as the Orchid's dials: hold the knob down and turn it. Letting go after such a turn switches nothing on or off.

## The page

- **The top row**, one column a knob in the knob's colour: the voicing, the performance mode, the bass, the key. Under each is what the knob sets with `shift`. That lower line is grey until it matters: it takes the knob's colour for a moment whenever the knob (or a key that does its work) sets anything, and while you hold `shift`.
- **Left**: the chord's name, written as the Orchid writes it: what you hold is what it says. **Dm7** is min + m7, **CM79** is maj + M7 + 9, **Gsusm7** is sus + m7. Three extensions at once are **JAZZ** and all four are **WTF**.
- **The left octave**, each key with its name. The buttons you hold are lit, and so are **bass** while the bass is on and **hold** while it holds.
- **Right**: a bed of irises that sways in time with the tempo. It has twelve plots, C to B from the left, and every note of the chord stands on its plot. Each knob owns a part of it.

| Part | Knob | What it says |
| --- | --- | --- |
| the irises | `blue` | a note that sounds has its bloom open and its name on a label under it; the root's label is the pale one. The higher the note's octave, the taller the stem and the paler the bloom: dark violet at the bottom, then violet, pink, cream and white. A higher voicing is a taller, paler bed |
| the buds and the bee | `ochre` | a note of the chord you hold that is silent for now stands as a shut bud, so an arp or a pattern is seen opening one bloom after another. The bee flies only while something sounds: it hovers over the bed for **block** and goes to the bloom that started last in the other modes |
| the toad | `grey` | dark while the bass is off, grey while it is on. It sits under the root's plot and hops to a new root. While the bass sounds its chest is puffed white and says the bass's note |
| the sky and the canes | `orange` | a sun for a major key, a moon for a minor one, empty while the key mode is off. While hold is on every plant is tied to a red cane |

### Voicing

Each step up lifts the chord's lowest note above its highest; each step down drops the highest under the lowest. Three steps up on a triad is the same chord an octave higher.

### Key mode

Press `orange`, then turn it to one of the 24 major and minor keys. Or hold `orange` down and press a right key: that note is the key, and the key mode is on. Hold **min** as well for a minor key. The page says **key ?** while it waits, and the key you press plays nothing.

Now every root plays the chord that fits the key: in C major, `D` plays Dm. A held type still wins, and extensions still add to the key's chord.

A note outside the key moves to the scale's note under it, as on the Orchid: in C major, `C#` plays Csus. It plays that note's sus chord when the key has all its notes, and its own chord of the key when not: in C major, `F#` plays F major.

### Transpose

Hold `orange` down and turn it: everything iris plays moves by a semitone a step, up to an octave either way. You play the same keys and buttons, and the page names the chord as it sounds. The amount stands after the key in the top row (**C maj +3**). It is back to zero after a restart, as on the Orchid.

### Bass

Press `grey`, or the **bass** key, for a bass note under each chord: the chord's root, one to three octaves down. Single notes get no bass.

Hold `grey` down and turn it for the bass's level, **level 1** to **level 8**: how hard the bass is played beside the chord, 8 as hard as the chord.

The bass plays the sound you give it, as the chords play the sound you're on. The first time you switch the bass on, the page asks where it plays: turn `grey` to pick, play a chord to hear it, and press `grey` to keep it. Later, `shift` + turn `grey` changes it: **same sound** (the sound you're on), then **on sound 1** to **on sound 8**, the synth sounds on the unit's keys 1 to 8. Put any bass sound you like on that one, with the unit's own sound list. On a sound of its own the bass takes none of the chord's six voices. A bass note never goes under the low E of a bass guitar: lower than that it is raised an octave, so the lowest octave setting changes only the higher roots. On an open-field before 0.40 the bass stays on the sound you're on.

Two sounds at once cost the unit more than one. When the chord's sound and the bass's are too much together, the unit ends the bass note and keeps the chord: the knob's column reads **bass cut, too heavy** for a few seconds, and the bass is back with the next chord. If you see it often, give the bass a lighter sound: one with no effect and no LFO costs least. **bass cut, no room** means the unit had no place for the note at all, as when other packs hold every extra sound.

### Hold

With **hold** the chord rings on after you let the key go, until the next key. Set it **free** and it stops.

## The performance modes

Turn `ochre` for the mode, `shift` + `ochre` for its variation.

| Mode | What it does | Variation |
| --- | --- | --- |
| **block** | every note at once | |
| **strum** | low to high, one after another | the time between notes, 8 to 170 ms |
| **strum 2** | the same over two octaves, six notes at most | the same |
| **slop** | every note a little late and a little softer, differently each time | how late at most, 10 to 160 ms |
| **arp** | one note at a time, in time with the tempo | up, down, up-down or random, in 1/8 or 1/16 |
| **arp 2** | the same over two octaves | the same |
| **pattern** | the chord in a rhythm of one bar | eleven patterns |
| **harp** | up over three octaves and down again, while you hold | the time between notes, 20 to 140 ms |

The bass holds under every mode. Arp and pattern follow the unit's clock. The first note sounds as you press; the ones after it fall on the unit's sixteenths (or eighths), so what you record lies on the tape's grid. Change the chord while one still sounds, held or ringing under hold, and the arp or pattern carries on in time through the new chord: its next step plays the new notes, and the bass moves at once. After a silence a chord starts its pattern from the beginning.

## Good to know

- iris plays the synth sound you're on: any engine, any sound of your own.
- Everything you set is kept over a restart, but the transposition.
- Without the pack, **IRIS** leaves the list. It changes nothing in the firmware.
- It needs open-field with a base of level 5 or later.
