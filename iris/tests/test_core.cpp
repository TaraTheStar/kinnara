// Host tests of the chord engine (iris/iris_core.h). Build and run: make test
#include "../iris_core.h"

#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

static int failures = 0, checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); } } while (0)

static std::string name(unsigned root, unsigned q, unsigned ext) {
    char out[24];
    iris_name(root, q, ext, out, sizeof out);
    return out;
}

// A stand-in for the unit: keeps what sounds, and fails on what the unit would refuse.
struct Unit {
    std::set<int> main, bass;
    std::vector<std::pair<iu32, int>> log;       // (time, note) of every chord note on
    int most = 0, bass_ons = 0;
    void play(const Iris& s, IrisActs& a) {
        CHECK(a.n < (iu32)IRIS_ACTS);
        for (iu32 i = 0; i < a.n; ++i) {
            int note = a.a[i] & 127, on = a.a[i] & IRIS_ACT_ON, vel = (a.a[i] >> 7) & 127;
            std::set<int>& v = (a.a[i] & IRIS_ACT_BASS) ? bass : main;
            if (on) {
                CHECK(vel >= 1);
                CHECK(!v.count(note));          // the unit refuses a note that already sounds
                v.insert(note);
                if (a.a[i] & IRIS_ACT_BASS) ++bass_ons;
                if (!(a.a[i] & IRIS_ACT_BASS)) log.push_back({ s.now, note });
            } else {
                CHECK(v.count(note));           // and a note off for nothing
                v.erase(note);
            }
        }
        a.n = 0;
        if ((int)main.size() > most) most = (int)main.size();
    }
};

struct Rig {
    Iris s;
    Unit u;
    IrisActs a;
    Rig() { iris_init(&s); a.n = 0; }
    void set(const IrisSettings& t) { iris_set(&s, &t); tick(1); }
    void button(unsigned b, int down) { iris_button(&s, b, down, &a); u.play(s, a); }
    void root(unsigned id, unsigned note, int down, unsigned vel = 100) { iris_root(&s, id, note, vel, down, &a); u.play(s, a); }
    void tick(unsigned n, iu32 us = 5208) { for (unsigned i = 0; i < n; ++i) { iris_tick(&s, us, &a); u.play(s, a); } }
    std::set<int> pcs() const { std::set<int> p; for (int n : u.main) p.insert(n % 12); return p; }
};

static std::set<int> S(std::initializer_list<int> l) { return std::set<int>(l); }

