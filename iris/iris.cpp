// The pack `iris`: a chord instrument for the OP-1 Field, after the workflow of the Telepathic Instruments Orchid.
// A sequencer of its own in the synth's list (level 5 of open-field's base, module/build_r6e_card.h). It changes no
// place of the firmware and names no address of it. Written for OS 1.7.3 against open-field's base headers.
//
// What the owner meets (the manual, manual.md, says it in full):
//   the left octave of the keyboard is the chord buttons and the keys that set things while playing: the white keys
//     F G A B are dim, min, maj and sus, the black keys over them (F# G# A#) are 6, m7 and M7, and C is 9; C# is the
//     bass on and off, D# is hold, D and E are the voicing down and up;
//   the right octave (and every MIDI note) is the root: a key there plays the chord the held buttons make;
//   its page, in place of the sequencer's screen: a row of the four knobs' values, the chord's name, the left octave
//     with each key's name, and a bed of irises of which each knob owns a part.
//   the knobs, all four by one rule: a press is on or off, a turn is which, shift and a turn is how. Blue the voicing
//     (a press: back to 0). Ochre the performance mode (a press: block, or the mode last used; shift: the mode's
//     variation). Grey the bass (a turn: its octave; shift: the sound it plays on). Orange the key (shift: hold).
//   the first time the bass is switched on the page asks which sound it plays on: a turn of grey picks, a press keeps.
//   orange held down and a key of the right octave: that note is the key, minor with min held, as the Orchid's quick
//     key select; the key plays nothing then.
//   a knob held down and turned, as the Orchid's dials: orange the transposition, a semitone a step (not kept over a
//     restart, as on the Orchid); grey the bass's level. The click the unit makes as the knob comes up is passed over.
//
// The chord engine is iris_core.h, which calls nothing of the unit: each of its calls answers a list of notes to
// begin and to end, and this file plays the list.
//
// The threads. `key` comes on whatever thread brings the key (the audio thread among them), `tick` on the sequencer
// thread, `run` on the key thread or a MIDI handler's, the input function on the key thread, the frame function on
// the display thread. The engine's state is one struct, changed and read only inside op1f_mask sections, and no
// call of the base's is made inside one: each section fills the list, and the notes are played after it. The input
// function only counts turns and clicks in single words; the frame function turns them into settings, hands the
// settings to the engine inside a section, keeps the file, paints and writes the log.
//
// The bass on a sound of its own (the base's extra sounds, base 59): the names are asked for weakly, so the pack
// runs on an older base, where the bass plays on the sound the unit is on.
//
// iris.bin, in a folder the computer does not see: the word "IRIS", a version, and the settings, 32 bytes.
//
// Nothing is divided and nothing of a runtime is called.

#include "build_r6e_card.h"
#include "iris_core.h"

typedef unsigned int u32;
typedef unsigned char u8;

enum { ASK = 0, FOLDER = 0, FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36, TICK_LEVEL_5 = 32, KEY_LEVEL_5 = 32 };
enum { PLACE_OF_KEY = 53, PLACES = 128, LEFT_KEYS = 12, KEYS = 24, KNOBS = 4, CLICK_FIRST = 54, CLICK_LAST = 57, PRESS_FIRST = 61, PRESS_ORANGE = 64,
       BANKS = 3, HELD = 2,                               // the knobs' turns are counted apart: plain, with shift, held down
      
       HELD_FRAMES_MOST = 600, PICK_CLICK_FRAMES = 30 };
enum { FILE_MAGIC = 0x53495249u /* "IRIS" */, FILE_VERSION = 1, FILE_WORDS = 8, FILE_BYTES = 32, SETTLE_MS = 1000 };
enum { SOUNDS = 9, US_LEAST = 500, US_MOST = 200000, US_USUAL = 5208, SAY_FRAMES = 512, LIT_MS = 1500, CUT_MS = 4000 };
enum { CUT_HEAVY = 1, CUT_NO_ROOM = 2 };
// The page: 480 by 224.
enum { COLUMN_0 = 60, COLUMN_PITCH = 120, VALUE_Y = 6, MORE_Y = 28, RULE_Y = 50, NAME_MIDDLE = 94,
       TITLE_Y = 132, HAND_X = 14, HAND_Y = 144, HAND_H = 66, HAND_WHITE = 30, HAND_BLACK = 24, HAND_BLACK_H = 38,
       NAME_X = 119,
       SKY_X = 458, SKY_Y = 74,
       BED_X = 276, BED_PITCH = 17, BED_LEFT = 266, BED_RIGHT = 474, GROUND = 172, TOAD_Y = 203, BEE_REST_X = 467, SKY_FLOOR = 60 };

static const char LOG_FILE[] = "op1f/iris.cpp";            // the log shows "iris"
static const char SAVED[] = "iris.bin";
static const unsigned BLUE = OP1F_COLOUR(0x3c, 0x60, 0x87);
static const unsigned OCHRE = OP1F_COLOUR(0x8a, 0x65, 0x3c);
static const unsigned GREY = OP1F_COLOUR(0xa2, 0xa4, 0xa6);
static const unsigned ORANGE = OP1F_COLOUR(0xe5, 0x28, 0x17);      // the fourth knob's name; its colour on the screen is a red
static const unsigned LIGHT = OP1F_COLOUR(0xcd, 0xd0, 0xc2);
static const unsigned DARK = OP1F_COLOUR(0x37, 0x3d, 0x42);
static const unsigned MID = OP1F_COLOUR(0x74, 0x7a, 0x80);
static const unsigned SKY = OP1F_COLOUR(0x6f, 0xa3, 0xd6);
static const unsigned LEAF = OP1F_COLOUR(0x62, 0x9a, 0x5a);
static const unsigned SUN = OP1F_COLOUR(0xe8, 0xb0, 0x3c);
static const unsigned BLACK = OP1F_COLOUR(0x10, 0x12, 0x14);

// The left octave's keys, F to E, and what each one is: 0 to 7 a chord button (IRIS_DIM to IRIS_9), from 8 a key that
// sets something. Two rows, as the Orchid's buttons: the four chord types on F G A B, and over them on the black keys
// 6, m7 and M7 (m7 beside min, M7 beside maj), with 9 on C under the thumb. To their right the keys that set things:
// the bass, hold, and the voicing down and up.
enum { ROLE_VOICING_DOWN = 8, ROLE_VOICING_UP, ROLE_BASS, ROLE_LATCH, ROLES };
enum { ACT_VOICING_DOWN = 0, ACT_VOICING_UP, ACT_BASS, ACT_LATCH, ACTIONS };
static const unsigned char ROLE_OF_KEY[LEFT_KEYS] = {
    IRIS_DIM, IRIS_6, IRIS_MIN, IRIS_m7, IRIS_MAJ, IRIS_M7, IRIS_SUS,                           // F F# G G# A A# B
    IRIS_9, ROLE_BASS, ROLE_VOICING_DOWN, ROLE_LATCH, ROLE_VOICING_UP };                        // C C# D D# E
static const char* const ROLE_NAMES[ROLES] = { "dim", "min", "maj", "sus", "6", "m7", "M7", "9", "v-", "v+", "bass", "hold" };
static const char* const MODE_NAMES[IRIS_MODES] = { "block", "strum", "strum 2", "slop", "arp", "arp 2", "pattern", "harp" };
static const char* const ORDER_NAMES[4] = { "up", "down", "both", "rand" };
static const u8 WHITE_AT[12] = { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 };
static const u8 IS_BLACK[12] = { 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0 };

extern "C" const Op1fCard op1f_card_iris OP1F_NAMED("op1f_card_iris");

// The extra sounds' names again, as weak names: on a base without them each one's address is 0.
extern "C" const char op1f_extra_1 OP1F_NAMED("op1f_extra_1") __attribute__((weak));
extern "C" int op1f_extra_join(const Op1fCard* card) OP1F_NAMED("op1f_extra_join") __attribute__((weak));
extern "C" int op1f_extra_note_on(const Op1fCard* card, unsigned sound, unsigned note, unsigned velocity) OP1F_NAMED("op1f_extra_note_on") __attribute__((weak));
extern "C" int op1f_extra_note_off(const Op1fCard* card, unsigned sound, unsigned note) OP1F_NAMED("op1f_extra_note_off") __attribute__((weak));
extern "C" int op1f_extra_stop(const Op1fCard* card) OP1F_NAMED("op1f_extra_stop") __attribute__((weak));
extern "C" const volatile Op1fExtraState* op1f_extra_state(void) OP1F_NAMED("op1f_extra_state") __attribute__((weak));
extern "C" int op1f_extra_lost(const Op1fCard* card, Op1fExtraLost* out) OP1F_NAMED("op1f_extra_lost") __attribute__((weak));

