// iris: the chord engine. Portable and freestanding: no library, no division, no floating point, no statics with
// constructors. It is compiled into the pack (pack/iris.cpp) and into the host tests (tests/), from this one file.
//
// The model, after the Telepathic Instruments Orchid's workflow:
//   - eight chord buttons: four types (dim, min, maj, sus) and four extensions (6, m7, M7, 9);
//   - a root note from the keyboard. With no type held and key mode off, the root plays alone;
//   - two types held together make a "secret chord" (the first two held count);
//   - key mode gives each root the chord that fits the key; a held type overrides it;
//   - a voicing dial: each step up lifts the lowest note above the highest, each step down drops the highest;
//   - a bass voice under the chord;
//   - performance modes: block, strum, strum over two octaves, slop, arp, arp over two octaves, pattern, harp.
//
// Nothing here calls the unit. Every function that can start or end a note writes what to do into an IrisActs, and
// the caller plays it. Time is microseconds, counted by iris_tick from the length of each clock pulse.

#ifndef IRIS_CORE_H
#define IRIS_CORE_H

typedef unsigned int iu32;
typedef unsigned short iu16;
typedef unsigned char iu8;

enum { IRIS_DIM = 0, IRIS_MIN = 1, IRIS_MAJ = 2, IRIS_SUS = 3, IRIS_6 = 4, IRIS_m7 = 5, IRIS_M7 = 6, IRIS_9 = 7, IRIS_BUTTONS = 8 };
enum { IRIS_EXT_6 = 1, IRIS_EXT_m7 = 2, IRIS_EXT_M7 = 4, IRIS_EXT_9 = 8 };
enum { IRIS_Q_NOTE = 0, IRIS_Q_DIM, IRIS_Q_MIN, IRIS_Q_MAJ, IRIS_Q_SUS, IRIS_Q_5, IRIS_Q_AUG, IRIS_Q_MADD4, IRIS_Q_MB6, IRIS_Q_B6, IRIS_Q_7S9,
       IRIS_QUALITIES };
enum { IRIS_BLOCK = 0, IRIS_STRUM, IRIS_STRUM2, IRIS_SLOP, IRIS_ARP, IRIS_ARP2, IRIS_PATTERN, IRIS_HARP, IRIS_MODES };
enum { IRIS_BASS_LOWEST = 28 };      // the E of a bass guitar, 41 Hz: a bass note under it is raised by octaves, since few sounds and no small speaker carry it
enum { IRIS_VOICING_MOST = 6, IRIS_BASS_OCTAVES = 3, IRIS_BASS_LEVELS = 8, IRIS_TRANSPOSE_MOST = 12, IRIS_KEYS = 24, IRIS_PATTERNS = 11, IRIS_VARS = 8 };
enum { IRIS_NOTES_MOST = 6, IRIS_HELD = 8, IRIS_SEQ = 36, IRIS_PEND = 12, IRIS_GATES = 16, IRIS_ACTS = 64, IRIS_NONE = 255 };

// What to play. One act is a word: bit 15 the bass voice, bit 14 a note on, bits 7 to 13 the velocity, bits 0 to 6
// the note.
enum { IRIS_ACT_BASS = 0x8000, IRIS_ACT_ON = 0x4000 };
struct IrisActs { iu32 n; iu16 a[IRIS_ACTS]; };

// How many values of `var` each mode has (block has none).
static const iu8 IRIS_VAR_COUNT[IRIS_MODES] = { 1, IRIS_VARS, IRIS_VARS, IRIS_VARS, IRIS_VARS, IRIS_VARS, IRIS_PATTERNS, IRIS_VARS };

struct IrisSettings {
    signed char voicing;    // -6 to 6
    iu8 perform;            // IRIS_BLOCK ...
    iu8 var[IRIS_MODES];    // each mode's variation: the strum's speed, the arp's order and rate, the pattern ...
    iu8 bass_on;
    iu8 bass_octave;        // 0 to 2: one to three octaves under the root
    iu8 bass_level;         // 1 to 8: the bass's velocity, in eighths of the chord's
    iu8 bass_separate;      // the bass plays on a sound of its own, so it takes none of the chord's six voices
    iu8 key_on;
    iu8 key;                // 0 to 23: the tonic's pitch class x 2, + 1 for minor
    iu8 latch;
    signed char transpose;  // -12 to 12: everything that sounds, in semitones
};

struct IrisHeld { iu16 id; iu8 note, vel; };
struct IrisPend { iu32 due; iu8 note, vel, used; };
struct IrisGate { iu32 due; iu8 note, used; };

struct Iris {
    IrisSettings set;
    iu8 dirty, live_mode, live_var;
    iu8 buttons;                    // bit b set while button b is held
    iu8 type_order[4], type_n;      // the types held, the first held first
    IrisHeld held[IRIS_HELD];       // the roots held, the newest last
    iu8 held_n;
    iu8 active, latched;            // a chord is on; it rings with no key held
    iu8 root, vel, quality, ext;    // the chord that is on
    iu8 played;                     // the root as the key gave it: in key mode `root` may lie a semitone under it
    iu8 notes[8], n;                // its voiced notes, low to high
    iu8 bass_want, bass_snd;        // the bass note it asks for, and the one sounding (IRIS_NONE for none)
    iu8 seq[IRIS_SEQ], seq_n;       // what the mode plays through
    iu8 stepping;
    iu8 pulse;                      // where the last tick stood in the unit's eighth note, 0 to 47: a sixteenth at 0 and at 24
    iu32 step, step_due;            // the step to play next; when, for the harp, whose steps are a time
    iu32 step_wait;                 // and for an arp or a pattern, whose steps are the clock's: the ticks until it
    IrisPend pend[IRIS_PEND];
    IrisGate gate[IRIS_GATES];
    iu32 snd[4];                    // the chord voice's sounding notes, a bit a note
    iu32 now, us, rng;
};

// ------------------------------------------------------------------------------------------------ theory

