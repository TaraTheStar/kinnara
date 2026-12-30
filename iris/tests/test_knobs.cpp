// Host tests of the pack's own logic (iris/iris.cpp): the knobs, the setting keys, the bass's asking, the quick key
// select and the settings' file. The pack itself is compiled, with stand-ins for the base's calls, and fed keys,
// knobs and frames as the unit feeds them. Build and run: make test-pack OPEN_FIELD=<a checkout of open-field>
#include "../iris.cpp"

#include <cstdio>
#include <cstring>
#include <vector>

static int failures = 0, checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); } } while (0)

// ---------------------------------------------------------------- the base's calls, stood in for

static std::vector<unsigned> ons;                         // every note on the pack asked for
static unsigned char disk[FILE_BYTES];
static int on_disk = 0, writes = 0;

extern "C" const Op1fCard op1f_card_iris = {};
extern "C" unsigned op1f_mask(void) { return 0; }
extern "C" void op1f_unmask(unsigned) {}
extern "C" int op1f_note_on(const Op1fCard*, unsigned note, unsigned, unsigned) { ons.push_back(note); return 1; }
extern "C" int op1f_note_off(const Op1fCard*, unsigned, unsigned) { return 1; }
extern "C" int op1f_page_stand_in(const Op1fCard*, unsigned, void*) { return 1; }
extern "C" int op1f_read(const Op1fCard*, unsigned, const char*, void* to, unsigned room) {
    if (!on_disk || room < (unsigned)FILE_BYTES) return -1;
    std::memcpy(to, disk, FILE_BYTES);
    return FILE_BYTES;
}
extern "C" int op1f_write(const Op1fCard*, unsigned, const char*, const void* from, unsigned n) {
    if (n == (unsigned)FILE_BYTES) { std::memcpy(disk, from, n); on_disk = 1; }
    ++writes;
    return (int)n;
}
extern "C" void op1f_log(int, const char*, int, const char*, ...) {}
extern "C" void op1f_paint_box(void*, int, int, int, int, unsigned) {}
extern "C" void op1f_paint_line(void*, int, int, int, int, int, unsigned) {}
extern "C" int op1f_paint_text(void*, int, int, const char*, unsigned, int) { return 0; }

// The extra sounds: not there until a test says so, as on a base without them the pack never joins.
static int extras_there = 0, extra_refuses = 0;
static Op1fExtraState extra_state;
static std::vector<Op1fExtraLost> losses;
static std::vector<int> extra_ons, extra_offs;
extern "C" const char op1f_extra_1 = 0;
extern "C" int op1f_extra_join(const Op1fCard*) { return extras_there; }
extern "C" int op1f_extra_note_on(const Op1fCard*, unsigned, unsigned note, unsigned) {
    if (extra_refuses) return 0;
    extra_ons.push_back((int)note);
    return 1;
}
extern "C" int op1f_extra_note_off(const Op1fCard*, unsigned, unsigned note) { extra_offs.push_back((int)note); return 1; }
extern "C" int op1f_extra_stop(const Op1fCard*) { return 1; }
extern "C" const volatile Op1fExtraState* op1f_extra_state(void) { return &extra_state; }
extern "C" int op1f_extra_lost(const Op1fCard*, Op1fExtraLost* out) {
    if (losses.empty()) return 0;
    *out = losses.front();
    losses.erase(losses.begin());
    return 1;
}

// ---------------------------------------------------------------- the unit, stood in for

enum { K_BLUE = 0, K_OCHRE, K_GREY, K_ORANGE };
enum { KEY_MIN = 2, KEY_BASS = 8, KEY_DOWN = 9, KEY_HOLD = 10, KEY_UP = 11, RIGHT = 12 };   // the keyboard's keys, F the first

static unsigned ms = 0;

// The unit switched off and on: everything forgotten but the file (and that too with `wipe`).
static void restart(int wipe = 1) {
    std::memset((void*)&state, 0, sizeof state);
    std::memset((void*)&iris, 0, sizeof iris);
    for (u32 i = 0; i < (u32)(KNOBS * BANKS); ++i) turned[i] = 0;
    for (u32 i = 0; i < (u32)(KNOBS * 2); ++i) clicked[i] = 0;
    for (u32 i = 0; i < (u32)KNOBS; ++i) knob_held[i] = 0;
    for (u32 i = 0; i < 4u; ++i) acted[i] = 0;
    ready = 0; route_want = 0; route_now = 0; joined = 0; refused = 0; bass_refused = 0; bass_unplayed = 0;
    extras_there = 0; extra_refuses = 0; losses.clear(); extra_ons.clear(); extra_offs.clear();
    std::memset(&extra_state, 0, sizeof extra_state);
    extra_state.live = 15;
    picked = 0; pick_keys = 0; shown_how = 0; beat = 0;
    ons.clear();
    writes = 0;
    if (wipe) on_disk = 0;
    ms = 0;
}