// The engine: changed and read only inside op1f_mask sections.
static Iris iris;
static volatile u32 ready;                                // the frame function has set the engine up

// Single words between the threads.
static volatile u32 acted[4];                             // the key callback's totals of the four setting keys
static volatile u32 turned[KNOBS * BANKS], clicked[KNOBS * 2];   // the input function's totals: plain, with shift, and (turns) held down
static volatile u32 route_want, route_now;                // where the bass plays: 0 the sound the unit is on, 1 to 8 synth sound 1 to 8
static volatile u32 joined;                               // the extra sounds may be played
static volatile u32 refused, bass_refused;                // notes the base did not take
static volatile u32 bass_unplayed;                        // a bass note the base refused at the call: bit 8, and the note
static volatile u32 knob_held[KNOBS];                     // the knob is pressed down. Orange: a key of the right octave picks the key
static volatile u32 picked;                               // the picks' count in the high bits, the key picked (0 to 23) in the low eight
static volatile u32 pick_keys;                            // a bit a key of the keyboard whose down was a pick: its up plays nothing
static volatile u32 shown_how;
static volatile u32 beat;                                 // the tick's count of pulses, 0 to 191: two beats, for the dance

// The frame function's own.
static struct {
    u32 started, stood, refusal_said, extras_said;
    IrisSettings set, sent, saved;
    u32 bass_sound, bass_sound_saved;                     // 0 the sound the unit is on, 1 to 8 synth sound 1 to 8
    u32 seen_turn[KNOBS * BANKS], seen_click[KNOBS * 2], seen_act[4];
    u32 last_mode;                                        // the performance mode ochre's press goes back to: never block
    u32 bass_asked, bass_asked_saved, asking;             // the owner has chosen the bass's sound; the page is asking for it now
    u32 seen_pick;                                        // the quick key select: the picks taken
    u32 held_frames[KNOBS], pass_click[KNOBS];            // how long each knob is held down; the click to pass over after a hold that did something
    u32 held_turned[KNOBS];                               // the knob was turned in this hold
    u32 touched[KNOBS], was_touched[KNOBS];               // when each knob last set something, for its second line
    u32 changed_at, route_sent;
    int transpose_said;                                   // the transposition the log last told of
    u32 said_refused, said_bass_refused, countdown;
    u32 cut, cut_at, cuts, said_cuts;                     // the bass was cut (CUT_HEAVY or CUT_NO_ROOM) and when; how often, for the log
    const volatile Op1fExtraState* extras;
    int tall[12];                                         // each plot's stem as it stands, in 16ths of a pixel
    u8 open[12][6];                                       // each plot's blooms, one an octave band: 16 open, more as its note starts
    u8 top[12];                                           // the band of the plot's highest bloom, for the bud as it sinks
    u32 root_pc;                                          // the last chord's root, 0 to 11: where the toad sits
    int toad_from, toad_to, toad_hop;                     // the toad's hop: from where, to where, and how far along (16 is there)
    u32 toad_placed, bass_before;
    int puff;                                             // the toad's chest, 0 to 16
    u32 bee_note;                                         // the note that started last: the bee goes to its bloom
    u32 snd_before[4];                                    // what sounded at the last frame
    int bee_x, bee_y;                                     // where the bee is, in 16ths of a pixel
    u32 bee_placed;
    int lively;                                           // how hard the flower dances, 0 to 256
    u32 bee;                                              // where the bee is on its hover
    u32 file[FILE_WORDS];
    char text[32];
} state;

// What the page shows of the engine, copied inside a section.
struct Shown { u8 active, root, quality, ext, buttons, bass, n, notes[8]; u32 snd[4]; };

// ---------------------------------------------------------------- the notes

// A list of the engine's played. The chord's notes go to the sound the unit is on; the bass's go there too, or to
// its own sound through the base's extras.
static void play(const IrisActs* acts) {
    u32 route = route_now;
    for (u32 i = 0; i < acts->n; ++i) {
        u32 word = acts->a[i], note = word & 127u, velocity = (word >> 7) & 127u;
        if ((word & (u32)IRIS_ACT_BASS) && route != 0) {
            if (word & (u32)IRIS_ACT_ON) { if (!op1f_extra_note_on(&op1f_card_iris, route - 1u, note, velocity)) { ++bass_refused; bass_unplayed = 256u | note; } }
            else (void)op1f_extra_note_off(&op1f_card_iris, route - 1u, note);
        } else if (word & (u32)IRIS_ACT_ON) {
            if (!op1f_note_on(&op1f_card_iris, note, velocity, 0)) ++refused;
        } else {
            if (!op1f_note_off(&op1f_card_iris, note, 0)) ++refused;
        }
    }
}

// A key or a MIDI note, before the instrument plays it. The pack takes every one, so that its up comes here too. A
// key of the keyboard's left octave is a chord button, or nothing; any other key, and every MIDI note, is a root.
extern "C" int iris_key(const Op1fKey* e) OP1F_NAMED("iris_key");
extern "C" int iris_key(const Op1fKey* e) {
    if (e->bytes < (u32)KEY_LEVEL_5 || e->host != 0 || e->note > 127u || !ready) return 0;
    u32 down = e->what == (u32)OP1F_DOWN ? 1u : 0u;
    if (!down && e->what != (u32)OP1F_UP) return 0;
    if (down && (e->velocity == 0 || e->velocity > 127u)) return 0;
    int place = e->key + PLACE_OF_KEY;
    if (place < 0 || place >= (int)PLACES) return 0;
    u32 midi = e->from == (u32)OP1F_FROM_MIDI ? 1u : 0u;
    int button = -1;                                      // -1 a root
    if (!midi && e->key >= 0 && e->key < (int)LEFT_KEYS) button = ROLE_OF_KEY[e->key];
    if (!midi && e->key >= (int)LEFT_KEYS && e->key < (int)KEYS) {      // orange held: a key of the right octave picks the key
        u32 bit = 1u << (u32)e->key;
        if (down && knob_held[KNOBS - 1]) {
            u32 pc = e->note;
            while (pc >= 12u) pc -= 12u;
            u32 minor = (iris.buttons >> IRIS_MIN) & 1u;  // a byte read, no section: min held makes it a minor key
            pick_keys = pick_keys | bit;
            picked = ((picked & ~255u) + 256u) | (pc << 1) | minor;
            return 1;
        }
        if (!down && (pick_keys & bit)) { pick_keys = pick_keys & ~bit; return 1; }
    }
    if (button >= (int)ROLE_VOICING_DOWN) {               // one of the four keys that set something: counted for the frame
        u32 at = (u32)button - (u32)ROLE_VOICING_DOWN;
        if (down) acted[at] = acted[at] + 1u;
        return 1;
    }
    IrisActs acts;
    acts.n = 0;
    u32 was = op1f_mask();
    if (button >= 0) iris_button(&iris, (u32)button, (int)down, &acts);
    else iris_root(&iris, 1u + (u32)place + (midi << 7), e->note, e->velocity, (int)down, &acts);
    op1f_unmask(was);
    play(&acts);
    return 1;
}

// Each pulse of the clock, on the sequencer thread, while the unit is on the synth.
extern "C" void iris_tick(const Op1fTick* now) OP1F_NAMED("iris_tick");
extern "C" void iris_tick(const Op1fTick* now) {
    if (now->bytes < (u32)TICK_LEVEL_5 || now->host != 0 || !ready) return;
    IrisActs acts;
    u32 b = beat + 1u;
    beat = b >= 192u ? 0u : b;
    u32 us = now->us;
    if (us < (u32)US_LEAST || us > (u32)US_MOST) us = US_USUAL;
    u32 want = route_want;
    if (want != route_now) {                              // the bass moves to another sound: ended where it was first
        acts.n = 0;
        u32 was = op1f_mask();
        iris_bass_drop(&iris, &acts);
        op1f_unmask(was);
        play(&acts);
        route_now = want;
    }
    acts.n = 0;
    u32 was = op1f_mask();
    iris_tick_at(&iris, us, now->pulse, &acts);
    op1f_unmask(was);
    play(&acts);
}