static void test_theory() {
    CHECK(iris_tones(IRIS_Q_MAJ, 0, 6) == ((1u << 0) | (1u << 4) | (1u << 7)));
    CHECK(iris_tones(IRIS_Q_MAJ, IRIS_EXT_M7, 6) == ((1u << 0) | (1u << 4) | (1u << 7) | (1u << 11)));
    CHECK(iris_tones(IRIS_Q_NOTE, 15, 6) == 1u);                                // extensions do nothing alone
    CHECK(iris_tones(IRIS_Q_7S9, IRIS_EXT_m7, 6) == IRIS_TONES[IRIS_Q_7S9]);    // its own seventh is not stacked twice
    CHECK(iris_count(iris_tones(IRIS_Q_MAJ, 15, 6)) == 6);                      // seven tones thinned to six: the fifth goes
    CHECK(!(iris_tones(IRIS_Q_MAJ, 15, 6) & (1u << 7)));
    CHECK(iris_count(iris_tones(IRIS_Q_MAJ, 15, 5)) == 5);
    for (unsigned q = 0; q < IRIS_QUALITIES; ++q) for (unsigned e = 0; e < 16; ++e) for (unsigned m = 1; m <= 6; ++m) {
        iu32 t = iris_tones(q, e, m);
        CHECK((t & 1u) && iris_count(t) <= m);                                  // the root always stays
    }

    iu8 one[4] = { IRIS_MAJ }, two[4] = { IRIS_MAJ, IRIS_MIN }, rev[4] = { IRIS_MIN, IRIS_MAJ }, three[4] = { IRIS_DIM, IRIS_SUS, IRIS_MAJ };
    CHECK(iris_type_quality(one, 0) == IRIS_Q_NOTE);
    CHECK(iris_type_quality(one, 1) == IRIS_Q_MAJ);
    CHECK(iris_type_quality(two, 2) == IRIS_Q_7S9);
    CHECK(iris_type_quality(rev, 2) == IRIS_Q_7S9);
    CHECK(iris_type_quality(three, 3) == IRIS_Q_5);                             // of three, the first two count

    // C major: C Dm Em F G Am Bdim. A minor: Am Bdim C Dm Em F G.
    const unsigned major[7][2] = { {0, IRIS_Q_MAJ}, {2, IRIS_Q_MIN}, {4, IRIS_Q_MIN}, {5, IRIS_Q_MAJ}, {7, IRIS_Q_MAJ}, {9, IRIS_Q_MIN}, {11, IRIS_Q_DIM} };
    for (auto& d : major) CHECK(iris_key_quality(0, d[0]) == d[1]);
    const unsigned minor[7][2] = { {9, IRIS_Q_MIN}, {11, IRIS_Q_DIM}, {0, IRIS_Q_MAJ}, {2, IRIS_Q_MIN}, {4, IRIS_Q_MIN}, {5, IRIS_Q_MAJ}, {7, IRIS_Q_MAJ} };
    for (auto& d : minor) CHECK(iris_key_quality(9 * 2 + 1, d[0]) == d[1]);
    CHECK(iris_key_quality(7 * 2, 62) == IRIS_Q_MAJ);                           // D in G major, from a MIDI note

    // A note outside the key: the scale's note under it, its sus chord when the key holds all of it, else its triad.
    // C major: C# Csus (the manual's own example), Eb Dsus, F# F (Fsus has a Bb), Ab Gsus, Bb Asus.
    const unsigned out_major[5][2] = { {61, IRIS_Q_SUS}, {63, IRIS_Q_SUS}, {66, IRIS_Q_MAJ}, {68, IRIS_Q_SUS}, {70, IRIS_Q_SUS} };
    for (auto& d : out_major) { unsigned down = 9; CHECK(iris_key_chord(0, d[0], &down) == d[1]); CHECK(down == 1); }
    // A minor: Bb Asus, C# Csus, Eb Dsus, F# F, Ab Gsus.
    const unsigned out_minor[5][2] = { {70, IRIS_Q_SUS}, {61, IRIS_Q_SUS}, {63, IRIS_Q_SUS}, {66, IRIS_Q_MAJ}, {68, IRIS_Q_SUS} };
    for (auto& d : out_minor) { unsigned down = 9; CHECK(iris_key_chord(9 * 2 + 1, d[0], &down) == d[1]); CHECK(down == 1); }
    for (unsigned key = 0; key < IRIS_KEYS; ++key) for (unsigned root = 1; root < 128; ++root) {
        unsigned down = 9, q = iris_key_chord(key, root, &down);
        CHECK(down <= 1);
        iu32 t = iris_tones(q, 0, 6);                                           // every chord of the key is of the key's notes
        for (unsigned i = 0; i < 24; ++i) if ((t >> i) & 1u) {
            unsigned above = (root - down + i + 120 - (key >> 1)) % 12;
            CHECK((((key & 1u) ? (unsigned)IRIS_SCALE_MINOR : (unsigned)IRIS_SCALE_MAJOR) >> above) & 1u);
        }
    }

    iu8 v[8];
    iu32 cmaj = iris_tones(IRIS_Q_MAJ, 0, 6);
    CHECK(iris_voice(60, cmaj, 0, v) == 3 && v[0] == 60 && v[1] == 64 && v[2] == 67);
    CHECK(iris_voice(60, cmaj, 1, v) == 3 && v[0] == 64 && v[1] == 67 && v[2] == 72);      // first inversion
    CHECK(iris_voice(60, cmaj, 2, v) == 3 && v[0] == 67 && v[1] == 72 && v[2] == 76);
    CHECK(iris_voice(60, cmaj, 3, v) == 3 && v[0] == 72 && v[1] == 76 && v[2] == 79);      // a full turn: an octave up
    CHECK(iris_voice(60, cmaj, -1, v) == 3 && v[0] == 55 && v[1] == 60 && v[2] == 64);
    CHECK(iris_voice(60, cmaj, -3, v) == 3 && v[0] == 48 && v[1] == 52 && v[2] == 55);
    for (unsigned root = 0; root < 128; ++root) for (int k = -6; k <= 6; ++k) for (unsigned q = 0; q < IRIS_QUALITIES; ++q) {
        iu32 t = iris_tones(q, 15, 6);
        unsigned n = iris_voice(root, t, k, v);
        CHECK(n >= 1 && n <= 6);
        std::set<int> want, got;
        for (unsigned i = 0; i < 24; ++i) if ((t >> i) & 1u) want.insert((root + i) % 12);
        for (unsigned i = 0; i < n; ++i) { CHECK(v[i] <= 127); got.insert(v[i] % 12); if (i) CHECK(v[i] > v[i - 1]); }
        CHECK(got == want);                                                     // a voicing never changes the chord
    }

    CHECK(name(60, IRIS_Q_NOTE, 0) == "C");
    CHECK(name(60, IRIS_Q_MAJ, 0) == "C");
    CHECK(name(62, IRIS_Q_MIN, IRIS_EXT_m7) == "Dm7");
    CHECK(name(60, IRIS_Q_MAJ, IRIS_EXT_M7) == "CM7");
    CHECK(name(58, IRIS_Q_MAJ, IRIS_EXT_M7 | IRIS_EXT_9) == "BbM79");
    CHECK(name(67, IRIS_Q_MAJ, IRIS_EXT_m7) == "G7");
    CHECK(name(67, IRIS_Q_MAJ, IRIS_EXT_m7 | IRIS_EXT_9) == "G79");
    CHECK(name(67, IRIS_Q_SUS, IRIS_EXT_m7) == "Gsusm7");
    CHECK(name(60, IRIS_Q_MAJ, IRIS_EXT_6 | IRIS_EXT_9) == "C69");
    CHECK(name(60, IRIS_Q_MAJ, IRIS_EXT_9) == "C9");
    CHECK(name(59, IRIS_Q_DIM, IRIS_EXT_6) == "Bdim6");
    CHECK(name(66, IRIS_Q_DIM, IRIS_EXT_m7) == "F#dim7");
    CHECK(name(69, IRIS_Q_MIN, IRIS_EXT_M7) == "AmM7");
    CHECK(name(60, IRIS_Q_7S9, IRIS_EXT_m7) == "C7#9");
    CHECK(name(60, IRIS_Q_AUG, IRIS_EXT_m7) == "C+7");
    // The Orchid's own names (its manual, chapter 6): what is held is what is written; three extensions JAZZ, four WTF.
    CHECK(name(60, IRIS_Q_MIN, IRIS_EXT_9) == "Cm9");
    CHECK(name(60, IRIS_Q_MIN, IRIS_EXT_m7 | IRIS_EXT_6) == "Cm76");
    CHECK(name(60, IRIS_Q_SUS, 0) == "Csus");
    CHECK(name(60, IRIS_Q_SUS, IRIS_EXT_M7 | IRIS_EXT_9) == "CsusM79");
    CHECK(name(60, IRIS_Q_MIN, IRIS_EXT_M7 | IRIS_EXT_m7 | IRIS_EXT_9) == "CmJAZZ");
    CHECK(name(60, IRIS_Q_DIM, 15) == "CdimWTF");
    CHECK(name(60, IRIS_Q_5, 0) == "C5");
    for (unsigned r = 0; r < 12; ++r) for (unsigned q = 0; q < IRIS_QUALITIES; ++q) for (unsigned e = 0; e < 16; ++e)
        CHECK(name(r, q, e).size() < 23);                                       // every name fits its room
}