static inline unsigned iris_pc(unsigned n) {
    while (n >= 12u) n -= 12u;
    return n;
}

// The chord tones of a quality, a bit for each semitone above the root.
static const iu32 IRIS_TONES[IRIS_QUALITIES] = {
    0x1,                                    // a single note
    (1u << 0) | (1u << 3) | (1u << 6),      // dim
    (1u << 0) | (1u << 3) | (1u << 7),      // min
    (1u << 0) | (1u << 4) | (1u << 7),      // maj
    (1u << 0) | (1u << 5) | (1u << 7),      // sus4
    (1u << 0) | (1u << 7),                  // 5
    (1u << 0) | (1u << 4) | (1u << 8),      // aug
    (1u << 0) | (1u << 3) | (1u << 5) | (1u << 7),              // m(add4)
    (1u << 0) | (1u << 3) | (1u << 7) | (1u << 8),              // m(b6)
    (1u << 0) | (1u << 4) | (1u << 7) | (1u << 8),              // (b6)
    (1u << 0) | (1u << 4) | (1u << 7) | (1u << 10) | (1u << 15) // 7#9
};
static const iu8 IRIS_EXT_TONE[4] = { 9, 10, 11, 14 };

static inline unsigned iris_count(iu32 m) {
    unsigned c = 0;
    while (m) { m &= m - 1u; ++c; }
    return c;
}

static inline int iris_has_pc(iu32 tones, unsigned pc) {
    for (unsigned i = 0; i < 24u; ++i) if (((tones >> i) & 1u) && iris_pc(i) == pc) return 1;
    return 0;
}

// The tones of a chord: the quality's, each extension that is not there already added, and thinned to `most` notes:
// the fifth goes first, then the sixth, then the highest.
static inline iu32 iris_tones(unsigned quality, unsigned ext, unsigned most) {
    if (quality >= (unsigned)IRIS_QUALITIES) quality = IRIS_Q_NOTE;
    iu32 t = IRIS_TONES[quality];
    if (quality != (unsigned)IRIS_Q_NOTE) {
        for (unsigned e = 0; e < 4u; ++e) {
            if (!((ext >> e) & 1u)) continue;
            unsigned tone = IRIS_EXT_TONE[e];
            if (!iris_has_pc(t, iris_pc(tone))) t |= 1u << tone;
        }
    }
    if (most < 1u) most = 1u;
    while (iris_count(t) > most) {
        if (t & (1u << 7)) t &= ~(1u << 7);
        else if (t & (1u << 9)) t &= ~(1u << 9);
        else {
            unsigned top = 23;
            while (!((t >> top) & 1u)) --top;
            t &= ~(1u << top);
        }
    }
    return t;
}

// The quality the held types make. Two held together are a secret chord; of three, the first two held count.
static inline unsigned iris_type_quality(const iu8* order, unsigned n) {
    if (n == 0) return IRIS_Q_NOTE;
    if (n == 1) return (unsigned)IRIS_Q_DIM + order[0];
    unsigned pair = (1u << order[0]) | (1u << order[1]);
    switch (pair) {
        case (1u << IRIS_DIM) | (1u << IRIS_SUS): return IRIS_Q_5;
        case (1u << IRIS_MAJ) | (1u << IRIS_SUS): return IRIS_Q_AUG;
        case (1u << IRIS_MIN) | (1u << IRIS_SUS): return IRIS_Q_MADD4;
        case (1u << IRIS_MIN) | (1u << IRIS_DIM): return IRIS_Q_MB6;
        case (1u << IRIS_MAJ) | (1u << IRIS_DIM): return IRIS_Q_B6;
        case (1u << IRIS_MAJ) | (1u << IRIS_MIN): return IRIS_Q_7S9;
    }
    return (unsigned)IRIS_Q_DIM + order[0];
}

// Key mode: the triad on each of the seven notes of the scale (the minor key is the natural minor); the tables hold
// twelve, and only the scale's seven are read. A note outside the key is moved to the scale's note under it, as the
// Orchid's manual has it ("shift the note to the nearest note within the scale ... if you press C# while in the key
// of C, Orchid will play a Csus"). The manual gives that one example and says the chords use only notes of the key;
// the rule here is this pack's reading of it: the note under plays its sus chord when the key holds all of it, and
// its own triad of the key when not (F# in C major: F major, since Fsus has a Bb).
static const iu8 IRIS_KEY_MAJOR[12] = { IRIS_Q_MAJ, IRIS_Q_MAJ, IRIS_Q_MIN, IRIS_Q_MAJ, IRIS_Q_MIN, IRIS_Q_MAJ, IRIS_Q_DIM,
                                        IRIS_Q_MAJ, IRIS_Q_MAJ, IRIS_Q_MIN, IRIS_Q_MAJ, IRIS_Q_DIM };
static const iu8 IRIS_KEY_MINOR[12] = { IRIS_Q_MIN, IRIS_Q_MAJ, IRIS_Q_DIM, IRIS_Q_MAJ, IRIS_Q_DIM, IRIS_Q_MIN, IRIS_Q_DIM,
                                        IRIS_Q_MIN, IRIS_Q_MAJ, IRIS_Q_DIM, IRIS_Q_MAJ, IRIS_Q_DIM };
enum { IRIS_SCALE_MAJOR = 0xab5, IRIS_SCALE_MINOR = 0x5ad };      // a bit a note above the tonic: 0 2 4 5 7 9 11, and 0 2 3 5 7 8 10