// Switched on, or to stop sounding: every key and chord forgotten. At a stop the base ends the notes this pack left
// on the sound the unit is on; the bass's on another sound are ended here.
extern "C" void iris_run(unsigned host, unsigned how) OP1F_NAMED("iris_run");
extern "C" void iris_run(unsigned host, unsigned how) {
    (void)how;
    if (host != 0 || !ready) return;
    u32 was = op1f_mask();
    iris_reset(&iris);
    op1f_unmask(was);
    if (joined) (void)op1f_extra_stop(&op1f_card_iris);
}

extern "C" void iris_shown(unsigned where, unsigned how) OP1F_NAMED("iris_shown");
extern "C" void iris_shown(unsigned where, unsigned how) {
    (void)where;
    shown_how = how;
}

// ---------------------------------------------------------------- the knobs

// Offered every key and knob event: while its page is the one on the screen, the four knobs' turns and clicks are
// counted, apart with shift held; everything else goes on, so the keyboard's keys reach `key`.
extern "C" int iris_input(const Op1fInput* e) OP1F_NAMED("iris_input");
extern "C" int iris_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2 || !e->mine) return 0;
    if (e->what == (u32)OP1F_TURN && e->key < (u32)KNOBS) {
        u32 bank = e->key >= 2u && knob_held[e->key] ? (u32)HELD : e->shift ? 1u : 0u;      // grey and orange have a held turn
        u32 at = e->key + bank * (u32)KNOBS;
        turned[at] = turned[at] + (u32)(e->turn >> 10);   // 1024 a step; more than 0 up
        return 1;
    }
    if ((e->what == (u32)OP1F_DOWN || e->what == (u32)OP1F_DOWN_SHIFT) && e->key >= (u32)CLICK_FIRST && e->key <= (u32)CLICK_LAST) {
        u32 at = e->key - (u32)CLICK_FIRST + ((e->shift || e->what == (u32)OP1F_DOWN_SHIFT) ? (u32)KNOBS : 0u);
        clicked[at] = clicked[at] + 1u;
        knob_held[e->key - (u32)CLICK_FIRST] = 0;         // the click comes as the knob comes up
        return 1;
    }
    if (e->key >= (u32)PRESS_FIRST && e->key <= (u32)PRESS_ORANGE) {      // a knob down, or up: noted, and left to the unit, which makes the click
        if (e->what == (u32)OP1F_DOWN) knob_held[e->key - (u32)PRESS_FIRST] = 1;
        else if (e->what == (u32)OP1F_UP) knob_held[e->key - (u32)PRESS_FIRST] = 0;
    }
    return 0;
}

// ---------------------------------------------------------------- the frame function's work

static u32 put(char* out, u32 at, u32 room, const char* text) {
    while (*text && at + 1 < room) out[at++] = *text++;
    out[at] = 0;
    return at;
}

static u32 put_number(char* out, u32 at, u32 room, u32 n) {
    char digits[12];
    u32 k = 0;
    do {
        u32 tens = 0;
        while (n >= 10u) { n -= 10u; ++tens; }           // by subtraction: nothing is divided
        digits[k++] = (char)('0' + n);
        n = tens;
    } while (n != 0u && k < sizeof digits);
    while (k > 0 && at + 1 < room) out[at++] = digits[--k];
    out[at] = 0;
    return at;
}

static int bounded(int v, int least, int most) {
    return v < least ? least : v > most ? most : v;
}

static u32 same(const IrisSettings* a, const IrisSettings* b) {
    const u8* x = (const u8*)a;
    const u8* y = (const u8*)b;
    for (u32 i = 0; i < sizeof(IrisSettings); ++i) if (x[i] != y[i]) return 0;
    return 1;
}

static void copy(IrisSettings* to, const IrisSettings* from) {
    const u8* x = (const u8*)from;
    u8* y = (u8*)to;
    for (u32 i = 0; i < sizeof(IrisSettings); ++i) y[i] = x[i];
}

// The settings as iris.bin holds them: byte by byte, in an order of its own, so the file does not follow the struct.
static void pack_file(u8* b) {
    const IrisSettings* t = &state.set;
    for (u32 i = 0; i < (u32)(FILE_BYTES - 8); ++i) b[i] = 0;
    b[1] = (u8)(t->voicing + IRIS_VOICING_MOST); b[2] = t->perform;      // b[0] is not used
    b[3] = t->bass_on; b[4] = t->bass_octave; b[5] = (u8)(IRIS_BASS_LEVELS - t->bass_level); b[6] = t->key_on; b[7] = t->key; b[8] = t->latch;
    b[9] = (u8)state.bass_sound; b[10] = (u8)state.last_mode; b[11] = (u8)state.bass_asked;
    for (u32 i = 0; i < (u32)IRIS_MODES; ++i) b[12 + i] = t->var[i];
}

static void unpack_file(const u8* b) {
    IrisSettings* t = &state.set;
    t->voicing = (signed char)((int)b[1] - IRIS_VOICING_MOST); t->perform = b[2];
    t->bass_on = b[3]; t->bass_octave = b[4]; t->key_on = b[6]; t->key = b[7]; t->latch = b[8];
    state.bass_sound = b[9] < (u32)SOUNDS ? b[9] : 0u;
    state.bass_asked = b[11] ? 1u : 0u;
    state.last_mode = b[10] > (u32)IRIS_BLOCK && b[10] < (u32)IRIS_MODES ? b[10] : (u32)IRIS_ARP;
    for (u32 i = 0; i < (u32)IRIS_MODES; ++i) t->var[i] = b[12 + i];
    if (b[1] > 2 * IRIS_VOICING_MOST) t->voicing = 0;
    t->bass_level = b[5] < (u32)IRIS_BASS_LEVELS ? (u8)(IRIS_BASS_LEVELS - b[5]) : (u8)IRIS_BASS_LEVELS;      // kept as how far under full, so that an empty byte is full
    t->transpose = 0;                                     // not kept: as on the Orchid, none after a restart
    iris_bound(t);
}

static void load() {
    int got = op1f_read(&op1f_card_iris, FOLDER, SAVED, state.file, sizeof state.file);
    if (got < 0) {
        op1f_log(3, LOG_FILE, 2, "iris: no iris.bin read at the start (answer %d): the settings are the first ones", got);
    } else if (got != (int)FILE_BYTES || state.file[0] != (u32)FILE_MAGIC || state.file[1] != (u32)FILE_VERSION) {
        op1f_log(2, LOG_FILE, 3, "iris: iris.bin of %u bytes is not this version's settings: the settings are the first ones", (u32)got);
    } else {
        unpack_file((const u8*)&state.file[2]);
        op1f_log(3, LOG_FILE, 4, "iris: iris.bin read at the start");
    }
}

static void save() {
    state.file[0] = (u32)FILE_MAGIC;
    state.file[1] = (u32)FILE_VERSION;
    pack_file((u8*)&state.file[2]);
    copy(&state.saved, &state.set);
    state.bass_sound_saved = state.bass_sound;
    state.bass_asked_saved = state.bass_asked;
    int answer = op1f_write(&op1f_card_iris, FOLDER, SAVED, state.file, FILE_BYTES);
    if (answer != (int)FILE_BYTES) op1f_log(2, LOG_FILE, 5, "iris: iris.bin could not be written (answer %d)", answer);
    const IrisSettings* t = &state.set;
    op1f_log(3, LOG_FILE, 6, "iris: settings: perform %u, its variation %u, voicing %d, bass on %u, octave %u, level %u",
             (u32)t->perform, (u32)t->var[t->perform], (int)t->voicing, (u32)t->bass_on, (u32)t->bass_octave, (u32)t->bass_level);
    op1f_log(3, LOG_FILE, 7, "iris: settings: key on %u, key %u, latch %u, the bass's sound %u; turns so far %d %d %d %d, with shift %d %d %d %d",
             (u32)t->key_on, (u32)t->key, (u32)t->latch, state.bass_sound,
             (int)turned[0], (int)turned[1], (int)turned[2], (int)turned[3], (int)turned[4], (int)turned[5], (int)turned[6], (int)turned[7]);
}