static void frames(int n = 1, int on_page = 1) {
    for (int i = 0; i < n; ++i) {
        Op1fFrame f;
        std::memset(&f, 0, sizeof f);
        f.bytes = 40; f.frame = ms >> 4; f.ms = ms; f.page = on_page ? &op1f_card_iris : 0;
        iris_frame(&f);
        ms += 16;
    }
}
static void fresh() { restart(); frames(); }

static int key(int index, int down) {
    Op1fKey e;
    std::memset(&e, 0, sizeof e);
    e.bytes = 32; e.what = down ? OP1F_DOWN : OP1F_UP; e.key = index; e.note = (unsigned)(53 + index); e.velocity = down ? 100 : 0;
    return iris_key(&e);
}
static void tap(int index) { key(index, 1); key(index, 0); }
static void turn(unsigned knob, int steps, unsigned shift = 0) {
    Op1fInput e;
    std::memset(&e, 0, sizeof e);
    e.bytes = 40; e.what = OP1F_TURN; e.key = knob; e.turn = steps * 1024; e.shift = shift; e.mine = 1;
    iris_input(&e);
}
static void click(unsigned knob, unsigned shift = 0) {
    Op1fInput e;
    std::memset(&e, 0, sizeof e);
    e.bytes = 40; e.what = OP1F_DOWN; e.key = 54 + knob; e.shift = shift; e.mine = 1;
    iris_input(&e);
}
static void hold(unsigned knob, int down) {               // a knob pressed down, or let go (the unit makes the click after)
    Op1fInput e;
    std::memset(&e, 0, sizeof e);
    e.bytes = 40; e.what = down ? OP1F_DOWN : OP1F_UP; e.key = PRESS_FIRST + knob; e.mine = 1;
    iris_input(&e);
}
static void orange(int down) { hold(K_ORANGE, down); }

static const IrisSettings& set() { return state.set; }

// ---------------------------------------------------------------- blue: the voicing

static void test_blue() {
    fresh();
    turn(K_BLUE, 2); frames();
    CHECK(set().voicing == 2);
    turn(K_BLUE, -5); frames();
    CHECK(set().voicing == -3);
    turn(K_BLUE, 40); frames();
    CHECK(set().voicing == IRIS_VOICING_MOST);
    turn(K_BLUE, -40); frames();
    CHECK(set().voicing == -IRIS_VOICING_MOST);
    click(K_BLUE); frames();
    CHECK(set().voicing == 0);

    tap(KEY_UP); tap(KEY_UP); tap(KEY_DOWN); frames();    // the two voicing keys: a step each, counted on the down only
    CHECK(set().voicing == 1);
    CHECK(ons.empty());                                   // and they play nothing
    turn(K_BLUE, 3); click(K_BLUE); frames();             // a turn and a press in one frame: the press wins
    CHECK(set().voicing == 0);
    turn(K_BLUE, 1, 1); frames();                         // shift + blue is nothing yet
    CHECK(set().voicing == 0);
}

// ---------------------------------------------------------------- ochre: the performance mode

static void test_ochre() {
    fresh();
    CHECK(set().perform == IRIS_BLOCK);
    click(K_OCHRE); frames();                             // from block a press goes to the mode last used: arp at first
    CHECK(set().perform == IRIS_ARP);
    click(K_OCHRE); frames();
    CHECK(set().perform == IRIS_BLOCK);
    turn(K_OCHRE, 2); frames();
    CHECK(set().perform == IRIS_STRUM2);
    click(K_OCHRE); frames();
    CHECK(set().perform == IRIS_BLOCK);
    click(K_OCHRE); frames();
    CHECK(set().perform == IRIS_STRUM2);
    turn(K_OCHRE, -9); frames();                          // turned down to block: the mode last used is kept
    CHECK(set().perform == IRIS_BLOCK);
    click(K_OCHRE); frames();
    CHECK(set().perform == IRIS_STRUM2);
    turn(K_OCHRE, 99); frames();
    CHECK(set().perform == IRIS_MODES - 1);
}