static void test_workflow() {
    {   // no button: the root alone. A type held: its chord.
        Rig r;
        r.root(1, 60, 1);
        CHECK(r.u.main == S({ 60 }));
        r.root(1, 60, 0);
        CHECK(r.u.main.empty());
        r.button(IRIS_MIN, 1);
        r.root(1, 62, 1);
        CHECK(r.u.main == S({ 62, 65, 69 }));
        r.button(IRIS_MIN, 0);                  // advanced: the chord stays when the button comes up
        CHECK(r.u.main == S({ 62, 65, 69 }));
        r.root(1, 62, 0);
        CHECK(r.u.main.empty());
    }
    {   // advanced: the key first, then the buttons; the type switched under the held key; extensions stacked
        Rig r;
        r.root(1, 60, 1);
        r.button(IRIS_MAJ, 1);
        CHECK(r.u.main == S({ 60, 64, 67 }));
        r.button(IRIS_M7, 1);
        CHECK(r.u.main == S({ 60, 64, 67, 71 }));
        r.button(IRIS_9, 1);
        CHECK(r.u.main == S({ 60, 64, 67, 71, 74 }));
        r.button(IRIS_9, 0); r.button(IRIS_M7, 0);
        CHECK(r.u.main == S({ 60, 64, 67 }));
        r.button(IRIS_MAJ, 0); r.button(IRIS_MIN, 1);
        CHECK(r.u.main == S({ 60, 63, 67 }));
        CHECK(name(r.s.root, r.s.quality, r.s.ext) == "Cm");
    }
    {   // secret chords
        Rig r;
        r.button(IRIS_MAJ, 1); r.button(IRIS_SUS, 1);
        r.root(1, 60, 1);
        CHECK(r.u.main == S({ 60, 64, 68 }));
        CHECK(name(r.s.root, r.s.quality, r.s.ext) == "C+");
        r.root(1, 60, 0); r.button(IRIS_MAJ, 0); r.button(IRIS_SUS, 0);
        r.button(IRIS_DIM, 1); r.button(IRIS_SUS, 1);
        r.root(1, 60, 1);
        CHECK(r.u.main == S({ 60, 67 }));
    }
    {   // an extension with no type: on a major chord, pressed before the key or under it
        Rig r;
        r.button(IRIS_m7, 1);
        r.root(1, 60, 1);
        CHECK(r.u.main == S({ 60, 64, 67, 70 }));
        CHECK(name(r.s.root, r.s.quality, r.s.ext) == "C7");
        r.root(1, 60, 0); r.button(IRIS_m7, 0);
        r.root(1, 60, 1);
        CHECK(r.u.main == S({ 60 }));                        // no button: the note alone
        r.button(IRIS_M7, 1);
        CHECK(r.u.main == S({ 60, 64, 67, 71 }));            // advanced: the extension under the held key
    }
    {   // key mode: the chord of the key; a held type overrides; extensions still apply
        Rig r; IrisSettings t = r.s.set; t.key_on = 1; t.key = 0; r.set(t);
        r.root(1, 62, 1);
        CHECK(r.u.main == S({ 62, 65, 69 }));                // D in C major: Dm
        r.button(IRIS_m7, 1);
        CHECK(r.u.main == S({ 62, 65, 69, 72 }));            // Dm7
        r.button(IRIS_m7, 0);
        r.root(1, 62, 0);
        r.button(IRIS_MAJ, 1);
        r.root(1, 62, 1);
        CHECK(r.u.main == S({ 62, 66, 69 }));                // D major, over the key
        r.root(1, 62, 0); r.button(IRIS_MAJ, 0);
        r.root(1, 71, 1);
        CHECK(r.u.main == S({ 71, 74, 77 }));                // B: diminished
        r.root(1, 71, 0);
        r.root(1, 61, 1);
        CHECK(r.u.main == S({ 60, 65, 67 }));                // C#, outside the key: Csus, as the Orchid's manual says
        CHECK(name(r.s.root, r.s.quality, r.s.ext) == "Csus");
        r.button(IRIS_MAJ, 1);
        CHECK(r.u.main == S({ 61, 65, 68 }));                // a type held wins: C# major, on the key that was played
        r.button(IRIS_MAJ, 0);
    }
    {   // two keys: the newest is the chord, and the older comes back
        Rig r;
        r.button(IRIS_MAJ, 1);
        r.root(1, 60, 1); r.root(2, 65, 1);
        CHECK(r.u.main == S({ 65, 69, 72 }));
        r.root(2, 65, 0);
        CHECK(r.u.main == S({ 60, 64, 67 }));
        r.root(1, 60, 0);
        CHECK(r.u.main.empty());
    }
    {   // latch: the chord rings on until the next, and ends when latch is switched off
        Rig r; IrisSettings t = r.s.set; t.latch = 1; r.set(t);
        r.button(IRIS_MAJ, 1);
        r.root(1, 60, 1); r.root(1, 60, 0);
        CHECK(r.u.main == S({ 60, 64, 67 }));
        r.root(1, 65, 1); r.root(1, 65, 0);
        CHECK(r.u.main == S({ 65, 69, 72 }));
        t.latch = 0; r.set(t);
        CHECK(r.u.main.empty());
    }
    {   // the dial, live under a held chord; and the bass under it
        Rig r; IrisSettings t = r.s.set;
        r.button(IRIS_MAJ, 1);
        r.root(1, 60, 1);
        size_t struck = r.u.log.size();
        t.voicing = 1; r.set(t);
        CHECK(r.u.main == S({ 64, 67, 72 }));
        CHECK(r.u.log.size() == struck + 1);                 // one note moved; the others rang on
        t.voicing = -1; r.set(t);
        CHECK(r.u.main == S({ 55, 60, 64 }));
        t.bass_on = 1; r.set(t);
        CHECK(r.u.bass == S({ 48 }));                        // under the chord's lowest
        t.bass_octave = 1; r.set(t);
        CHECK(r.u.bass == S({ 36 }));
        r.root(1, 60, 0);
        CHECK(r.u.main.empty() && r.u.bass.empty());
    }
    {   // the bass is under chords: a single note has none
        Rig r; IrisSettings t = r.s.set; t.bass_on = 1; r.set(t);
        r.root(1, 60, 1);
        CHECK(r.u.main == S({ 60 }) && r.u.bass.empty());
        r.button(IRIS_MAJ, 1);
        CHECK(r.u.main == S({ 60, 64, 67 }) && r.u.bass == S({ 48 }));
        r.root(1, 60, 0);
        CHECK(r.u.main.empty() && r.u.bass.empty());
    }
    {   // six voices: with the bass on the same sound the chord keeps five, on its own sound six
        Rig r; IrisSettings t = r.s.set; t.bass_on = 1; r.set(t);
        for (unsigned b = IRIS_MAJ; b < IRIS_BUTTONS; ++b) if (b != IRIS_SUS) r.button(b, 1);
        r.root(1, 60, 1);
        CHECK(r.u.main.size() == 5 && r.u.bass.size() == 1);
        r.root(1, 60, 0);
        t.bass_separate = 1; r.set(t);
        r.root(1, 60, 1);
        CHECK(r.u.main.size() == 6 && r.u.bass.size() == 1);
    }
}