// The knobs' turns and clicks and the setting keys since the last frame, taken into the settings. One rule for the
// four knobs: a press is on or off, a turn is which, shift and a turn is how. A turn of the bass or of the key while
// it is off switches it on and changes nothing else, so that a turn is always seen and heard.
//
// A knob held down: how long, and the click the unit makes as it comes up. After a hold that did something (`used`:
// a turn, a key picked) that click is passed over, so that it does not switch the knob's thing on or off; it is
// waited for a moment after the knob is up, and a press after that is a press again. Answers the clicks that count.
static u32 held_knob(u32 k, u32 click, u32 used) {
    if (used) state.pass_click[k] = PICK_CLICK_FRAMES;
    if (knob_held[k]) {
        if (state.pass_click[k]) state.pass_click[k] = PICK_CLICK_FRAMES;
        if (++state.held_frames[k] > (u32)HELD_FRAMES_MOST) { knob_held[k] = 0; state.held_frames[k] = 0; }      // an up that never came
    } else {
        state.held_frames[k] = 0;
    }
    if (click & 1u) {
        if (state.pass_click[k]) { state.pass_click[k] = 0; --click; }
    } else if (state.pass_click[k] && !knob_held[k]) {
        --state.pass_click[k];
    }
    if (used & 2u) state.held_turned[k] = 1;
    else if (!knob_held[k]) state.held_turned[k] = 0;
    return click;
}

static void take_knobs(u32 ms) {
    int turn[KNOBS * BANKS];
    u32 click[KNOBS * 2];
    for (u32 i = 0; i < (u32)(KNOBS * BANKS); ++i) {
        u32 t = turned[i];
        turn[i] = (int)(t - state.seen_turn[i]);
        state.seen_turn[i] = t;
    }
    for (u32 i = 0; i < (u32)(KNOBS * 2); ++i) {
        u32 c = clicked[i];
        click[i] = c - state.seen_click[i];
        state.seen_click[i] = c;
    }
    const int* held = &turn[KNOBS * HELD];                // the turns of a knob held down
    u32 act[4];
    for (u32 i = 0; i < 4u; ++i) {
        u32 a = acted[i];
        act[i] = a - state.seen_act[i];
        state.seen_act[i] = a;
    }
    IrisSettings* t = &state.set;
    u32 mode = t->perform;

    // Blue: the voicing; the two voicing keys are a step each; a press is back to 0.
    turn[0] += (int)act[ACT_VOICING_UP] - (int)act[ACT_VOICING_DOWN];
    t->voicing = (signed char)bounded((int)t->voicing + turn[0], -IRIS_VOICING_MOST, IRIS_VOICING_MOST);
    if (click[0] & 1u) t->voicing = 0;

    // Ochre: the performance mode; a press is block, or the mode last used; with shift the mode's variation.
    t->perform = (u8)bounded((int)t->perform + turn[1], 0, IRIS_MODES - 1);
    if (click[1] & 1u) t->perform = t->perform != (u32)IRIS_BLOCK ? (u8)IRIS_BLOCK : (u8)state.last_mode;
    if (t->perform != (u32)IRIS_BLOCK) state.last_mode = t->perform;
    if (turn[1] == 0 && !(click[1] & 1u)) t->var[mode] = (u8)bounded((int)t->var[mode] + turn[5], 0, (int)IRIS_VAR_COUNT[mode] - 1);

    // Grey: the bass; a press, or the bass's key, is on or off; a turn its octave; with shift the sound it plays on.
    // The first time the bass comes on the page asks which sound it plays on: until grey is pressed, a turn of grey
    // (with shift or without) picks the sound, the bass sounding on it meanwhile; the bass's key ends the asking
    // with the bass off, and it is asked again the next time. Held down and turned: the bass's level.
    t->bass_level = (u8)bounded((int)t->bass_level + held[2], 1, IRIS_BASS_LEVELS);
    click[2] = held_knob(2, click[2], held[2] != 0 ? 2u : 0u);
    if (state.asking) {
        state.bass_sound = (u32)bounded((int)state.bass_sound + turn[2] + turn[6], 0, SOUNDS - 1);
        if (click[2] & 1u) { state.asking = 0; state.bass_asked = 1; }
        if (act[ACT_BASS] & 1u) { state.asking = 0; t->bass_on = 0; }
    } else {
        u32 was_on = t->bass_on;
        if (turn[2] != 0) {
            if (!t->bass_on) t->bass_on = 1;
            else t->bass_octave = (u8)bounded((int)t->bass_octave - turn[2], 0, IRIS_BASS_OCTAVES - 1);     // turned up, the bass goes up
        }
        if ((click[2] ^ act[ACT_BASS]) & 1u) t->bass_on = t->bass_on ? 0 : 1;
        state.bass_sound = (u32)bounded((int)state.bass_sound + turn[6], 0, SOUNDS - 1);
        if (turn[6] != 0) state.bass_asked = 1;           // picked by hand: nothing left to ask
        if (t->bass_on && !was_on && !state.bass_asked) state.asking = 1;
    }

    // Orange: the key; a press is the key mode on or off; with shift hold, as on the unit's own sequencers. Held down and
    // turned: the transposition.
    t->transpose = (signed char)bounded((int)t->transpose + held[3], -IRIS_TRANSPOSE_MOST, IRIS_TRANSPOSE_MOST);
    if (turn[3] != 0) {
        if (!t->key_on) t->key_on = 1;
        else {
            int key = (int)t->key + bounded(turn[3], -IRIS_KEYS, IRIS_KEYS);
            while (key < 0) key += IRIS_KEYS;
            while (key >= IRIS_KEYS) key -= IRIS_KEYS;
            t->key = (u8)key;
        }
    }
    // Orange held and a key of the right octave: that key, and the key mode on. The click the unit makes as it comes
    // up after it is passed over, so that the pick does not switch the key mode off again.
    u32 pick = picked, was_picked = 0, was_pick = 0;
    if (pick != state.seen_pick) {
        state.seen_pick = pick;
        if ((pick & 255u) < (u32)IRIS_KEYS) { t->key = (u8)(pick & 255u); t->key_on = 1; was_picked = 1; }
        was_pick = 1;
    }
    click[3] = held_knob(3, click[3], (held[3] != 0 ? 2u : 0u) | was_pick);
    if (click[3] & 1u) t->key_on = t->key_on ? 0 : 1;
    if (act[ACT_LATCH] & 1u) t->latch = t->latch ? 0 : 1;
    if (turn[7] > 0) t->latch = 1;
    if (turn[7] < 0) t->latch = 0;

    u32 did[KNOBS] = { (u32)(turn[0] != 0) | click[0], (u32)(turn[1] != 0) | (u32)(turn[5] != 0) | click[1],
                       (u32)(turn[2] != 0) | (u32)(turn[6] != 0) | (u32)(held[2] != 0) | click[2] | act[ACT_BASS],
                       (u32)(turn[3] != 0) | (u32)(turn[7] != 0) | (u32)(held[3] != 0) | click[3] | act[ACT_LATCH] | was_picked };
    for (u32 k = 0; k < (u32)KNOBS; ++k) if (did[k]) { state.touched[k] = ms; state.was_touched[k] = 1; }
}

// Where the bass plays this frame: its own sound when one is chosen, the extras are there and the unit is not on
// that very sound; else the sound the unit is on.
static u32 bass_route() {
    if (state.bass_sound == 0 || !joined || state.extras == 0) return 0;
    if (state.extras->live == (int)state.bass_sound - 1) return 0;
    return state.bass_sound;
}

static int text_wide(const char* text, int scale) {
    u32 n = 0;
    while (text[n]) ++n;
    return n ? (6 * (int)n - 1) * scale : 0;
}

static void paint_middle(void* canvas, int middle, int y, const char* text, unsigned colour, int scale) {
    op1f_paint_text(canvas, middle - (text_wide(text, scale) >> 1), y, text, colour, scale);
}

static const char* key_text() {
    u32 at = put(state.text, 0, sizeof state.text, IRIS_NOTE_NAMES[state.set.key >> 1]);
    put(state.text, at, sizeof state.text, (state.set.key & 1u) ? " min" : " maj");
    return state.text;
}

static const char* ms_text(u32 ms) {
    u32 at = put_number(state.text, 0, sizeof state.text, ms);
    put(state.text, at, sizeof state.text, " ms");
    return state.text;
}