static void test_ochre_variation() {
    fresh();
    turn(K_OCHRE, 1, 1); frames();                        // block has one variation: nothing to turn
    CHECK(set().var[IRIS_BLOCK] == 0);
    turn(K_OCHRE, IRIS_PATTERN); frames();
    CHECK(set().perform == IRIS_PATTERN);
    u8 arp = set().var[IRIS_ARP];
    turn(K_OCHRE, 3, 1); frames();
    CHECK(set().var[IRIS_PATTERN] == 3);
    CHECK(set().var[IRIS_ARP] == arp);                    // each mode keeps its own
    turn(K_OCHRE, 99, 1); frames();
    CHECK(set().var[IRIS_PATTERN] == IRIS_PATTERNS - 1);
    turn(K_OCHRE, -99, 1); frames();
    CHECK(set().var[IRIS_PATTERN] == 0);
    turn(K_OCHRE, -1); turn(K_OCHRE, 2, 1); frames();     // the mode and a variation in one frame: the variation is dropped
    CHECK(set().perform == IRIS_ARP2);
    CHECK(set().var[IRIS_PATTERN] == 0);
    CHECK(set().var[IRIS_ARP2] == 1);
    for (u32 m = 0; m < (u32)IRIS_MODES; ++m) {           // no mode's variation leaves its bounds
        fresh();
        turn(K_OCHRE, (int)m); frames();
        turn(K_OCHRE, 99, 1); frames();
        CHECK(set().var[m] == IRIS_VAR_COUNT[m] - 1);
    }
}

// ---------------------------------------------------------------- grey: the bass

// The bass's sound chosen by hand, so that nothing is asked.
static void fresh_asked() { fresh(); turn(K_GREY, 1, 1); frames(); turn(K_GREY, -1, 1); frames(); }

static void test_grey() {
    fresh_asked();
    CHECK(state.bass_asked == 1 && state.bass_sound == 0 && !set().bass_on);
    click(K_GREY); frames();
    CHECK(set().bass_on && !state.asking);
    click(K_GREY); frames();
    CHECK(!set().bass_on);
    turn(K_GREY, 2); frames();                            // a turn while off: on, and nothing else
    CHECK(set().bass_on && set().bass_octave == 0);
    turn(K_GREY, -1); frames();                           // turned down, the bass goes down
    CHECK(set().bass_octave == 1);
    turn(K_GREY, -9); frames();
    CHECK(set().bass_octave == IRIS_BASS_OCTAVES - 1);
    turn(K_GREY, 9); frames();
    CHECK(set().bass_octave == 0);
    tap(KEY_BASS); frames();                              // the bass's key is the press
    CHECK(!set().bass_on);
    tap(KEY_BASS); frames();
    CHECK(set().bass_on);
    click(K_GREY); tap(KEY_BASS); frames();               // both in one frame: on and off again
    CHECK(set().bass_on);
    turn(K_GREY, 3, 1); frames();                         // shift: the sound it plays on
    CHECK(state.bass_sound == 3 && set().bass_octave == 0);
    turn(K_GREY, 99, 1); frames();
    CHECK(state.bass_sound == SOUNDS - 1);
    turn(K_GREY, -99, 1); frames();
    CHECK(state.bass_sound == 0);
}