static void test_perform() {
    const iu32 US = 5208;                                    // a pulse at 120 BPM
    {   // strum: low to high, a step apart
        Rig r; IrisSettings t = r.s.set; t.perform = IRIS_STRUM; t.var[IRIS_STRUM] = 3; r.set(t);      // 40 ms
        r.button(IRIS_MAJ, 1); r.button(IRIS_M7, 1);
        r.root(1, 60, 1);
        CHECK(r.u.main == S({ 60 }));
        r.tick(40);
        CHECK(r.u.main == S({ 60, 64, 67, 71 }));
        CHECK(r.u.log.size() == 4);
        for (size_t i = 1; i < r.u.log.size(); ++i) {
            iu32 gap = r.u.log[i].first - r.u.log[i - 1].first;
            CHECK(r.u.log[i].second > r.u.log[i - 1].second);
            CHECK(gap >= 40000 - US && gap <= 40000 + US);
        }
        r.root(1, 60, 0);
        CHECK(r.u.main.empty());
    }
    {   // a strum let go half way leaves nothing behind
        Rig r; IrisSettings t = r.s.set; t.perform = IRIS_STRUM2; t.var[IRIS_STRUM2] = 7; r.set(t);
        r.button(IRIS_MAJ, 1);
        r.root(1, 60, 1); r.tick(10); r.root(1, 60, 0); r.tick(400);
        CHECK(r.u.main.empty());
        r.root(1, 60, 1); r.tick(400);
        CHECK(r.u.main == S({ 60, 64, 67, 72, 76, 79 }));
    }
    {   // slop: every note comes, within the slop
        Rig r; IrisSettings t = r.s.set; t.perform = IRIS_SLOP; t.var[IRIS_SLOP] = 7; r.set(t);
        r.button(IRIS_MIN, 1);
        r.root(1, 57, 1); r.tick(40);
        CHECK(r.u.main == S({ 57, 60, 64 }));
        for (auto& e : r.u.log) CHECK(e.first - r.u.log[0].first <= 160000 + US);
    }
    {   // arp: one note at a time, a sixteenth apart, up through the chord
        Rig r; IrisSettings t = r.s.set; t.perform = IRIS_ARP; t.var[IRIS_ARP] = 1; r.set(t); r.tick(47);       // struck on a sixteenth
        r.button(IRIS_MAJ, 1);
        r.root(1, 60, 1);
        for (int i = 0; i < 24 * 8; ++i) { r.tick(1); CHECK(r.u.main.size() <= 1); }
        CHECK(r.u.log.size() == 9);
        const int want[9] = { 60, 64, 67, 60, 64, 67, 60, 64, 67 };
        for (size_t i = 0; i < 9 && i < r.u.log.size(); ++i) {
            CHECK(r.u.log[i].second == want[i]);
            if (i) CHECK(r.u.log[i].first - r.u.log[i - 1].first == 24 * US);
        }
        r.root(1, 60, 0); r.tick(100);
        CHECK(r.u.main.empty() && r.u.log.size() == 9);
    }
    {   // arp over two octaves, up and down in eighths: the ends once
        Rig r; IrisSettings t = r.s.set; t.perform = IRIS_ARP2; t.var[IRIS_ARP2] = IRIS_ARP_UPDOWN << 1; r.set(t); r.tick(47);
        r.button(IRIS_DIM, 1); r.button(IRIS_SUS, 1);        // C5: C G
        r.root(1, 60, 1); r.tick(48 * 7);
        const int want[8] = { 60, 67, 72, 79, 72, 67, 60, 67 };
        CHECK(r.u.log.size() == 8);
        for (size_t i = 0; i < 8 && i < r.u.log.size(); ++i) CHECK(r.u.log[i].second == want[i]);
    }
    {   // every mode and variation, played and changed about: never more than six voices, never a note left
        for (unsigned mode = 0; mode < IRIS_MODES; ++mode) for (unsigned var = 0; var < IRIS_VAR_COUNT[mode]; ++var) {
            Rig r; IrisSettings t = r.s.set;
            t.perform = (iu8)mode; t.var[mode] = (iu8)var; t.bass_on = 1; r.set(t);
            unsigned x = 12345 + mode * 31 + var;
            for (int step = 0; step < 300; ++step) {
                x = x * 1103515245u + 12345u;
                unsigned what = (x >> 16) % 10, arg = (x >> 8) & 255;
                if (what < 3) r.root(1 + (arg & 3), 36 + arg % 60, 1, 1 + arg % 127);
                else if (what < 5) r.root(1 + (arg & 3), 0, 0);
                else if (what < 8) r.button(arg & 7, (arg >> 3) & 1);
                else if (what == 8) { t.voicing = (signed char)((int)(arg % 13) - 6); t.key_on = (arg >> 4) & 1; t.key = (iu8)(arg % 24); r.set(t); }
                else { t.bass_on = arg & 1; t.bass_octave = (iu8)(arg % 3); t.bass_level = (iu8)(1 + arg % 8); t.transpose = (signed char)((int)(arg % 25) - 12); r.set(t); }
                r.tick(1 + (x >> 24) % 40, 2000 + (x >> 12) % 9000);
                CHECK(r.u.main.size() <= 6 && r.u.bass.size() <= 1);
                if (!r.u.bass.empty()) CHECK(!r.u.main.count(*r.u.bass.begin()));      // on one sound the two never share a note
            }
            for (unsigned id = 1; id <= 4; ++id) r.root(id, 0, 0);
            r.tick(2000);
            if (!(r.u.main.empty() && r.u.bass.empty())) std::printf("  left sounding in mode %u var %u\n", mode, var);
            CHECK(r.u.main.empty() && r.u.bass.empty());
        }
    }
    {   // pattern 1: the chord on every quarter, each hit let go before the next
        Rig r; IrisSettings t = r.s.set; t.perform = IRIS_PATTERN; t.var[IRIS_PATTERN] = 0; r.set(t); r.tick(47);
        r.button(IRIS_MAJ, 1);
        r.root(1, 60, 1); r.tick(96 * 2 - 1);
        CHECK(r.u.log.size() == 6);
        CHECK(r.u.main.empty());
        r.root(1, 60, 0);
    }
    {   // a chord struck again on the root it rings on strikes the bass again too
        Rig r; IrisSettings t = r.s.set; t.latch = 1; t.bass_on = 1; r.set(t);
        r.button(IRIS_MAJ, 1);
        r.root(1, 60, 1); r.root(1, 60, 0);
        CHECK(r.u.bass == S({ 48 }) && r.u.bass_ons == 1);
        r.root(1, 60, 1);
        CHECK(r.u.bass == S({ 48 }) && r.u.bass_ons == 2);
        t.voicing = 1; r.set(t);                              // the dial under a held chord leaves the bass ringing
        CHECK(r.u.bass == S({ 48 }) && r.u.bass_ons == 2);
    }
    {   // a bass note the instrument ended is silent until the next chord, and owes no second note off
        Rig r; IrisSettings t = r.s.set; t.perform = IRIS_ARP; t.bass_on = 1; t.bass_separate = 1; r.set(t);
        r.button(IRIS_MAJ, 1);
        r.root(1, 60, 1); r.tick(30);
        CHECK(r.s.bass_snd == 48 && r.u.bass_ons == 1);
        IrisActs a; a.n = 0;
        CHECK(!iris_bass_lost(&r.s, &a, 50) && a.n == 0);     // another note's record: nothing
        CHECK(iris_bass_lost(&r.s, &a, 48) && a.n == 1);
        r.u.play(r.s, a);
        CHECK(r.s.bass_snd == IRIS_NONE && r.u.bass.empty());
        r.tick(200);                                          // the arp goes on, and the bass stays away
        CHECK(r.u.bass.empty() && r.u.bass_ons == 1);
        CHECK(!iris_bass_lost(&r.s, &a, 255) && a.n == 0);
        r.root(2, 62, 1);                                     // the next chord brings it back
        CHECK(r.u.bass == S({ 50 }) && r.u.bass_ons == 2);
        r.root(2, 62, 0); r.root(1, 60, 0);
        CHECK(r.u.bass.empty());
    }
    {   // a chord wider than an octave over two octaves: every note of both, low to high
        Rig r; IrisSettings t = r.s.set; t.perform = IRIS_ARP2; t.var[IRIS_ARP2] = 1; r.set(t);
        r.button(IRIS_MAJ, 1); r.button(IRIS_9, 1);
        r.root(1, 60, 1);
        const iu8 want[8] = { 60, 64, 67, 72, 74, 76, 79, 86 };
        CHECK(r.s.seq_n == 8);
        for (unsigned i = 0; i < 8; ++i) CHECK(r.s.seq[i] == want[i]);
        r.root(1, 60, 0);
    }
    {   // harp on six notes: three whole octaves up and the way down, inside the list
        Rig r; IrisSettings t = r.s.set; t.perform = IRIS_HARP; r.set(t);
        r.button(IRIS_MIN, 1); r.button(IRIS_6, 1); r.button(IRIS_m7, 1); r.button(IRIS_9, 1);
        r.root(1, 48, 1);
        CHECK(r.s.n == 6 && r.s.seq_n <= IRIS_SEQ);
        unsigned top = 0;
        for (unsigned i = 0; i < r.s.seq_n; ++i) if (r.s.seq[i] > r.s.seq[top]) top = i;
        CHECK(r.s.seq[top] == r.s.notes[5] + 24);             // the highest note two octaves over the chord's own
        for (unsigned i = 1; i <= top; ++i) CHECK(r.s.seq[i] > r.s.seq[i - 1]);
        for (unsigned i = top + 1; i < r.s.seq_n; ++i) CHECK(r.s.seq[i] < r.s.seq[i - 1]);
        r.root(1, 48, 0);
    }
    {   // harp: up over three octaves and down again
        Rig r; IrisSettings t = r.s.set; t.perform = IRIS_HARP; t.var[IRIS_HARP] = 0; r.set(t);
        r.button(IRIS_MAJ, 1);
        r.root(1, 60, 1); r.tick(200);
        CHECK(r.u.log.size() > 16);
        CHECK(r.u.log[8].second == 96 - 12 + 7);              // the ninth note is the top: G three octaves up
        CHECK(r.u.log[9].second < r.u.log[8].second);
        CHECK(r.u.most <= 4);
        r.root(1, 60, 0); r.tick(100);
        CHECK(r.u.main.empty());
    }
    {   // a stop with notes on: reset forgets them without an act (the unit ends them itself)
        Rig r;
        r.button(IRIS_MAJ, 1); r.root(1, 60, 1);
        iris_reset(&r.s);
        r.u.main.clear();
        r.root(1, 60, 0);
        r.root(2, 62, 1);
        CHECK(r.u.main == S({ 62 }));
    }
}