// What the mode's variation is, in words.
static const char* var_text() {
    const IrisSettings* t = &state.set;
    u32 mode = t->perform, var = t->var[mode];
    if (mode == (u32)IRIS_STRUM || mode == (u32)IRIS_STRUM2) return ms_text(IRIS_STRUM_MS[var & 7u]);
    if (mode == (u32)IRIS_SLOP) return ms_text(IRIS_SLOP_MS[var & 7u]);
    if (mode == (u32)IRIS_HARP) return ms_text(IRIS_HARP_MS[var & 7u]);
    if (mode == (u32)IRIS_ARP || mode == (u32)IRIS_ARP2) {
        u32 at = put(state.text, 0, sizeof state.text, ORDER_NAMES[(var >> 1) & 3u]);
        put(state.text, at, sizeof state.text, (var & 1u) ? " 1/16" : " 1/8");
        return state.text;
    }
    if (mode == (u32)IRIS_PATTERN) {
        put_number(state.text, put(state.text, 0, sizeof state.text, "no. "), sizeof state.text, var + 1u);
        return state.text;
    }
    return "";
}

// A knob's column of the top row, in the knob's colour: what the knob sets, and under it what it sets with shift.
// The lower one is grey until it matters: it takes the colour while shift is held (and the upper one goes grey), and
// for a moment after the knob, or a key that does the knob's work, has set anything.
static void paint_knob(void* canvas, u32 column, const char* value, const char* more, unsigned colour, u32 shift, u32 ms) {
    int middle = COLUMN_0 + (int)column * COLUMN_PITCH;
    u32 lit = shift || (state.was_touched[column] && ms - state.touched[column] < (u32)LIT_MS) ? 1u : 0u;
    paint_middle(canvas, middle, VALUE_Y, value, shift ? MID : colour, 2);
    paint_middle(canvas, middle, MORE_Y, more, lit ? colour : MID, 2);
}

// Where the bass plays, as the page says it: the unit's eight synth sounds are the ones on its keys 1 to 8.
static void bass_sound_text(char* to, u32 room) {
    if (state.bass_sound != 0) put_number(to, put(to, 0, room, "on sound "), room, state.bass_sound);
    else put(to, 0, room, "same sound");
}

static void paint_top(void* canvas, u32 shift, u32 ms) {
    const IrisSettings* t = &state.set;
    char value[24], more[24];
    int v = t->voicing;
    u32 at = put(value, 0, sizeof value, v > 0 ? "voice +" : v < 0 ? "voice -" : "voice ");
    put_number(value, at, sizeof value, (u32)(v < 0 ? -v : v));
    paint_knob(canvas, 0, value, "", BLUE, shift, ms);

    put(more, 0, sizeof more, var_text());
    paint_knob(canvas, 1, MODE_NAMES[t->perform], more, OCHRE, shift, ms);

    // The bass cut by the unit says so here for a while, in place of its settings: the owner can do something about
    // it (a lighter sound), and nothing else on the page tells why the bass fell silent.
    u32 cut = state.cut && t->bass_on && ms - state.cut_at < (u32)CUT_MS && !shift && !state.held_turned[2] ? state.cut : 0u;
    if (state.held_turned[2]) put_number(value, put(value, 0, sizeof value, "level "), sizeof value, t->bass_level);
    else if (cut) put(value, 0, sizeof value, "bass cut");
    else if (t->bass_on) put_number(value, put(value, 0, sizeof value, "bass -"), sizeof value, t->bass_octave + 1u);
    else put(value, 0, sizeof value, "no bass");
    if (cut) put(more, 0, sizeof more, cut == (u32)CUT_HEAVY ? "too heavy" : "no room");
    else bass_sound_text(more, sizeof more);
    if (cut) {
        int middle = COLUMN_0 + 2 * COLUMN_PITCH;
        paint_middle(canvas, middle, VALUE_Y, value, ORANGE, 2);
        paint_middle(canvas, middle, MORE_Y, more, ORANGE, 2);
    } else paint_knob(canvas, 2, value, more, LIGHT, shift, ms);

    // The key, and after it the transposition when there is one; orange held down: what the hold is setting.
    int tr = t->transpose;
    const char* sign = tr > 0 ? " +" : tr < 0 ? " -" : " ";
    if (state.held_turned[3]) at = put(value, 0, sizeof value, "transp");
    else if (knob_held[3]) { at = put(value, 0, sizeof value, "key ?"); tr = 0; }
    else at = put(value, 0, sizeof value, t->key_on ? key_text() : "no key");
    if (tr != 0 || state.held_turned[3]) put_number(value, put(value, at, sizeof value, sign), sizeof value, (u32)(tr < 0 ? -tr : tr));
    paint_knob(canvas, 3, value, t->latch ? "hold" : "free", ORANGE, shift, ms);
    op1f_paint_box(canvas, 16, RULE_Y, 448, 1, DARK);
}

// The left octave as the hand finds it: each key with what it is. A held chord button is lit, and so are the bass's
// key while the bass is on and hold's while it holds. A key that does a knob's work has the knob's colour.
static void paint_hand(void* canvas, u32 held) {
    const IrisSettings* t = &state.set;
    for (u32 pass = 0; pass < 2u; ++pass) {               // the white keys, then the black ones over them
        u32 white = 0;
        for (u32 k = 0; k < (u32)LEFT_KEYS; ++k) {
            u32 pc = k + 5u < 12u ? k + 5u : k - 7u;      // the left octave starts at F
            u32 black = IS_BLACK[pc];
            if (!black) ++white;
            if (black != pass) continue;
            u32 role = ROLE_OF_KEY[k];
            u32 lit = role < (u32)IRIS_BUTTONS ? (held >> role) & 1u
                    : role == (u32)ROLE_BASS ? t->bass_on : role == (u32)ROLE_LATCH ? t->latch : 0u;
            unsigned ink = role < 4u ? LIGHT : role < (u32)IRIS_BUTTONS ? OCHRE : role == (u32)ROLE_LATCH ? ORANGE : role == (u32)ROLE_BASS ? GREY : SKY;
            if (black) {
                int x = HAND_X + (int)white * HAND_WHITE - (HAND_BLACK >> 1);
                op1f_paint_box(canvas, x - 2, HAND_Y, HAND_BLACK + 4, HAND_BLACK_H + 2, 0);
                op1f_paint_box(canvas, x, HAND_Y, HAND_BLACK, HAND_BLACK_H, lit ? ink : BLACK);
                paint_middle(canvas, x + (HAND_BLACK >> 1), HAND_Y + 16, ROLE_NAMES[role], lit ? BLACK : ink, 1);
            } else {
                int x = HAND_X + ((int)white - 1) * HAND_WHITE;
                op1f_paint_box(canvas, x, HAND_Y, HAND_WHITE - 1, HAND_H, lit ? ink : DARK);
                paint_middle(canvas, x + (HAND_WHITE >> 1), HAND_Y + HAND_H - 14, ROLE_NAMES[role], lit ? BLACK : ink, 1);
            }
        }
    }
}

// ---------------------------------------------------------------- the scene: the chord as a bed of irises
//
// A bed of twelve plots, C to B from the left, to the right of the chord's name. A note of the chord stands on its
// plot as an iris: the stem is taller and the bloom paler the higher the note's octave, so the voicing is seen as it
// is heard. A note that sounds has its bloom open, and its name on a label under it, the root's label the pale one;
// a note of the held chord that is silent for now (an arp's, a pattern's) stands as a shut bud. Left alone a bloom
// shuts and its stem sinks. Each note's start sets the bed swaying in time with the clock.
//
// Each knob owns a part of it. Blue, the voicing: how tall and how pale the irises are. Ochre, the performance mode:
// the blooms open as the mode plays them, and the bee goes to the one that started last. Grey, the bass: the toad
// under the root's plot, dark while the bass is off, grey while it is on, and while the bass sounds its chest is
// puffed white with the bass's note on it. Orange, the key: a sun for a major key and a moon for a minor one while the
// key mode is on, and a red cane tied to every plant while hold is on.

// A sine of a round of 65,536, in 256ths: a parabola each half.
static int wave(u32 round) {
    int x = (int)(short)(round & 0xffffu);
    int a = x < 0 ? -x : x;
    return (x * (32768 - a)) >> 20;
}