static void test_grey_asking() {
    fresh();
    click(K_GREY); frames();                              // the first time on: the page asks
    CHECK(set().bass_on && state.asking && !state.bass_asked);
    turn(K_GREY, 2); frames();                            // a turn picks the sound, with shift or without
    CHECK(state.bass_sound == 2 && set().bass_octave == 0);
    turn(K_GREY, 1, 1); frames();
    CHECK(state.bass_sound == 3);
    turn(K_GREY, 99); frames();
    CHECK(state.bass_sound == SOUNDS - 1);
    click(K_GREY); frames();                              // a press keeps it, the bass still on
    CHECK(!state.asking && state.bass_asked && set().bass_on && state.bass_sound == SOUNDS - 1);
    click(K_GREY); frames(); click(K_GREY); frames();     // off and on: not asked again
    CHECK(set().bass_on && !state.asking);

    fresh();
    tap(KEY_BASS); frames();                              // the bass's key asks as the press does
    CHECK(set().bass_on && state.asking);
    tap(KEY_BASS); frames();                              // and ends the asking with the bass off, nothing chosen
    CHECK(!set().bass_on && !state.asking && !state.bass_asked);
    turn(K_GREY, 1); frames();                            // on by a turn: asked again
    CHECK(set().bass_on && state.asking && set().bass_octave == 0);

    fresh();
    turn(K_GREY, 2, 1); frames();                         // the sound picked by hand first: nothing left to ask
    CHECK(state.bass_asked && state.bass_sound == 2);
    click(K_GREY); frames();
    CHECK(set().bass_on && !state.asking);

    fresh();
    click(K_GREY); frames();
    turn(K_BLUE, 1); click(K_OCHRE); turn(K_ORANGE, 1); frames();        // the other knobs work while the page asks
    CHECK(state.asking && set().voicing == 1 && set().perform == IRIS_ARP && set().key_on);
}

// The bass on a sound of its own, cut by the unit: the engine is told, the page says so, the next chord brings it back.
static void tick(int n = 1) {
    Op1fTick t;
    std::memset(&t, 0, sizeof t);
    t.bytes = 32; t.us = 5208;
    for (int i = 0; i < n; ++i) iris_tick(&t);
}
static void test_grey_cut() {
    enum { KEY_MAJ = 4, C = RIGHT + 7 };
    restart(); extras_there = 1; frames();
    turn(K_GREY, 2, 1); frames(); click(K_GREY); frames(); tick();      // the bass on, on synth sound 2
    CHECK(joined && route_now == 2 && set().bass_on);
    key(KEY_MAJ, 1); key(C, 1); tick(4);
    unsigned bass = iris.bass_snd;
    CHECK(bass < 128 && extra_ons.size() == 1 && extra_ons[0] == (int)bass && state.cut == 0);

    losses.push_back({ 5, (unsigned char)bass, OP1F_EXTRA_LET_GO, OP1F_EXTRA_WHY_LOAD });     // another sound's: not the bass
    frames();
    CHECK(iris.bass_snd == bass && state.cut == 0);
    losses.push_back({ 1, (unsigned char)bass, OP1F_EXTRA_LET_GO, OP1F_EXTRA_WHY_LOAD });
    frames();
    CHECK(iris.bass_snd == IRIS_NONE && state.cut == CUT_HEAVY && state.cuts == 1);
    CHECK(extra_offs.size() == 1 && extra_offs[0] == (int)bass);
    tick(300);                                            // held on: no bass struck by itself
    CHECK(extra_ons.size() == 1);
    key(C, 0); key(C, 1); tick(4);                        // the next chord: the bass again
    CHECK(iris.bass_snd == bass && extra_ons.size() == 2);

    losses.push_back({ 1, (unsigned char)bass, OP1F_EXTRA_LET_GO, OP1F_EXTRA_WHY_STOPPED });  // the owner changed the sound: no notice
    frames();
    CHECK(iris.bass_snd == IRIS_NONE && state.cuts == 1);

    key(C, 0); extra_refuses = 1; key(C, 1); frames();    // refused at the call
    CHECK(iris.bass_snd == IRIS_NONE && state.cut == CUT_NO_ROOM && state.cuts == 2);
    extra_refuses = 0;
    key(C, 0); key(C, 1); tick(4);
    losses.push_back({ 0, 0, OP1F_EXTRA_MISSED, 0 });     // records dropped: every note of the pack's is ended
    frames();
    CHECK(iris.bass_snd == IRIS_NONE && state.cuts == 3);
    key(C, 0); key(KEY_MAJ, 0);
}

// ---------------------------------------------------------------- orange: the key, hold