// An arp and a pattern in time: the first note at the press, the rest on the clock's sixteenths, and on through a
// chord that replaces one still sounding.
static void test_time() {
    const iu32 US = 5208;
    for (unsigned var = 0; var < 2; ++var) for (unsigned at = 0; at < 48; ++at) {      // struck anywhere in the eighth note
        unsigned pulses = var ? 24 : 48;
        Rig r; IrisSettings t = r.s.set; t.perform = IRIS_ARP; t.var[IRIS_ARP] = (iu8)var; r.set(t);
        while (r.s.pulse != at) r.tick(1);
        iu32 struck = r.s.now;
        r.button(IRIS_MAJ, 1); r.root(1, 60, 1);
        CHECK(r.u.log.size() == 1 && r.u.log[0].first == struck);                      // the first note at once
        r.tick(pulses * 6);
        CHECK(r.u.log.size() >= 5);
        for (size_t i = 1; i < r.u.log.size(); ++i) {
            iu32 gap = (r.u.log[i].first - r.u.log[i - 1].first) / US;
            CHECK((r.u.log[i].first / US) % pulses == 0);                              // the rest on the clock's steps
            if (i == 1) CHECK(gap >= pulses / 2 && gap < pulses + pulses / 2);         // the nearest one half a step away or more
            else CHECK(gap == pulses);
        }
        CHECK(r.u.most == 1);
    }
    {   // pattern 2, eighths: struck late, its hits fall on the sixteenths all the same
        Rig r; IrisSettings t = r.s.set; t.perform = IRIS_PATTERN; t.var[IRIS_PATTERN] = 1; r.set(t);
        while (r.s.pulse != 31) r.tick(1);
        r.button(IRIS_MAJ, 1); r.root(1, 60, 1); r.tick(96 * 2);
        std::set<iu32> times;
        for (auto& e : r.u.log) times.insert(e.first / US);
        CHECK(times.size() >= 4);                                                      // a hit an eighth
        for (iu32 when : times) if (when != *times.begin()) CHECK(when % 24 == 0);
        CHECK(r.u.most <= 3);
    }
    {   // an arp goes on through a new chord: no note at the key, the next step the new chord's, the bass at once
        Rig r; IrisSettings t = r.s.set; t.perform = IRIS_ARP; t.var[IRIS_ARP] = 1; t.bass_on = 1; t.bass_separate = 1; r.set(t); r.tick(47);
        r.button(IRIS_MAJ, 1); r.root(1, 60, 1); r.tick(30);                           // C and E played
        CHECK(r.u.log.size() == 2);
        std::set<int> bass = r.u.bass;
        r.root(2, 65, 1);                                                              // F, with C still held
        CHECK(r.u.log.size() == 2);
        CHECK(r.u.bass != bass && r.u.bass.size() == 1 && *r.u.bass.begin() % 12 == 5);
        r.tick(18);
        CHECK(r.u.log.size() == 3);
        CHECK(r.u.log[2].first - r.u.log[0].first == 48 * US);                         // in time
        CHECK(r.u.log[2].second == r.s.seq[2] && r.u.log[2].second % 12 == 0);         // the third step, of F: its C
        r.tick(24);
        CHECK(r.u.log.size() == 4 && r.u.log[3].second % 12 == 5);
        r.root(2, 65, 0);                                                              // F let go: C again, still in time
        CHECK(r.u.log.size() == 4);
        r.tick(24);
        CHECK(r.u.log.size() == 5 && r.u.log[4].second == 64);
        CHECK(r.u.log[4].first - r.u.log[0].first == 96 * US);
        r.root(1, 60, 0); r.tick(100);
        CHECK(r.u.main.empty() && r.u.bass.empty());
    }
    {   // a pattern keeps its bar through chord changes, held or ringing under hold
        Rig r; IrisSettings t = r.s.set; t.perform = IRIS_PATTERN; t.var[IRIS_PATTERN] = 0; t.latch = 1; r.set(t); r.tick(47);
        r.button(IRIS_MAJ, 1);
        iu32 first = r.s.now;
        r.root(1, 60, 1); r.tick(96 + 10);                                             // quarters: two hits of C
        CHECK(r.u.log.size() == 6);
        r.root(2, 65, 1); r.tick(40);                                                  // F mid-bar: nothing until the next quarter
        CHECK(r.u.log.size() == 6);
        r.tick(96 - 50 + 1);
        CHECK(r.u.log.size() == 9);
        for (size_t i = 6; i < 9; ++i) {
            CHECK(r.u.log[i].first - first == 192 * US);
            CHECK(S({ 5, 9, 0 }).count(r.u.log[i].second % 12));
        }
        r.root(2, 65, 0); r.root(1, 60, 0);                                            // both up: C rings on under hold
        r.tick(20);
        r.root(3, 67, 1);                                                              // G over the ringing chord
        CHECK(r.u.log.size() == 9);
        r.tick(96);
        CHECK(r.u.log.size() == 12);
        for (size_t i = 9; i < 12; ++i) {
            CHECK(r.u.log[i].first - first == 288 * US);
            CHECK(S({ 7, 11, 2 }).count(r.u.log[i].second % 12));
        }
        CHECK(r.u.most <= 3);
    }
    {   // after a silence the chord starts its pattern again, at the press
        Rig r; IrisSettings t = r.s.set; t.perform = IRIS_PATTERN; t.var[IRIS_PATTERN] = 0; r.set(t); r.tick(47);
        r.button(IRIS_MAJ, 1);
        r.root(1, 60, 1); r.tick(96 + 10); r.root(1, 60, 0); r.tick(7);
        size_t before = r.u.log.size();
        iu32 struck = r.s.now;
        r.root(2, 65, 1);
        CHECK(r.u.log.size() == before + 3 && r.u.log.back().first == struck);
        CHECK(r.s.step == 1);
    }
    {   // the unit's count set back (the tape started): the steps find its sixteenths again, none closer than half a step
        Rig r; IrisSettings t = r.s.set; t.perform = IRIS_ARP; t.var[IRIS_ARP] = 1; r.set(t); r.tick(47);
        r.button(IRIS_MAJ, 1); r.root(1, 60, 1);
        unsigned pulse = r.s.pulse, last = 0, n = 0;
        std::vector<unsigned> gaps, on_pulse;
        for (unsigned i = 1; i <= 24 * 12; ++i) {
            pulse = i == 60 ? 7 : pulse >= 47 ? 0 : pulse + 1;                         // the jump, between two steps
            size_t had = r.u.log.size();
            iris_tick_at(&r.s, US, pulse, &r.a); r.u.play(r.s, r.a);
            if (r.u.log.size() != had) { gaps.push_back(i - last); on_pulse.push_back(pulse); last = i; ++n; }
        }
        CHECK(n >= 10);
        for (unsigned g : gaps) CHECK(g >= 12 && g < 36);
        for (size_t i = 3; i < on_pulse.size(); ++i) CHECK(on_pulse[i] % 24 == 0);
        CHECK(gaps.back() == 24);
    }
    {   // the harp keeps its own time: its steps are milliseconds, whatever the clock
        Rig r; IrisSettings t = r.s.set; t.perform = IRIS_HARP; t.var[IRIS_HARP] = 0; r.set(t);
        while (r.s.pulse != 17) r.tick(1);
        r.button(IRIS_MAJ, 1); r.root(1, 60, 1); r.tick(100);
        CHECK(r.u.log.size() > 8);
        iu32 step = (iu32)IRIS_HARP_MS[0] * 1000u;
        for (size_t i = 1; i < r.u.log.size(); ++i) {                                  // to the tick, and with no drift
            iu32 want = r.u.log[0].first + step * (iu32)i, got = r.u.log[i].first;
            CHECK(got >= want && got < want + US);
        }
    }
}