// A filled oval, `rx` across and `ry` down from its middle: a row at a time, the row's half width found by stepping
// out from the last one.
static void oval(void* canvas, int cx, int cy, int rx, int ry, unsigned colour) {
    if (rx < 0 || ry < 0) return;
    int half = 0, a = rx * rx, b = ry * ry, most = a * b + ((a * b) >> 3);
    for (int dy = ry; dy >= 0; --dy) {
        while (half < rx && (half + 1) * (half + 1) * b + dy * dy * a <= most) ++half;
        op1f_paint_box(canvas, cx - half, cy - dy, 2 * half + 1, 1, colour);
        if (dy) op1f_paint_box(canvas, cx - half, cy + dy, 2 * half + 1, 1, colour);
    }
}

static void paint_sky(void* canvas) {
    const IrisSettings* t = &state.set;
    if (!t->key_on) return;
    if (t->key & 1u) {                                    // a minor key: the moon
        oval(canvas, SKY_X, SKY_Y, 9, 9, LIGHT);
        oval(canvas, SKY_X + 5, SKY_Y - 3, 8, 8, 0);
    } else {                                              // a major key: the sun
        static const signed char RAY_X[8] = { 0, 8, 11, 8, 0, -8, -11, -8 }, RAY_Y[8] = { -11, -8, 0, 8, 11, 8, 0, -8 };
        oval(canvas, SKY_X, SKY_Y, 7, 7, SUN);
        for (u32 k = 0; k < 8u; ++k) {
            op1f_paint_line(canvas, SKY_X + RAY_X[k], SKY_Y + RAY_Y[k], SKY_X + RAY_X[k] + (RAY_X[k] >> 1) - (RAY_X[k] >> 3),
                            SKY_Y + RAY_Y[k] + (RAY_Y[k] >> 1) - (RAY_Y[k] >> 3), 2, SUN);
        }
    }
}

// The six octave bands an iris is coloured and grown by: the notes under C3, then an octave each, then C7 and over.
// A band's four colours: the falls, the middle fall and the bud (darker), the standards (paler) and the middle one.
#define IRIS_PALE(c) ((c) + (((255 - (c)) * 3) >> 3))
#define IRIS_PALER(c) ((c) + (((255 - (c)) * 9) >> 4))
#define IRIS_DEEP(c) ((c) - ((c) >> 3))
#define IRIS_BAND(r, g, b) { OP1F_COLOUR(r, g, b), OP1F_COLOUR(IRIS_DEEP(r), IRIS_DEEP(g), IRIS_DEEP(b)), \
                             OP1F_COLOUR(IRIS_PALE(r), IRIS_PALE(g), IRIS_PALE(b)), OP1F_COLOUR(IRIS_PALER(r), IRIS_PALER(g), IRIS_PALER(b)) }
static const unsigned BAND[6][4] = {
    IRIS_BAND(0x34, 0x2c, 0x66), IRIS_BAND(0x4b, 0x41, 0x86), IRIS_BAND(0x8f, 0x7a, 0xe6),
    IRIS_BAND(0xe0, 0x8c, 0xc8), IRIS_BAND(0xf0, 0xd8, 0xc0), IRIS_BAND(0xff, 0xff, 0xff) };
static const u8 BAND_TALL[6] = { 16, 26, 42, 58, 74, 90 };
static const unsigned BLADE = OP1F_COLOUR(0x3a, 0x62, 0x3c);

// An iris from the side, its heart at (x, y), `open` 0 to 24 (16 is open, more is the swell of a note's start): three
// falls hanging, three standards up, a yellow beard on the middle fall. Under 2 it is a shut bud.
static void bloom(void* canvas, int x, int y, u32 band, int open) {
    const unsigned* c = BAND[band];
    if (open < 2) {
        oval(canvas, x, y + 2, 2, 5, c[1]);
        op1f_paint_box(canvas, x, y - 5, 1, 2, LEAF);
        return;
    }
    int s2 = (2 * open) >> 4, s3 = (3 * open) >> 4, s4 = (4 * open) >> 4, s5 = (5 * open) >> 4, s6 = (6 * open) >> 4;
    oval(canvas, x - s6, y + s3, s4 + 1, s5 + 1, c[0]);
    oval(canvas, x + s6, y + s3, s4 + 1, s5 + 1, c[0]);
    oval(canvas, x, y + s5, s3 + 1, s5 + 1, c[1]);
    oval(canvas, x - s3, y - s4, s2 + 1, s5, c[2]);
    oval(canvas, x + s3, y - s4, s2 + 1, s5, c[2]);
    oval(canvas, x, y - s5, s2 + 1, s6, c[3]);
    if (open > 9) op1f_paint_box(canvas, x - 1, y + 2, 2, 4, SUN);
}

// The toad, its middle at (x, y): dark while the bass is off, grey while it is on, pale while the bass sounds, its
// chest puffed (`puff` 0 to 16) with the bass's note on it.
static void toad(void* canvas, int x, int y, u32 on, int puff, const char* name, u32 blink) {
    unsigned skin = puff > 4 ? LIGHT : on ? GREY : DARK;
    oval(canvas, x, y, 13, 9, skin);
    oval(canvas, x - 7, y - 9, 4, 4, skin);
    oval(canvas, x + 7, y - 9, 4, 4, skin);
    op1f_paint_box(canvas, x - 8, y - (blink ? 9 : 10), 3, blink ? 1 : 3, BLACK);
    op1f_paint_box(canvas, x + 6, y - (blink ? 9 : 10), 3, blink ? 1 : 3, BLACK);
    op1f_paint_box(canvas, x - 5, y - 5, 11, 1, BLACK);
    op1f_paint_box(canvas, x - 16, y + 7, 7, 3, skin);
    op1f_paint_box(canvas, x + 10, y + 7, 7, 3, skin);
    if (!on) return;
    oval(canvas, x, y + 2, 8 + ((3 * puff) >> 4), 5 + ((2 * puff) >> 4), puff > 0 ? OP1F_COLOUR(0xff, 0xff, 0xff) : MID);
    if (puff > 0 && name) paint_middle(canvas, x + 1, y - 1, name, BLACK, 1);
}