// The chord a root plays in a key: its quality, and in `*down` how many semitones under the root it sounds (0 or 1).
static inline unsigned iris_key_chord(unsigned key, unsigned root, unsigned* down) {
    unsigned tonic = (key >> 1) < 12u ? key >> 1 : 0u;
    unsigned degree = iris_pc(iris_pc(root) + 12u - tonic);
    unsigned scale = (key & 1u) ? (unsigned)IRIS_SCALE_MINOR : (unsigned)IRIS_SCALE_MAJOR;
    const iu8* triads = (key & 1u) ? IRIS_KEY_MINOR : IRIS_KEY_MAJOR;
    *down = 0;
    if ((scale >> degree) & 1u) return triads[degree];
    if (root == 0u) return triads[degree];              // nothing under the lowest note
    *down = 1;
    unsigned under = degree - 1u;                       // a note outside either scale always has a scale note under it
    unsigned fourth = iris_pc(under + 5u), fifth = iris_pc(under + 7u);
    if (((scale >> fourth) & 1u) && ((scale >> fifth) & 1u)) return IRIS_Q_SUS;
    return triads[under];
}

static inline unsigned iris_key_quality(unsigned key, unsigned root) {
    unsigned down;
    return iris_key_chord(key, root, &down);
}

static inline void iris_sort(iu8* v, unsigned n) {
    for (unsigned i = 1; i < n; ++i) {
        iu8 x = v[i];
        unsigned j = i;
        while (j > 0 && v[j - 1] > x) { v[j] = v[j - 1]; --j; }
        v[j] = x;
    }
}

// The notes of a chord on `root`, voiced: close position from the root, then for each step of the dial up the
// lowest note lifted by octaves until it lies above the highest, and for each step down the highest dropped under
// the lowest. Notes that leave 0 to 127 are brought back by octaves. Sorted low to high, no note twice. Answers how
// many, 8 at most.
static inline unsigned iris_voice(unsigned root, iu32 tones, int voicing, iu8* out) {
    int v[8];
    unsigned n = 0;
    for (unsigned i = 0; i < 24u && n < 8u; ++i) if ((tones >> i) & 1u) v[n++] = (int)root + (int)i;
    if (n == 0) return 0;
    for (; voicing > 0 && n > 1u; --voicing) {
        unsigned lo = 0, hi = 0;
        for (unsigned i = 1; i < n; ++i) { if (v[i] < v[lo]) lo = i; if (v[i] > v[hi]) hi = i; }
        int top = v[hi];
        while (v[lo] <= top) v[lo] += 12;
    }
    for (; voicing < 0 && n > 1u; ++voicing) {
        unsigned lo = 0, hi = 0;
        for (unsigned i = 1; i < n; ++i) { if (v[i] < v[lo]) lo = i; if (v[i] > v[hi]) hi = i; }
        int bottom = v[lo];
        while (v[hi] >= bottom) v[hi] -= 12;
    }
    unsigned m = 0;
    for (unsigned i = 0; i < n; ++i) {
        int x = v[i];
        while (x > 127) x -= 12;
        while (x < 0) x += 12;
        unsigned dup = 0;
        for (unsigned j = 0; j < m; ++j) if (out[j] == (iu8)x) dup = 1;
        if (!dup) out[m++] = (iu8)x;
    }
    iris_sort(out, m);
    return m;
}

// ------------------------------------------------------------------------------------------------ names

