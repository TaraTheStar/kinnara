# Design

Why iris is shaped the way it is. How it is played is in
[iris/manual.md](../iris/manual.md); where it follows the Orchid and where it does not is
in the [pack's README](../iris/README.md#what-follows-the-orchid-and-what-does-not).

## What it is for

The Orchid's workflow on an OP-1 Field: chord buttons under one hand, a root
under the other, a voicing dial, a bass, performance modes. The sequencer is
what sets the Orchid apart, so iris is a sequencer and nothing else. It brings
no sounds: the unit has engines and effects, and the sound is the player's to
choose. A synth engine with sounds of its own was built and taken out for that
reason.

The looper, beats and drum mode are left out because the unit's tape and drum
do that work.

## What the design has to fit

- 24 keys in two octaves, F to E twice.
- Four knobs, each turned, pressed, and both again with shift.
- A 480 by 224 screen, painted with boxes, lines, a 5 by 7 font, pixel blocks
  and coverage masks.
- Six synth voices. The bass can play on another synth sound, and takes none
  of the six there.
- No floating point, no division, no library.

## The keys

Two rows, as the Orchid's buttons: the four types on the white keys `F G A B`,
the extensions 6, m7, M7 on the black keys over them with m7 beside min and M7
beside maj, and 9 on `C` under the thumb. The keys that set things while
playing sit to their right: bass, hold, voicing down and up.

**maj stays**, though a major chord is the commonest: a bare right key is a
single note, as on the Orchid, so major needs a button.

**An extension with no type plays on a major chord.** On the Orchid it plays
nothing, and here that read as the buttons being broken.

## The knobs

One rule for all four: a press is on or off, a turn is which, shift and a turn
is how. The earlier layout gave each knob its own grammar, and settings that
worked were taken for broken because they were not found.

- Hold is shift and a turn of the key's knob, to keep to the rule, and has a
  key as well.
- A turn of the bass's or the key's knob while it is off switches it on and
  changes nothing else, so that a turn is always seen and heard.
- A knob held down and turned (transpose, the bass's level) is the Orchid's
  own gesture, kept for the two settings that are set once and left.

## The bass

The bass plays a sound the player picks, as the chords do: the sound the unit
is on, or one of the eight synth sounds. iris has no bass sounds of its own.
Which sound it is decides whether the bass fits, so the page asks for it the
first time the bass is switched on, and does not leave it to a shift layer.

On a sound of its own the bass is the first thing the unit's load guard ends
when the two sounds cost too much together. iris reads the unit's record of
each note it ended, so the page shows no bass that is not there, and says
**bass cut** on the knob: the cure is a lighter bass sound, which only the
player can choose. A cut bass is not struck again until the next chord. A
unit with no room a moment ago has none now, and a bass that comes and goes
inside one chord is worse than one that is missing.

The bass modes unison, single notes and solo are out: the bass plays under
chords.

## Under a held key, and under hold

- The play styles simple and free are out; iris plays the Orchid's advanced
  style. They differ only when buttons change under a held root, and were
  taken for doing nothing.
- Under hold the chord buttons do nothing to the ringing chord. The buttons
  are pressed before the root, so reshaping the chord that rings would change
  it while the next one is being prepared.

## Arp and pattern

- **The first note sounds at the press; the steps after it fall on the unit's
  sixteenths**, so that what is recorded lies on the tape's grid. A sixteenth
  less than half a step away is passed over.
- **A chord that replaces one still sounding carries on in time**: the next
  step plays the new notes, and the bass moves at once. After a silence a
  chord starts its pattern from the beginning.
- The eleven patterns and every timing value are this pack's own. The
  Orchid's are not published.

## The page

One line a knob in the knob's colour, with its shift value under it, grey
until it matters. The page has to show what iris is doing: every setting has a
place on it, hold included.

The picture is a bed of irises of which each knob owns a part (the irises the
voicing, the buds and the bee the performance mode, the toad the bass, the sky
and the canes the key and hold). A page of values alone was functional and
lost the whimsy of the unit's own screens; a picture beside the values, owned
by nothing, was decoration. The bee flies only while something sounds:
movement with nothing playing distracts.

## Settings

`iris.bin` is written byte by byte in an order of its own, so the file does
not follow the struct, and read back through bounds, so a file from elsewhere
does no harm. The transposition is not kept, as on the Orchid.