static void paint_scene(void* canvas, const Shown* s, u32 frame) {
    const IrisSettings* t = &state.set;

    // What moves it. `lively` is 256 at a note's start and falls away, held up a little while anything sounds; the
    // sway goes with the clock: one lean each way over two beats, one dip a beat.
    u32 fresh = 0, any = 0, begun[4], member[4] = { 0, 0, 0, 0 };
    for (u32 w = 0; w < 4u; ++w) {
        begun[w] = s->snd[w] & ~state.snd_before[w];
        fresh |= begun[w];
        any |= s->snd[w];
        state.snd_before[w] = s->snd[w];
    }
    if (s->active) {                                      // the held chord's own notes stand, sounding or not
        for (u32 i = 0; i < s->n; ++i) if (s->notes[i] < 128u) member[s->notes[i] >> 5] |= 1u << (s->notes[i] & 31u);
        u32 pc = s->root;
        while (pc >= 12u) pc -= 12u;
        state.root_pc = pc;
    }
    if (fresh) {
        state.lively = 256;
        for (u32 note = 128u; note-- > 0u;) if ((begun[note >> 5] >> (note & 31u)) & 1u) { state.bee_note = note; break; }
    } else state.lively -= (state.lively >> 5) + (state.lively ? 1 : 0);
    if (any && state.lively < 90) state.lively = 90;
    int lively = state.lively;
    u32 round = beat * 341u;                              // 192 pulses, two beats, to one round
    int lean = (wave(round) * (2 + ((lively * 9) >> 8))) >> 8;         // a tall iris's head, across
    int dip = wave(round * 2u);
    dip = ((dip < 0 ? -dip : dip) * ((lively * 5) >> 8)) >> 8;         // and down, on the beat

    paint_sky(canvas);
    op1f_paint_box(canvas, BED_LEFT, GROUND, BED_RIGHT - BED_LEFT, 2, LEAF);

    int highest = 0, bee_tall = 0;                        // the tallest plant standing, and the one the bee goes to
    u32 bee_pc = 0;
    for (u32 pc = 0; pc < 12u; ++pc) {
        int x = BED_X + (int)pc * BED_PITCH;
        int drop = (pc & 1u) ? 7 : 0;                     // every other plot a little shorter, so neighbours do not hide each other
        u32 snd = 0, beg = 0, mem = 0, band = 0, octave = 0;
        for (u32 note = pc; note < 128u; note += 12u, ++octave) {       // a bit a band: what sounds, what starts, what is held
            band = octave <= 3u ? 0u : octave >= 8u ? 5u : octave - 3u;
            snd |= ((s->snd[note >> 5] >> (note & 31u)) & 1u) << band;
            beg |= ((begun[note >> 5] >> (note & 31u)) & 1u) << band;
            mem |= ((member[note >> 5] >> (note & 31u)) & 1u) << band;
            if (note == state.bee_note) { bee_pc = pc; bee_tall = BAND_TALL[band] - drop; }
        }
        int want = 0;
        u32 stand = 0, named = 0;
        for (band = 0; band < 6u; ++band) {
            int now = state.open[pc][band];
            if ((beg >> band) & 1u) now = 24;
            else if ((snd >> band) & 1u) now += (16 - now) >> 1;
            else now -= now > 4 ? 4 : now;
            state.open[pc][band] = (u8)now;
            if (now >= 8) named = 1;
            if (now == 0 && !(((snd | mem) >> band) & 1u)) continue;
            stand |= 1u << band;
            want = BAND_TALL[band] - drop;
            state.top[pc] = (u8)band;
        }
        int tall = state.tall[pc], goal = want << 4;      // the stem shoots up and sinks slowly
        if (tall < goal) { tall += ((goal - tall) >> 1) + 1; if (tall > goal) tall = goal; }
        else if (tall > goal) { tall -= 32; if (tall < goal) tall = goal; }
        state.tall[pc] = tall;
        int h = tall >> 4;
        if (h < 4) {                                      // a resting plot: two blades of grass
            op1f_paint_line(canvas, x, GROUND, x - 2, GROUND - 6, 1, BLADE);
            op1f_paint_line(canvas, x + 2, GROUND, x + 4, GROUND - 4, 1, BLADE);
            continue;
        }
        if (h > highest) highest = h;
        int lx = (lean * h) >> 6, ly = (dip * h) >> 7;
        int hx = x + lx, hy = GROUND - h + ly;
        int mx = x + (lx >> 3), my = (GROUND + hy) >> 1;  // the stem's middle lags its head
        u32 caned = t->latch && stand && h > 24 ? 1u : 0u;
        if (caned) op1f_paint_line(canvas, x + 4, GROUND, x + 4, hy + 10, 1, ORANGE);
        op1f_paint_line(canvas, x, GROUND, mx, my, 2, LEAF);
        op1f_paint_line(canvas, mx, my, hx, hy, 2, LEAF);
        if (caned) {                                      // tied twice, each tie from the stem to the cane
            int upper = hx - (lx >> 3) - 1;
            op1f_paint_box(canvas, upper < x + 3 ? upper : x + 3, hy + 14, upper < x + 3 ? x + 5 - upper : upper + 3 - (x + 3), 2, ORANGE);
            op1f_paint_box(canvas, mx - 1 < x + 3 ? mx - 1 : x + 3, my + 6, mx - 1 < x + 3 ? x + 6 - mx : mx - x - 1, 2, ORANGE);
        }
        op1f_paint_line(canvas, x, GROUND, x - 6, GROUND - 13, 2, LEAF);
        op1f_paint_line(canvas, x, GROUND, x + 6, GROUND - 10, 2, LEAF);
        if (!stand) bloom(canvas, hx, hy - 4, state.top[pc], 0);       // nothing left of it but the bud, sinking
        for (band = 0; band < 6u; ++band) {
            if (!((stand >> band) & 1u)) continue;
            int at = BAND_TALL[band] - drop;              // a lower bloom of the same stalk sits where its own band stands
            if (at > h) at = h;
            int open = state.open[pc][band];
            bloom(canvas, x + ((lean * at) >> 6), GROUND - at + ((dip * at) >> 7) - (open < 2 ? 4 : 8), band, open);
        }
        if (named) {                                      // a plant label on its stake: the note's name
            const char* name = IRIS_NOTE_NAMES[pc];
            int wide = text_wide(name, 1) + 4;
            u32 is_root = pc == state.root_pc ? 1u : 0u;
            op1f_paint_box(canvas, x - (wide >> 1), GROUND + 4, wide, 11, is_root ? LIGHT : DARK);
            paint_middle(canvas, x + 1, GROUND + 6, name, is_root ? BLACK : LIGHT, 1);
        }
    }

    // The toad is the bass. It sits under the root's plot and hops to a new root; while the bass sounds its chest
    // is puffed, more as the note starts, and says the note.
    u32 booms = t->bass_on && s->bass < 128u ? 1u : 0u;
    if (booms && s->bass != state.bass_before) state.puff = 16;
    else if (booms) state.puff -= state.puff > 8 ? 1 : 0;
    else state.puff -= state.puff > 2 ? 2 : state.puff;
    state.bass_before = booms ? s->bass : 255u;
    int seat = BED_X + (int)state.root_pc * BED_PITCH - 2;
    if (seat < BED_LEFT + 18) seat = BED_LEFT + 18;
    if (seat > BED_RIGHT - 19) seat = BED_RIGHT - 19;
    if (!state.toad_placed) { state.toad_placed = 1; state.toad_from = state.toad_to = seat; state.toad_hop = 16; }
    int phase = state.toad_hop;
    int toad_x = state.toad_from + (((state.toad_to - state.toad_from) * phase) >> 4);
    if (seat != state.toad_to) { state.toad_from = toad_x; state.toad_to = seat; state.toad_hop = phase = 0; }
    else if (phase < 16) state.toad_hop = ++phase;
    toad_x = state.toad_from + (((state.toad_to - state.toad_from) * phase) >> 4);
    u32 bass_pc = s->bass;
    while (bass_pc >= 12u) bass_pc -= 12u;
    toad(canvas, toad_x, TOAD_Y - ((phase * (16 - phase) * 14) >> 6), t->bass_on, state.puff,
         booms ? IRIS_NOTE_NAMES[bass_pc] : 0, (frame & 127u) < 5u ? 1u : 0u);

    // The bee flies only while something sounds. In block it hovers over the bed; in the other modes it goes to the
    // bloom of the note that started last, so its flight is the mode's. In the quiet it goes down to the ground at
    // the bed's end and sits there, its wings still.
    int bx, by;
    if (any) {
        state.bee += 500u;
        int bob = wave(frame * 3000u) >> 7;
        if (t->perform == (u32)IRIS_BLOCK) {
            bx = BED_X + 93 + ((wave(state.bee) * 16) >> 8);
            by = GROUND - highest - 32 + ((wave(state.bee * 2u) * 4) >> 8) + bob;
        } else {
            bx = BED_X + (int)bee_pc * BED_PITCH + 13;
            by = GROUND - bee_tall - 24 + bob;
        }
        if (bx > BED_RIGHT - 6) bx = BED_RIGHT - 6;
        if (by < SKY_FLOOR) by = SKY_FLOOR;
    } else {
        bx = BEE_REST_X;
        by = GROUND - 4;
    }
    if (!state.bee_placed) { state.bee_placed = 1; state.bee_x = bx << 4; state.bee_y = by << 4; }
    state.bee_x += ((bx << 4) - state.bee_x) >> 3;        // it goes where it is going over a few frames, not at once
    state.bee_y += ((by << 4) - state.bee_y) >> 3;
    bx = state.bee_x >> 4; by = state.bee_y >> 4;
    int near = (bx - BEE_REST_X) * (bx - BEE_REST_X) + (by - (GROUND - 4)) * (by - (GROUND - 4));
    u32 flying = any || near > 9 ? 1u : 0u;
    op1f_paint_box(canvas, bx - 5, by - 3, 11, 6, SUN);
    op1f_paint_box(canvas, bx - 2, by - 3, 2, 6, BLACK);
    op1f_paint_box(canvas, bx + 2, by - 3, 2, 6, BLACK);
    if (flying && (frame & 2u)) op1f_paint_box(canvas, bx - 3, by - 8, 6, 4, LIGHT);
    else op1f_paint_box(canvas, bx - 2, by - 5, 5, 2, LIGHT);
}