static void test_orange() {
    fresh();
    click(K_ORANGE); frames();
    CHECK(set().key_on && set().key == 0);
    click(K_ORANGE); frames();
    CHECK(!set().key_on);
    turn(K_ORANGE, 3); frames();                             // a turn while off: on, and nothing else
    CHECK(set().key_on && set().key == 0);
    turn(K_ORANGE, 3); frames();
    CHECK(set().key == 3);
    turn(K_ORANGE, -4); frames();                            // around the twenty-four keys
    CHECK(set().key == IRIS_KEYS - 1);
    turn(K_ORANGE, 2); frames();
    CHECK(set().key == 1);
    turn(K_ORANGE, 1000); frames();                          // a wild turn is one round at most
    CHECK(set().key == 1);

    CHECK(!set().latch);
    turn(K_ORANGE, 1, 1); frames();                          // shift: hold, up on and down off
    CHECK(set().latch && set().key == 1);
    turn(K_ORANGE, 3, 1); frames();
    CHECK(set().latch);
    turn(K_ORANGE, -1, 1); frames();
    CHECK(!set().latch);
    tap(KEY_HOLD); frames();                              // hold's key
    CHECK(set().latch);
    tap(KEY_HOLD); frames();
    CHECK(!set().latch);
}

static void test_quick_key() {
    fresh();
    orange(1); frames(3);
    CHECK(key(RIGHT + 2, 1) == 1);                        // orange held and G: the key of G
    CHECK(key(RIGHT + 2, 0) == 1);
    frames();
    CHECK(set().key_on && set().key == (7u << 1));
    CHECK(ons.empty());                                   // the pick plays nothing, down or up
    orange(0); click(K_ORANGE); frames();                       // the click as orange comes up is passed over
    CHECK(set().key_on);
    frames(PICK_CLICK_FRAMES + 2);
    click(K_ORANGE); frames();                               // the next one is a press again
    CHECK(!set().key_on);

    orange(1); frames();
    key(KEY_MIN, 1); tap(RIGHT + 4); key(KEY_MIN, 0);     // min held: A minor
    frames();
    CHECK(set().key_on && set().key == ((9u << 1) | 1u));
    tap(RIGHT + 7); frames();                             // a second pick under the same hold: C
    CHECK(set().key == (0u << 1));
    frames(PICK_CLICK_FRAMES * 3);                        // orange held long: the click is still passed over
    orange(0); click(K_ORANGE); frames();
    CHECK(set().key_on);
    CHECK(ons.empty());

    orange(1); frames(); tap(RIGHT + 9); frames();           // the pick made, and the click never comes
    orange(0); frames(PICK_CLICK_FRAMES + 2);
    CHECK(set().key_on && set().key == (2u << 1));
    click(K_ORANGE); frames();                               // a press long after is a press
    CHECK(!set().key_on);

    orange(1); frames(2); orange(0); click(K_ORANGE); frames();    // orange pressed and nothing picked: a press
    CHECK(set().key_on);
    tap(RIGHT + 7); frames();                             // orange up: the key plays
    CHECK(!ons.empty());
    CHECK(set().key == (2u << 1));

    fresh();
    orange(1); key(RIGHT + 2, 1); orange(0); click(K_ORANGE);      // all of it inside one frame
    frames();
    CHECK(set().key_on && set().key == (7u << 1));
    key(RIGHT + 2, 0);                                    // the picked key's up plays nothing after orange is up
    CHECK(ons.empty());

    fresh();
    orange(1);                                               // an up that never came: orange is let go of after a while
    frames(HELD_FRAMES_MOST + 2);
    CHECK(!knob_held[K_ORANGE]);
    tap(RIGHT + 7);
    CHECK(!ons.empty());
}

// ---------------------------------------------------------------- a knob held down and turned