// Transposition and the bass's level.
static void test_transpose_and_level() {
    {   // everything that sounds moves, at once and without a new strike; the name is the sounding chord's
        Rig r; IrisSettings t = r.s.set; t.bass_on = 1; t.bass_separate = 1; r.set(t);
        r.button(IRIS_MAJ, 1); r.root(1, 60, 1);
        CHECK(r.u.main == S({ 60, 64, 67 }) && r.u.bass == S({ 48 }));
        t.transpose = 3; r.set(t);
        CHECK(r.u.main == S({ 63, 67, 70 }) && r.u.bass == S({ 51 }));
        CHECK(name(iris_root_out(&r.s), r.s.quality, r.s.ext) == "Eb");
        t.transpose = -12; r.set(t);
        CHECK(r.u.main == S({ 48, 52, 55 }) && r.u.bass == S({ 36 }));
        r.root(2, 62, 1);                                    // the next key too
        CHECK(r.u.main == S({ 50, 54, 57 }));
        t.transpose = 0; r.set(t);
        CHECK(r.u.main == S({ 62, 66, 69 }));
        r.root(2, 62, 0); r.root(1, 60, 0);
        CHECK(r.u.main.empty() && r.u.bass.empty());
    }
    {   // the key mode reads the key as played: in C major D is Dm, and transposed up two it sounds Em
        Rig r; IrisSettings t = r.s.set; t.key_on = 1; t.key = 0; t.transpose = 2; r.set(t);
        r.root(1, 62, 1);
        CHECK(r.pcs() == S({ 4, 7, 11 }));
        CHECK(name(iris_root_out(&r.s), r.s.quality, r.s.ext) == "Em");
    }
    {   // at the ends of the keyboard the root comes back by octaves: never a note that is not there
        for (int tr = -12; tr <= 12; ++tr) for (unsigned note = 0; note < 128; note += 127) {
            Rig r; IrisSettings t = r.s.set; t.transpose = (signed char)tr; r.set(t);
            r.button(IRIS_MAJ, 1); r.root(1, note, 1);
            CHECK(!r.u.main.empty());
            CHECK(iris_root_out(&r.s) % 12 == (note + 24 + (unsigned)(tr + 24)) % 12);
            r.root(1, note, 0);
            CHECK(r.u.main.empty());
        }
    }
    {   // the bass's level: its velocity in eighths of the chord's, never none
        for (unsigned level = 1; level <= IRIS_BASS_LEVELS; ++level) for (unsigned vel : { 1u, 64u, 127u }) {
            Iris s; IrisActs a; a.n = 0;
            iris_init(&s);
            IrisSettings t = s.set; t.bass_on = 1; t.bass_separate = 1; t.bass_level = (iu8)level;
            iris_set(&s, &t); iris_tick(&s, 5208, &a); a.n = 0;
            iris_button(&s, IRIS_MAJ, 1, &a); iris_root(&s, 1, 60, vel, 1, &a);
            unsigned got = 0, chord = 0;
            for (iu32 i = 0; i < a.n; ++i) if (a.a[i] & IRIS_ACT_ON) {
                if (a.a[i] & IRIS_ACT_BASS) got = (a.a[i] >> 7) & 127; else chord = (a.a[i] >> 7) & 127;
            }
            unsigned want = vel * level / 8;
            CHECK(chord == vel);
            CHECK(got == (want < 1 ? 1 : want));
        }
        IrisSettings t; iris_defaults(&t);
        CHECK(t.bass_level == IRIS_BASS_LEVELS && t.transpose == 0);
        t.bass_level = 0; t.transpose = 40; iris_bound(&t);
        CHECK(t.bass_level == IRIS_BASS_LEVELS && t.transpose == IRIS_TRANSPOSE_MOST);
    }
}

int main() {
    test_theory();
    test_workflow();
    test_perform();
    test_time();
    test_transpose_and_level();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