static const char IRIS_NOTE_NAMES[12][3] = { "C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
static const char* const IRIS_QUALITY_NAMES[IRIS_QUALITIES] = { "", "dim", "m", "", "sus", "5", "+", "madd4", "m(b6)", "(b6)", "7#9" };

static inline unsigned iris_put(char* out, unsigned at, unsigned room, const char* text) {
    while (*text && at + 1u < room) out[at++] = *text++;
    out[at] = 0;
    return at;
}

// The chord's name by the Orchid's own framework (its manual, chapter 6): the root, the type ("", "m", "sus", "dim"),
// then the extensions as they are held, with nothing worked out: "what you play is what you get". A minor seventh is
// "7" (after sus, "m7"), a major seventh "M7", then "6" and "9": "C7", "CM79", "Cm76", "Csusm7", "Cdim9". Three
// extensions are "JAZZ" and four are "WTF". The six secret chords keep a chart's names, the Orchid's "C+" and "C5"
// among them. `room` 24 holds every name.
static inline unsigned iris_name(unsigned root, unsigned quality, unsigned ext, char* out, unsigned room) {
    unsigned at = iris_put(out, 0, room, IRIS_NOTE_NAMES[iris_pc(root)]);
    if (quality == (unsigned)IRIS_Q_NOTE || quality >= (unsigned)IRIS_QUALITIES) return at;
    ext &= 15u;
    if (quality == (unsigned)IRIS_Q_7S9) ext &= ~(unsigned)IRIS_EXT_m7;      // it holds its seventh already
    at = iris_put(out, at, room, IRIS_QUALITY_NAMES[quality]);
    unsigned held = (ext & 1u) + ((ext >> 1) & 1u) + ((ext >> 2) & 1u) + ((ext >> 3) & 1u);
    if (held == 4u) return iris_put(out, at, room, "WTF");
    if (held == 3u) return iris_put(out, at, room, "JAZZ");
    if (ext & (unsigned)IRIS_EXT_m7) at = iris_put(out, at, room, quality == (unsigned)IRIS_Q_SUS ? "m7" : "7");
    if (ext & (unsigned)IRIS_EXT_M7) at = iris_put(out, at, room, "M7");
    if (ext & (unsigned)IRIS_EXT_6) at = iris_put(out, at, room, "6");
    if (ext & (unsigned)IRIS_EXT_9) at = iris_put(out, at, room, "9");
    return at;
}

// ------------------------------------------------------------------------------------------------ tables

// Milliseconds between the notes of a strum and of a harp, and the most a slopped note comes late.
static const iu16 IRIS_STRUM_MS[IRIS_VARS] = { 8, 15, 25, 40, 60, 85, 120, 170 };
static const iu16 IRIS_SLOP_MS[IRIS_VARS] = { 10, 20, 35, 50, 70, 95, 125, 160 };
static const iu16 IRIS_HARP_MS[IRIS_VARS] = { 20, 28, 38, 50, 65, 85, 110, 140 };

// The arp's variations: the order (var >> 1: up, down, up and down, random) and the step (var & 1: an eighth, a
// sixteenth note).
enum { IRIS_ARP_UP = 0, IRIS_ARP_DOWN = 1, IRIS_ARP_UPDOWN = 2, IRIS_ARP_RANDOM = 3 };

// The patterns: sixteen sixteenth notes a bar. A step's low two bits are how loud (0 a rest, 1 soft, 2 medium, 3
// full); its part is the whole chord (A), the lowest note (L) or the notes above it (U). They are this pack's own:
// the Orchid's eleven patterns are not published.
enum { IRIS_PART_ALL = 0, IRIS_PART_LOW = 4, IRIS_PART_UP = 8 };
#define A1 1
#define A2 2
#define A3 3
#define L2 (IRIS_PART_LOW | 2)
#define L3 (IRIS_PART_LOW | 3)
#define U1 (IRIS_PART_UP | 1)
#define U2 (IRIS_PART_UP | 2)
static const iu8 IRIS_PATTERN_STEPS[IRIS_PATTERNS][16] = {
    { A3, 0, 0, 0,  A2, 0, 0, 0,  A2, 0, 0, 0,  A2, 0, 0, 0 },         // 1  quarters
    { A3, 0, A1, 0, A2, 0, A1, 0, A2, 0, A1, 0, A2, 0, A1, 0 },        // 2  eighths
    { 0, 0, A3, 0,  0, 0, A2, 0,  0, 0, A3, 0,  0, 0, A2, 0 },         // 3  offbeats
    { L3, 0, U2, 0, L3, 0, U2, 0, L3, 0, U2, 0, L3, 0, U2, 0 },        // 4  low, high
    { A3, 0, 0, A2, 0, 0, A2, 0,  A3, 0, 0, A2, 0, 0, A2, 0 },         // 5  tresillo
    { A3, 0, A2, A2, A3, 0, A2, A2, A3, 0, A2, A2, A3, 0, A2, A2 },    // 6  gallop
    { L3, U1, U2, U1, L2, U1, U2, U1, L3, U1, U2, U1, L2, U1, U2, U1 },// 7  rolling sixteenths
    { A3, 0, 0, A2, 0, 0, A3, 0,  0, 0, A2, 0,  0, A2, 0, 0 },         // 8  piano stabs
    { A3, 0, 0, A2, 0, A2, 0, 0,  0, A3, 0, 0,  A2, 0, A1, 0 },        // 9  syncopated
    { L3, 0, 0, 0,  U2, 0, U1, 0, L2, 0, 0, 0,  U2, 0, U1, 0 },        // 10 ballad
    { A3, 0, 0, 0,  0, 0, A2, 0,  0, 0, 0, 0,  0, 0, 0, 0 }            // 11 charleston
};
#undef A1
#undef A2
#undef A3
#undef L2
#undef L3
#undef U1
#undef U2

// ------------------------------------------------------------------------------------------------ notes out

static inline void iris_act(IrisActs* a, unsigned word) {
    if (a->n < (iu32)IRIS_ACTS) a->a[a->n++] = (iu16)word;
}

static inline int iris_sounding(const Iris* s, unsigned note) {
    return (int)((s->snd[note >> 5] >> (note & 31u)) & 1u);
}

static inline void iris_off(Iris* s, IrisActs* a, unsigned note) {
    if (note > 127u || !iris_sounding(s, note)) return;
    s->snd[note >> 5] &= ~(1u << (note & 31u));
    iris_act(a, note);
}

static inline void iris_on(Iris* s, IrisActs* a, unsigned note, unsigned vel) {
    if (note > 127u) return;
    if (vel < 1u) vel = 1u;
    if (vel > 127u) vel = 127u;
    for (unsigned i = 0; i < (unsigned)IRIS_GATES; ++i) if (s->gate[i].used && s->gate[i].note == note) s->gate[i].used = 0;
    iris_off(s, a, note);
    s->snd[note >> 5] |= 1u << (note & 31u);
    iris_act(a, (unsigned)IRIS_ACT_ON | (vel << 7) | note);
}

// The bass moved to `note`. A note it sounds already is left ringing, unless the chord was struck (`again`): then
// the bass is struck with it, as a new note would be.
static inline void iris_bass(Iris* s, IrisActs* a, unsigned note, unsigned vel, int again) {
    if (s->bass_snd == note && (!again || note == (unsigned)IRIS_NONE)) return;
    if (s->bass_snd != (iu8)IRIS_NONE) iris_act(a, (unsigned)IRIS_ACT_BASS | s->bass_snd);
    if (note != (unsigned)IRIS_NONE && !s->set.bass_separate) iris_off(s, a, note);     // a chord note still ringing there gives way
    s->bass_snd = (iu8)note;
    unsigned level = s->set.bass_level;
    if (level >= 1u && level < (unsigned)IRIS_BASS_LEVELS) vel = (vel * level) >> 3;       // softer than the chord by eighths
    if (note != (unsigned)IRIS_NONE) iris_act(a, (unsigned)IRIS_ACT_BASS | (unsigned)IRIS_ACT_ON | ((vel > 127u ? 127u : vel < 1u ? 1u : vel) << 7) | note);
}

// The chord voice silent: every sounding note ended, nothing waiting.
static inline void iris_silence(Iris* s, IrisActs* a) {
    for (unsigned i = 0; i < (unsigned)IRIS_PEND; ++i) s->pend[i].used = 0;
    for (unsigned i = 0; i < (unsigned)IRIS_GATES; ++i) s->gate[i].used = 0;
    for (unsigned w = 0; w < 4u; ++w) {
        iu32 m = s->snd[w];
        for (unsigned b = 0; m; ++b, m >>= 1) if (m & 1u) iris_act(a, (w << 5) | b);
        s->snd[w] = 0;
    }
    s->stepping = 0;
}

static inline void iris_gate(Iris* s, IrisActs* a, unsigned note, iu32 due) {
    unsigned at = IRIS_GATES;
    for (unsigned i = 0; i < (unsigned)IRIS_GATES && at == (unsigned)IRIS_GATES; ++i) if (!s->gate[i].used) at = i;
    if (at == (unsigned)IRIS_GATES) {                       // full: the first gives way
        at = 0;
        iris_off(s, a, s->gate[0].note);
    }
    s->gate[at].note = (iu8)note;
    s->gate[at].due = due;
    s->gate[at].used = 1;
}

// What still sounds of the chord voice ended, before a step's own notes: a step that follows closely (the first of a
// chord struck between two sixteenths, a faster tempo) or plays another chord finds the voices free.
static inline void iris_hush(Iris* s, IrisActs* a) {
    for (unsigned i = 0; i < (unsigned)IRIS_GATES; ++i) s->gate[i].used = 0;
    for (unsigned w = 0; w < 4u; ++w) {
        iu32 m = s->snd[w];
        for (unsigned b = 0; m; ++b, m >>= 1) if (m & 1u) iris_act(a, (w << 5) | b);
        s->snd[w] = 0;
    }
}

static inline void iris_later(Iris* s, unsigned note, unsigned vel, iu32 due) {
    for (unsigned i = 0; i < (unsigned)IRIS_PEND; ++i) {
        if (s->pend[i].used) continue;
        s->pend[i].note = (iu8)note;
        s->pend[i].vel = (iu8)vel;
        s->pend[i].due = due;
        s->pend[i].used = 1;
        return;
    }
}

static inline iu32 iris_random(Iris* s) {
    iu32 x = s->rng ? s->rng : 0x9e3779b9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    s->rng = x;
    return x;
}

// A random number 0 to n - 1, n up to 65,535.
static inline unsigned iris_pick(Iris* s, unsigned n) {
    return (unsigned)(((iris_random(s) >> 16) * n) >> 16);
}

static inline int iris_due(iu32 now, iu32 due) {
    return (int)(now - due) >= 0;
}

// ------------------------------------------------------------------------------------------------ the chord

static inline int iris_sustained(unsigned mode) {
    return mode <= (unsigned)IRIS_SLOP;
}

// The quality and extensions the buttons and the key ask for on the played root, and in `*down` how far under it
// the chord sounds: 1 for a note outside the key with no type held, else 0.
static inline void iris_resolve(const Iris* s, unsigned* quality, unsigned* ext, unsigned* down) {
    unsigned q = iris_type_quality(s->type_order, s->type_n);
    *down = 0;
    if (q == (unsigned)IRIS_Q_NOTE && s->set.key_on) q = iris_key_chord(s->set.key, s->played, down);
    if (q == (unsigned)IRIS_Q_NOTE && (s->buttons >> 4)) q = IRIS_Q_MAJ;      // an extension with no type: on a major chord
    *quality = q;
    *ext = q == (unsigned)IRIS_Q_NOTE ? 0u : (unsigned)(s->buttons >> 4);
}

// The chord's root as it sounds: the root moved by the transposition, by octaves back inside the notes there are.
static inline unsigned iris_root_out(const Iris* s) {
    int root = (int)s->root + (int)s->set.transpose;
    while (root < 0) root += 12;
    while (root > 127) root -= 12;
    return (unsigned)root;
}

// From the root, the quality and the settings: the voiced notes, the bass, and what the mode plays through. The
// bass is under chords only: a single note has none.
static inline void iris_realise(Iris* s) {
    const IrisSettings* t = &s->set;
    unsigned single = s->quality == (unsigned)IRIS_Q_NOTE, root = iris_root_out(s);
    unsigned bass = t->bass_on && !single;
    unsigned most = (bass && !t->bass_separate) ? (unsigned)IRIS_NOTES_MOST - 1u : (unsigned)IRIS_NOTES_MOST;
    s->n = (iu8)iris_voice(root, iris_tones(s->quality, s->ext, most), single ? 0 : t->voicing, s->notes);
    s->bass_want = IRIS_NONE;
    if (bass && s->n) {
        int b = (int)root - 12 * (1 + (int)(t->bass_octave < (unsigned)IRIS_BASS_OCTAVES ? t->bass_octave : 0u));
        while (b >= (int)s->notes[0]) b -= 12;                  // always under the chord, so the two never share a note
        while (b < (int)IRIS_BASS_LOWEST) b += 12;
        if (b < (int)s->notes[0]) s->bass_want = (iu8)b;
    }
    unsigned mode = t->perform < (unsigned)IRIS_MODES ? t->perform : (unsigned)IRIS_BLOCK;
    unsigned octaves = mode == (unsigned)IRIS_STRUM2 || mode == (unsigned)IRIS_ARP2 ? 2u : mode == (unsigned)IRIS_HARP ? 3u : 1u;
    // A strum's notes all ring: no more than the voices. The others take every note of their octaves, and the way
    // down again fits in IRIS_SEQ after them.
    unsigned room = mode == (unsigned)IRIS_STRUM2 ? most : 3u * (unsigned)IRIS_NOTES_MOST;
    // The octaves sorted together: a chord wider than an octave has notes of one octave above notes of the next.
    iu8 all[24];
    unsigned m = 0, n = 0;
    for (unsigned o = 0; o < octaves; ++o) {
        for (unsigned i = 0; i < s->n && m < 24u; ++i) {
            unsigned note = s->notes[i] + 12u * o;
            if (note <= 127u) all[m++] = (iu8)note;
        }
    }
    iris_sort(all, m);
    for (unsigned i = 0; i < m && n < room; ++i) if (n == 0 || all[i] > s->seq[n - 1]) s->seq[n++] = all[i];
    unsigned order = mode == (unsigned)IRIS_HARP ? (unsigned)IRIS_ARP_UPDOWN
                   : (mode == (unsigned)IRIS_ARP || mode == (unsigned)IRIS_ARP2) ? (unsigned)(t->var[mode] >> 1) : (unsigned)IRIS_ARP_UP;
    if (order == (unsigned)IRIS_ARP_DOWN) {
        for (unsigned i = 0; i + i + 1u < n; ++i) { iu8 x = s->seq[i]; s->seq[i] = s->seq[n - 1u - i]; s->seq[n - 1u - i] = x; }
    } else if (order == (unsigned)IRIS_ARP_UPDOWN && n > 2u) {      // up, then down again without the two ends twice
        unsigned up = n;
        for (unsigned i = up - 2u; i >= 1u && n < (unsigned)IRIS_SEQ; --i) s->seq[n++] = s->seq[i];
    }
    s->seq_n = (iu8)n;
}

static inline unsigned iris_softer(unsigned vel, unsigned level) {
    unsigned v = level >= 3u ? vel : level == 2u ? vel - (vel >> 2) : vel >> 1;
    return v < 1u ? 1u : v;
}

static inline iu32 iris_step_us(const Iris* s) {
    unsigned mode = s->live_mode, var = s->live_var;
    if (mode == (unsigned)IRIS_HARP) return (iu32)IRIS_HARP_MS[var & 7u] * 1000u;
    if (mode == (unsigned)IRIS_PATTERN) return s->us * 24u;
    return s->us * ((var & 1u) ? 24u : 48u);
}

// An arp's or a pattern's step is a sixteenth or an eighth of the clock; the harp's is a time of its own.
static inline unsigned iris_step_pulses(const Iris* s) {
    unsigned mode = s->live_mode;
    if (mode == (unsigned)IRIS_HARP) return 0;
    if (mode == (unsigned)IRIS_PATTERN) return 24u;
    return (s->live_var & 1u) ? 24u : 48u;
}

// The next step's time, set as a step is played. The clock's steps fall on the unit's own sixteenths (or eighths):
// a step played off them, the first of a chord struck between two, is followed by the nearest one that is at least
// half a step away, so that the first note sounds at the press and the rest lie where the tape's do.
static inline void iris_step_next(Iris* s) {
    unsigned pulses = iris_step_pulses(s);
    if (pulses == 0) { s->step_due += iris_step_us(s); return; }
    unsigned past = s->pulse;
    while (past >= pulses) past -= pulses;
    unsigned wait = pulses - past;
    if (wait < (pulses >> 1)) wait += pulses;
    s->step_wait = wait;
}

static inline int iris_step_is_due(const Iris* s) {
    if (iris_step_pulses(s) == 0) return iris_due(s->now, s->step_due);
    return s->step_wait == 0;
}

// One step of an arp, a pattern or a harp.
static inline void iris_step(Iris* s, IrisActs* a) {
    unsigned mode = s->live_mode, var = s->live_var, n = s->seq_n;
    iu32 len = iris_step_us(s);
    if (n == 0) { iris_step_next(s); ++s->step; return; }
    if (mode == (unsigned)IRIS_PATTERN) {
        unsigned hit = IRIS_PATTERN_STEPS[var < (unsigned)IRIS_PATTERNS ? var : 0u][s->step & 15u];
        unsigned level = hit & 3u, part = hit & 12u;
        if (level) {
            iris_hush(s, a);
            unsigned from = part == (unsigned)IRIS_PART_UP && n > 1u ? 1u : 0u;
            unsigned to = part == (unsigned)IRIS_PART_LOW ? 1u : n;
            for (unsigned i = from; i < to; ++i) {
                iris_on(s, a, s->seq[i], iris_softer(s->vel, level));
                iris_gate(s, a, s->seq[i], s->now + len - (len >> 3));
            }
        }
    } else {
        unsigned at;
        if (mode != (unsigned)IRIS_HARP && (var >> 1) == (unsigned)IRIS_ARP_RANDOM) at = iris_pick(s, n);
        else { at = s->step; while (at >= n) at -= n; s->step = at; }
        unsigned note = s->seq[at];
        if (mode != (unsigned)IRIS_HARP) iris_hush(s, a);
        iris_on(s, a, note, s->vel);
        iris_gate(s, a, note, mode == (unsigned)IRIS_HARP ? s->now + len * 3u : s->now + len - (len >> 2));
    }
    ++s->step;
    iris_step_next(s);
}

// What is due now: waiting notes begun, gates closed, steps taken.
static inline void iris_flush(Iris* s, IrisActs* a) {
    for (unsigned i = 0; i < (unsigned)IRIS_GATES; ++i) {
        if (!s->gate[i].used || !iris_due(s->now, s->gate[i].due)) continue;
        s->gate[i].used = 0;
        iris_off(s, a, s->gate[i].note);
    }
    for (unsigned i = 0; i < (unsigned)IRIS_PEND; ++i) {
        if (!s->pend[i].used || !iris_due(s->now, s->pend[i].due)) continue;
        s->pend[i].used = 0;
        iris_on(s, a, s->pend[i].note, s->pend[i].vel);
    }
    for (unsigned guard = 0; s->stepping && iris_step_is_due(s) && guard < 4u; ++guard) iris_step(s, a);
}

// The chord struck: what sounded before ended, and the mode begun from its first note.
static inline void iris_start(Iris* s, IrisActs* a) {
    iris_silence(s, a);
    iris_realise(s);
    unsigned mode = s->set.perform < (unsigned)IRIS_MODES ? s->set.perform : (unsigned)IRIS_BLOCK;
    unsigned var = s->set.var[mode];
    s->live_mode = (iu8)mode;
    s->live_var = (iu8)var;
    s->active = 1;
    iris_bass(s, a, s->bass_want, s->vel, 1);
    if (iris_sustained(mode)) {
        for (unsigned i = 0; i < s->seq_n; ++i) {
            iu32 wait = 0;
            unsigned vel = s->vel;
            if (mode == (unsigned)IRIS_STRUM || mode == (unsigned)IRIS_STRUM2) wait = (iu32)IRIS_STRUM_MS[var & 7u] * 1000u * i;
            else if (mode == (unsigned)IRIS_SLOP) {
                wait = iris_pick(s, IRIS_SLOP_MS[var & 7u]) * 1000u;
                vel = vel - iris_pick(s, (vel >> 2) + 1u);              // up to a quarter softer
            }
            iris_later(s, s->seq[i], vel, s->now + wait);
        }
    } else {
        s->stepping = 1;
        s->step = 0;
        s->step_due = s->now;
        s->step_wait = 0;
    }
    iris_flush(s, a);
}

// The chord changed under a held key (a button, the dial, a setting): what rings is brought to the new notes
// without striking the chord again; an arp, a pattern or a harp goes on through the new notes.
static inline void iris_refresh(Iris* s, IrisActs* a) {
    unsigned mode = s->set.perform < (unsigned)IRIS_MODES ? s->set.perform : (unsigned)IRIS_BLOCK;
    if (mode != s->live_mode || s->set.var[mode] != s->live_var) { iris_start(s, a); return; }
    iris_realise(s);
    iris_bass(s, a, s->bass_want, s->vel, 0);
    if (!iris_sustained(mode)) return;
    iu32 keep[4] = { 0, 0, 0, 0 };
    for (unsigned i = 0; i < s->seq_n; ++i) keep[s->seq[i] >> 5] |= 1u << (s->seq[i] & 31u);
    for (unsigned i = 0; i < (unsigned)IRIS_PEND; ++i) {
        if (s->pend[i].used && !((keep[s->pend[i].note >> 5] >> (s->pend[i].note & 31u)) & 1u)) s->pend[i].used = 0;
    }
    for (unsigned w = 0; w < 4u; ++w) {
        iu32 gone = s->snd[w] & ~keep[w];
        for (unsigned b = 0; gone; ++b, gone >>= 1) if (gone & 1u) iris_off(s, a, (w << 5) | b);
    }
    for (unsigned i = 0; i < s->seq_n; ++i) {
        unsigned note = s->seq[i], waiting = 0;
        for (unsigned j = 0; j < (unsigned)IRIS_PEND; ++j) if (s->pend[j].used && s->pend[j].note == note) waiting = 1;
        if (!waiting && !iris_sounding(s, note)) iris_on(s, a, note, s->vel);
    }
}

static inline void iris_end(Iris* s, IrisActs* a) {
    iris_silence(s, a);
    iris_bass(s, a, IRIS_NONE, 0, 0);
    s->active = 0;
    s->latched = 0;
}

// ------------------------------------------------------------------------------------------------ the calls

static inline void iris_defaults(IrisSettings* t) {
    t->voicing = 0;
    t->perform = IRIS_BLOCK;
    for (unsigned i = 0; i < (unsigned)IRIS_MODES; ++i) t->var[i] = 0;
    t->var[IRIS_STRUM] = 2; t->var[IRIS_STRUM2] = 2; t->var[IRIS_SLOP] = 2; t->var[IRIS_HARP] = 2;
    t->var[IRIS_ARP] = 1; t->var[IRIS_ARP2] = 1;
    t->bass_on = 0; t->bass_octave = 0; t->bass_level = IRIS_BASS_LEVELS; t->bass_separate = 0;
    t->key_on = 0; t->key = 0; t->latch = 0; t->transpose = 0;
}

// Settings brought inside their bounds, so that a file from elsewhere does no harm.
static inline void iris_bound(IrisSettings* t) {
    if (t->voicing > IRIS_VOICING_MOST) t->voicing = IRIS_VOICING_MOST;
    if (t->voicing < -IRIS_VOICING_MOST) t->voicing = -IRIS_VOICING_MOST;
    if (t->perform >= (unsigned)IRIS_MODES) t->perform = IRIS_BLOCK;
    for (unsigned i = 0; i < (unsigned)IRIS_MODES; ++i) if (t->var[i] >= IRIS_VAR_COUNT[i]) t->var[i] = 0;
    t->bass_on = t->bass_on ? 1 : 0;
    if (t->bass_octave >= (unsigned)IRIS_BASS_OCTAVES) t->bass_octave = 0;
    if (t->bass_level < 1u || t->bass_level > (unsigned)IRIS_BASS_LEVELS) t->bass_level = IRIS_BASS_LEVELS;
    t->bass_separate = t->bass_separate ? 1 : 0;
    t->key_on = t->key_on ? 1 : 0;
    if (t->key >= (unsigned)IRIS_KEYS) t->key = 0;
    t->latch = t->latch ? 1 : 0;
    if (t->transpose > IRIS_TRANSPOSE_MOST) t->transpose = IRIS_TRANSPOSE_MOST;
    if (t->transpose < -IRIS_TRANSPOSE_MOST) t->transpose = -IRIS_TRANSPOSE_MOST;
}

// Everything forgotten but the settings and the clock: no key held, no chord, nothing sounding. No act: for a start
// and for a stop at which the unit itself ends the notes.
static inline void iris_reset(Iris* s) {
    s->buttons = 0; s->type_n = 0; s->held_n = 0;
    s->active = 0; s->latched = 0; s->n = 0; s->seq_n = 0; s->stepping = 0;
    s->bass_want = IRIS_NONE; s->bass_snd = IRIS_NONE;
    for (unsigned i = 0; i < (unsigned)IRIS_PEND; ++i) s->pend[i].used = 0;
    for (unsigned i = 0; i < (unsigned)IRIS_GATES; ++i) s->gate[i].used = 0;
    for (unsigned w = 0; w < 4u; ++w) s->snd[w] = 0;
    s->dirty = 0;
}

static inline void iris_init(Iris* s) {
    iris_defaults(&s->set);
    s->now = 0; s->us = 5208; s->rng = 0x1234abcdu; s->pulse = 0; s->step = 0; s->step_due = 0; s->step_wait = 0;
    s->root = 60; s->played = 60; s->vel = 100; s->quality = IRIS_Q_NOTE; s->ext = 0;
    s->live_mode = IRIS_BLOCK; s->live_var = 0;
    iris_reset(s);
}

// New settings: taken at once, and heard at the next tick.
static inline void iris_set(Iris* s, const IrisSettings* t) {
    const iu8* from = (const iu8*)t;                    // byte by byte: the pack has no memcpy to call
    iu8* to = (iu8*)&s->set;
    for (unsigned i = 0; i < sizeof(IrisSettings); ++i) to[i] = from[i];
    iris_bound(&s->set);
    s->dirty = 1;
}

// A chord button down or up. Under a held key the chord follows the buttons while a type is held (and, in key mode,
// the extensions always); with every type let go the chord stays as it is.
static inline void iris_button(Iris* s, unsigned button, int down, IrisActs* a) {
    if (button >= (unsigned)IRIS_BUTTONS) return;
    unsigned bit = 1u << button, was = s->buttons & bit;
    if (down) s->buttons = (iu8)(s->buttons | bit); else s->buttons = (iu8)(s->buttons & ~bit);
    if (button < 4u) {
        unsigned n = 0;
        for (unsigned i = 0; i < s->type_n; ++i) if (s->type_order[i] != button) s->type_order[n++] = s->type_order[i];
        if (down && n < 4u) s->type_order[n++] = (iu8)button;
        s->type_n = (iu8)n;
    }
    if ((was != 0) == (down != 0)) return;
    if (!s->active || s->held_n == 0) return;
    if (s->type_n == 0 && button < 4u) return;
    unsigned q, e, under, root = (unsigned)s->played;
    iris_resolve(s, &q, &e, &under);
    root -= under;
    if (s->type_n == 0 && s->quality != (unsigned)IRIS_Q_NOTE) { q = s->quality; root = s->root; }      // an extension alone: the chord's own kind and root stay
    if (q == (unsigned)IRIS_Q_NOTE) e = 0;
    if (q == s->quality && e == s->ext && root == s->root) return;
    s->quality = (iu8)q;
    s->ext = (iu8)e;
    s->root = (iu8)root;
    iris_refresh(s, a);
}

static inline void iris_strike(Iris* s, const IrisHeld* h, IrisActs* a) {
    unsigned q, e, down;
    s->played = h->note;
    s->vel = h->vel;
    iris_resolve(s, &q, &e, &down);
    s->root = (iu8)((unsigned)h->note - down);
    s->quality = (iu8)q;
    s->ext = (iu8)e;
    s->latched = 0;
    // An arp, a pattern or a harp that is running goes on in time through the new chord: its next step plays the new
    // notes, and what the old chord left sounding ends at its own gate. The bass is struck at once.
    unsigned mode = s->set.perform < (unsigned)IRIS_MODES ? s->set.perform : (unsigned)IRIS_BLOCK;
    if (s->active && s->stepping && mode == s->live_mode && s->set.var[mode] == s->live_var) {
        iris_realise(s);
        iris_bass(s, a, s->bass_want, s->vel, 1);
        return;
    }
    iris_start(s, a);
}

// A root key down or up. `id` names the key (not 0), so that its up finds it whatever note it has become. The newest
// key held is the chord; when it comes up, the one held before it sounds again, and with none left the chord ends,
// or rings on when latch is set.
static inline void iris_root(Iris* s, unsigned id, unsigned note, unsigned vel, int down, IrisActs* a) {
    unsigned n = 0, top = s->held_n ? s->held[s->held_n - 1u].id : 0u;
    for (unsigned i = 0; i < s->held_n; ++i) if (s->held[i].id != id) s->held[n++] = s->held[i];
    unsigned found = n != s->held_n;
    s->held_n = (iu8)n;
    if (down) {
        if (note > 127u) return;
        if (n == (unsigned)IRIS_HELD) {
            for (unsigned i = 1; i < n; ++i) s->held[i - 1u] = s->held[i];
            --n;
        }
        s->held[n].id = (iu16)id;
        s->held[n].note = (iu8)note;
        s->held[n].vel = (iu8)(vel < 1u ? 1u : vel > 127u ? 127u : vel);
        s->held_n = (iu8)(n + 1u);
        iris_strike(s, &s->held[n], a);
        return;
    }
    if (!found || id != top) return;
    if (n) { iris_strike(s, &s->held[n - 1u], a); return; }
    if (s->set.latch && s->active) { s->latched = 1; return; }
    iris_end(s, a);
}

// The bass's note ended by the instrument and not by iris (`note` above 127: whichever it is). It counts as silent
// from here, and is not struck again before the next chord or change: an instrument with no room for it a moment ago
// has none now. Its note off is sent all the same, in case the note that ended was an earlier one. 1 when the bass
// was sounding that note.
static inline int iris_bass_lost(Iris* s, IrisActs* a, unsigned note) {
    if (s->bass_snd == (iu8)IRIS_NONE || (note <= 127u && s->bass_snd != note)) return 0;
    iris_act(a, (unsigned)IRIS_ACT_BASS | s->bass_snd);
    s->bass_snd = IRIS_NONE;
    return 1;
}

// The bass voice let go, for the caller to move it to another sound: the next tick brings it back.
static inline void iris_bass_drop(Iris* s, IrisActs* a) {
    iris_bass(s, a, IRIS_NONE, 0, 0);
    s->dirty = 1;
}

// A pulse of the clock, `us` microseconds long, the `pulse`th of the unit's eighth note (0 to 47).
static inline void iris_tick_at(Iris* s, iu32 us, unsigned pulse, IrisActs* a) {
    s->us = us;
    s->now += us;
    s->pulse = (iu8)(pulse < 48u ? pulse : 0u);
    if (s->stepping && s->step_wait) --s->step_wait;
    if (s->dirty) {
        s->dirty = 0;
        if (s->active && s->latched && !s->set.latch) iris_end(s, a);
        else if (s->active) iris_refresh(s, a);
    }
    if (s->active) iris_flush(s, a);
}

// The same for a caller with no count of the unit's: the pulses are counted here.
static inline void iris_tick(Iris* s, iu32 us, IrisActs* a) {
    iris_tick_at(s, us, s->pulse >= 47u ? 0u : s->pulse + 1u, a);
}

#endif