static void test_hold_and_turn() {
    fresh();
    hold(K_ORANGE, 1); frames(2);
    turn(K_ORANGE, 3); frames();                             // orange held and turned: the transposition
    CHECK(set().transpose == 3);
    CHECK(!set().key_on && set().key == 0);               // and not the key
    turn(K_ORANGE, -5); frames();
    CHECK(set().transpose == -2);
    hold(K_ORANGE, 0); click(K_ORANGE); frames();               // the click as orange comes up is passed over
    CHECK(!set().key_on);
    turn(K_ORANGE, 1); frames();                             // let go, a turn is the key again
    CHECK(set().key_on && set().transpose == -2);
    frames(PICK_CLICK_FRAMES + 2);
    click(K_ORANGE); frames();                               // and a press a press
    CHECK(!set().key_on);
    hold(K_ORANGE, 1); turn(K_ORANGE, 99); frames();
    CHECK(set().transpose == IRIS_TRANSPOSE_MOST);
    turn(K_ORANGE, -99); frames();
    CHECK(set().transpose == -IRIS_TRANSPOSE_MOST);
    turn(K_ORANGE, 12); frames();
    hold(K_ORANGE, 0); click(K_ORANGE); frames();
    CHECK(set().transpose == 0 && !set().key_on);

    key(KEY_MIN + 2, 1);                                  // maj held
    hold(K_ORANGE, 1); turn(K_ORANGE, 2); frames(); hold(K_ORANGE, 0); click(K_ORANGE); frames();
    tap(RIGHT + 7); frames();                             // C major, two up: D
    CHECK(ons.size() == 3);
    for (unsigned n : ons) CHECK(n % 12 == 2 || n % 12 == 6 || n % 12 == 9);
    key(KEY_MIN + 2, 0);

    fresh_asked();
    CHECK(set().bass_level == IRIS_BASS_LEVELS);
    hold(K_GREY, 1); frames();
    turn(K_GREY, -3); frames();                           // grey held and turned: the bass's level
    CHECK(set().bass_level == IRIS_BASS_LEVELS - 3);
    CHECK(!set().bass_on && set().bass_octave == 0 && state.bass_sound == 0);
    turn(K_GREY, -99); frames();
    CHECK(set().bass_level == 1);
    turn(K_GREY, 4); frames();
    CHECK(set().bass_level == 5);
    hold(K_GREY, 0); click(K_GREY); frames();             // its click passed over too: the bass is not switched on
    CHECK(!set().bass_on);
    frames(PICK_CLICK_FRAMES + 2);
    click(K_GREY); frames();
    CHECK(set().bass_on && set().bass_level == 5);
    turn(K_GREY, 99); frames();                           // let go, a turn is the octave
    CHECK(set().bass_level == 5);

    hold(K_GREY, 1); frames(2); hold(K_GREY, 0); click(K_GREY); frames();     // held and not turned: a press
    CHECK(!set().bass_on);

    fresh();
    hold(K_BLUE, 1); turn(K_BLUE, 2); frames();           // blue and ochre have no held turn: a turn is a turn
    CHECK(set().voicing == 2);
    hold(K_BLUE, 0); click(K_BLUE); frames();
    CHECK(set().voicing == 0);
    hold(K_OCHRE, 1); turn(K_OCHRE, 3); hold(K_OCHRE, 0); frames();
    CHECK(set().perform == IRIS_STRUM + 2);

    fresh();
    hold(K_GREY, 1);                                      // an up that never came
    frames(HELD_FRAMES_MOST + 2);
    turn(K_GREY, 1); frames();
    CHECK(set().bass_on && set().bass_level == IRIS_BASS_LEVELS);
}

// ---------------------------------------------------------------- what holds whatever is done

static void test_forced_and_touched() {
    fresh();
    frames(10);
    for (u32 k = 0; k < (u32)KNOBS; ++k) CHECK(!state.was_touched[k]);
    u32 at = ms;
    turn(K_OCHRE, 1, 1); frames();                        // a knob's second line is lit from its last use, shift or not
    CHECK(state.was_touched[K_OCHRE] && state.touched[K_OCHRE] == at);
    CHECK(!state.was_touched[K_BLUE] && !state.was_touched[K_GREY] && !state.was_touched[K_ORANGE]);
    at = ms;
    tap(KEY_HOLD); tap(KEY_BASS); tap(KEY_UP); frames();  // the setting keys light their knobs
    CHECK(state.touched[K_ORANGE] == at && state.touched[K_GREY] == at && state.touched[K_BLUE] == at);
}

// Events that are not the pack's, or not the knobs', change nothing and are passed on.
static void test_input_passed_on() {
    fresh();
    Op1fInput e;
    std::memset(&e, 0, sizeof e);
    e.bytes = 40; e.what = OP1F_TURN; e.key = K_BLUE; e.turn = 1024; e.mine = 0;
    CHECK(iris_input(&e) == 0);                           // another page is on the screen
    e.mine = 1; e.key = 4;
    CHECK(iris_input(&e) == 0);                           // not one of the four knobs
    e.what = OP1F_DOWN; e.key = PRESS_ORANGE;
    CHECK(iris_input(&e) == 0);                           // orange down is noted and left to the unit
    CHECK(knob_held[K_ORANGE] == 1);
    frames();
    CHECK(set().voicing == 0 && !set().key_on);
    e.what = OP1F_DOWN_SHIFT; e.key = CLICK_FIRST + K_GREY; e.shift = 0;
    CHECK(iris_input(&e) == 1);                           // a press with shift is counted apart: it switches nothing
    frames();
    CHECK(!set().bass_on);
}