static void paint(void* canvas, u32 shift, u32 frame, u32 ms) {
    Shown s;
    u32 was = op1f_mask();
    s.active = iris.active; s.root = (u8)iris_root_out(&iris); s.quality = iris.quality; s.ext = iris.ext;
    s.buttons = iris.buttons; s.bass = iris.bass_snd;
    for (u32 w = 0; w < 4u; ++w) s.snd[w] = iris.snd[w];
    s.n = iris.n < 8u ? iris.n : 8u;
    for (u32 i = 0; i < 8u; ++i) s.notes[i] = iris.notes[i];
    op1f_unmask(was);
    paint_top(canvas, shift, ms);
    char name[24];
    if (state.asking) {                                   // the bass's sound asked for, where the chord's name stands
        if (state.bass_sound != 0) put_number(name, put(name, 0, sizeof name, "sound "), sizeof name, state.bass_sound);
        else put(name, 0, sizeof name, "the same sound");
        paint_middle(canvas, NAME_X, NAME_MIDDLE - 32, state.bass_sound != 0 ? "the bass plays on the synth's" : "the bass plays on", GREY, 1);
        paint_middle(canvas, NAME_X, NAME_MIDDLE - 16, name, LIGHT, 4);
        paint_middle(canvas, NAME_X, NAME_MIDDLE + 20, "turn grey to pick", GREY, 1);
        paint_middle(canvas, NAME_X, NAME_MIDDLE + 31, "press grey to keep it", GREY, 1);
    } else {
        u32 n = iris_name(s.root, s.quality, s.ext, name, sizeof name);
        int scale = n <= 6u ? 6 : n <= 7u ? 5 : n <= 9u ? 4 : n <= 12u ? 3 : 2;
        paint_middle(canvas, NAME_X, NAME_MIDDLE - ((7 * scale) >> 1), name, s.active ? LIGHT : DARK, scale);
    }
    paint_hand(canvas, s.buttons);
    paint_scene(canvas, &s, frame);
}

// The bass's notes the base did not play to their end: refused at the call, or told by the extras' records. The
// engine is told, so that the page shows no bass that is not there and no note off is owed, and the page says why
// when it was for room. A note lost because the owner went onto that sound or changed it needs no telling.
static void take_lost(u32 ms) {
    u32 notes[18], whys[18], n = 0;
    u32 call = bass_unplayed;
    if (call) { bass_unplayed = 0; notes[n] = call & 127u; whys[n++] = CUT_NO_ROOM; }
    if (joined && &op1f_extra_lost != 0) {
        Op1fExtraLost lost;
        u32 route = route_now;
        for (u32 i = 0; i < 16u && op1f_extra_lost(&op1f_card_iris, &lost); ++i) {
            if (lost.how == (u32)OP1F_EXTRA_MISSED) { notes[n] = 255u; whys[n++] = CUT_NO_ROOM; continue; }
            if (route == 0 || lost.sound != route - 1u) continue;
            notes[n] = lost.note;
            whys[n++] = lost.why == (u32)OP1F_EXTRA_WHY_LOAD ? (u32)CUT_HEAVY
                      : lost.why == (u32)OP1F_EXTRA_WHY_LIVE || lost.why == (u32)OP1F_EXTRA_WHY_STOPPED || lost.why == (u32)OP1F_EXTRA_WHY_INSTALL ? 0u
                      : (u32)CUT_NO_ROOM;
        }
    }
    for (u32 i = 0; i < n; ++i) {
        IrisActs acts;
        acts.n = 0;
        u32 was = op1f_mask();
        int gone = iris_bass_lost(&iris, &acts, notes[i]);
        op1f_unmask(was);
        play(&acts);
        if (!gone || !whys[i]) continue;
        state.cut = whys[i];
        state.cut_at = ms;
        ++state.cuts;
    }
}

// Once a frame, on the display thread.
extern "C" void iris_frame(const Op1fFrame* now) OP1F_NAMED("iris_frame");
extern "C" void iris_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    if (!state.started) {                                 // the first frame: the engine and the settings, once
        state.started = 1;
        iris_init(&iris);
        iris_defaults(&state.set);
        state.last_mode = IRIS_ARP;
        load();
        copy(&state.saved, &state.set);
        state.bass_sound_saved = state.bass_sound;
        state.bass_asked_saved = state.bass_asked;
        iris_set(&iris, &state.set);
        copy(&state.sent, &state.set);
        for (u32 i = 0; i < (u32)(KNOBS * BANKS); ++i) state.seen_turn[i] = turned[i];
        for (u32 i = 0; i < (u32)(KNOBS * 2); ++i) state.seen_click[i] = clicked[i];
        ready = 1;
        op1f_log(3, LOG_FILE, 1, "iris: ready, a sequencer of the synth's");
    }
    if (!state.stood) {
        if (op1f_page_stand_in(&op1f_card_iris, ASK, 0)) state.stood = 1;
        else if (!state.refusal_said) {
            state.refusal_said = 1;
            op1f_log(2, LOG_FILE, 10, "iris: the base did not take its page");
        }
    }
    if (!joined) {                                        // the extra sounds, where the base has them
        if (&op1f_extra_1 == 0 || &op1f_extra_join == 0 || &op1f_extra_note_on == 0 || &op1f_extra_note_off == 0
            || &op1f_extra_stop == 0 || &op1f_extra_state == 0) {
            if (!state.extras_said) {
                state.extras_said = 1;
                op1f_log(3, LOG_FILE, 11, "iris: this base has no extra sounds: the bass plays on the sound the unit is on");
            }
        } else {
            if (state.extras == 0) state.extras = op1f_extra_state();
            if (op1f_extra_join(&op1f_card_iris) == 1) joined = 1;
        }
    }
    take_lost(now->ms);
    take_knobs(now->ms);
    u32 route = bass_route();
    state.set.bass_separate = route != 0 ? 1 : 0;
    if (!same(&state.set, &state.sent) || route != state.route_sent) {
        u32 was = op1f_mask();
        iris_set(&iris, &state.set);
        op1f_unmask(was);
        route_want = route;
        state.route_sent = route;
        copy(&state.sent, &state.set);
        state.changed_at = now->ms;
    }
    u32 on_page = now->page == &op1f_card_iris ? 1u : 0u;
    state.saved.bass_separate = state.set.bass_separate;  // not settings of the file: they never count as a change
    state.saved.transpose = state.set.transpose;
    if ((!same(&state.set, &state.saved) || state.bass_sound != state.bass_sound_saved || state.bass_asked != state.bass_asked_saved) && !now->disk
        && (now->ms - state.changed_at >= (u32)SETTLE_MS || !on_page)) save();
    if ((int)state.set.transpose != state.transpose_said && now->ms - state.changed_at >= 300u) {      // settled: what sounds now, for the log
        state.transpose_said = state.set.transpose;
        u32 was = op1f_mask();
        u32 active = iris.active, root = iris.root, out = iris_root_out(&iris), n = iris.n, bass = iris.bass_snd;
        u32 n0 = iris.notes[0], n1 = iris.notes[1], n2 = iris.notes[2];
        op1f_unmask(was);
        op1f_log(3, LOG_FILE, 9, "iris: transpose %d: chord on %u, root %u sounds as %u, %u note(s) from %u %u %u, bass %u (255 none)",
                 state.transpose_said, active, root, out, n, n0, n1, n2, bass);
    }
    if (on_page && now->canvas != 0) paint(now->canvas, now->shift, now->frame, now->ms);
    if (state.countdown) { --state.countdown; return; }
    u32 r = refused, b = bass_refused;
    if (r != state.said_refused || b != state.said_bass_refused) {
        op1f_log(2, LOG_FILE, 8, "iris: %u note call(s) refused on the sound the unit is on and %u bass note(s) on its own sound, since the last such line",
                 r - state.said_refused, b - state.said_bass_refused);
        state.said_refused = r;
        state.said_bass_refused = b;
        state.countdown = SAY_FRAMES;
    }
    if (state.cuts != state.said_cuts) {
        op1f_log(2, LOG_FILE, 12, "iris: the bass was cut %u time(s) by the unit, the last for %s, since the last such line",
                 state.cuts - state.said_cuts, state.cut == (u32)CUT_HEAVY ? "the load of the sounds" : "want of room");
        state.said_cuts = state.cuts;
        state.countdown = SAY_FRAMES;
    }
}