// ---------------------------------------------------------------- the settings' file

static void test_file() {
    fresh();
    turn(K_BLUE, -2); turn(K_OCHRE, IRIS_PATTERN); frames();
    turn(K_OCHRE, 4, 1); click(K_GREY); frames();
    turn(K_GREY, 5); frames(); click(K_GREY); frames();   // asked, sound 5, kept
    turn(K_GREY, -2); turn(K_ORANGE, 1); tap(KEY_HOLD); frames();
    turn(K_ORANGE, 7); frames();
    hold(K_GREY, 1); turn(K_GREY, -2); frames(); hold(K_GREY, 0); click(K_GREY); frames();   // the bass's level 6
    hold(K_ORANGE, 1); turn(K_ORANGE, 4); frames(); hold(K_ORANGE, 0); click(K_ORANGE); frames();          // four up
    click(K_OCHRE); frames();                             // block: pattern is the mode last used
    CHECK(writes == 0);                                   // nothing written while the knobs are still moving
    frames(SETTLE_MS / 16 + 2);
    CHECK(writes == 1);
    frames(200);
    CHECK(writes == 1);                                   // and once only
    IrisSettings before = state.set;

    CHECK(before.transpose == 4 && before.bass_level == 6);
    restart(0); frames();                                 // off and on: all of it back, but the transposition
    before.transpose = 0;
    CHECK(same(&before, &state.set));
    CHECK(set().voicing == -2 && set().perform == IRIS_BLOCK && set().var[IRIS_PATTERN] == 4);
    CHECK(set().bass_on && set().bass_octave == 2 && set().key_on && set().key == 7 && set().latch);
    CHECK(state.bass_sound == 5 && state.bass_asked && !state.asking);
    click(K_OCHRE); frames();
    CHECK(set().perform == IRIS_PATTERN);
    frames(SETTLE_MS / 16 + 2);
    int had = writes;
    turn(K_BLUE, 1); frames(1, 1); frames(1, 0);          // the page left: written at once
    CHECK(writes == had + 1);

    turn(K_BLUE, -1); frames(SETTLE_MS / 16 + 2);         // back as it was, and written
    had = writes;
    hold(K_ORANGE, 1); turn(K_ORANGE, 1); frames(); hold(K_ORANGE, 0); click(K_ORANGE);
    frames(SETTLE_MS / 16 + 40);                          // the transposition alone is nothing to write
    CHECK(set().transpose == 1 && writes == had);
    disk[8 + 5] = 0;                                      // a file from before the level: full
    restart(0); frames();
    CHECK(set().bass_level == IRIS_BASS_LEVELS);

    fresh();
    disk[0] ^= 1; on_disk = 1;                            // not this version's file: the first settings
    restart(0); frames();
    IrisSettings first;
    iris_defaults(&first);
    CHECK(same(&first, &state.set));

    fresh();                                              // a file from elsewhere does no harm
    turn(K_BLUE, 1); frames(SETTLE_MS / 16 + 3);
    CHECK(on_disk);
    for (int i = 8; i < (int)FILE_BYTES; ++i) disk[i] = 0xff;
    restart(0); frames();
    CHECK(set().voicing >= -IRIS_VOICING_MOST && set().voicing <= IRIS_VOICING_MOST && set().perform < IRIS_MODES);
    CHECK(set().bass_octave < IRIS_BASS_OCTAVES && set().key < IRIS_KEYS && state.bass_sound < SOUNDS);
    CHECK(set().bass_level >= 1 && set().bass_level <= IRIS_BASS_LEVELS && set().transpose == 0);
    for (u32 m = 0; m < (u32)IRIS_MODES; ++m) CHECK(set().var[m] < IRIS_VAR_COUNT[m]);
    click(K_OCHRE); frames();
    CHECK(set().perform != IRIS_BLOCK && set().perform < IRIS_MODES);
}

int main() {
    test_blue();
    test_ochre();
    test_ochre_variation();
    test_grey();
    test_grey_asking();
    test_grey_cut();
    test_orange();
    test_quick_key();
    test_hold_and_turn();
    test_forced_and_touched();
    test_input_passed_on();
    test_file();
    std::printf("%s: %d checks, %d failed\n", failures ? "FAILED" : "ok", checks, failures);
    return failures ? 1 : 0;
}
