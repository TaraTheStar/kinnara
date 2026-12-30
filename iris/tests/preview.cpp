// A picture of the chord pack's page, on the host: iris/iris.cpp itself, with stand-ins for the base's calls, painted
// into 480 by 224 and written as .ppm files (the Makefile turns them into .png). For the eye only: the font is read
// out of open-field's own source at build time (build/font.inc), so the letters are the unit's.
//   make preview OPEN_FIELD=<a checkout of open-field>
#include "../iris.cpp"

#include <cstdio>
#include <cstring>
#include <string>

enum { WIDE = 480, TALL = 224, GLYPHS = 95, GLYPH_TALL = 7 };
static unsigned short picture[WIDE * TALL];
static const unsigned char FONT[GLYPHS][GLYPH_TALL] = {
#include "font.inc"
};

extern "C" const Op1fCard op1f_card_iris = {};
extern "C" unsigned op1f_mask(void) { return 0; }
extern "C" void op1f_unmask(unsigned) {}
extern "C" int op1f_note_on(const Op1fCard*, unsigned, unsigned, unsigned) { return 1; }
extern "C" int op1f_note_off(const Op1fCard*, unsigned, unsigned) { return 1; }
extern "C" int op1f_page_stand_in(const Op1fCard*, unsigned, void*) { return 1; }
extern "C" int op1f_read(const Op1fCard*, unsigned, const char*, void*, unsigned) { return -1; }
extern "C" int op1f_write(const Op1fCard*, unsigned, const char*, const void*, unsigned n) { return (int)n; }
extern "C" void op1f_log(int, const char*, int, const char*, ...) {}
extern "C" void op1f_paint_box(void*, int x, int y, int w, int h, unsigned colour);
extern "C" void op1f_paint_line(void* canvas, int x0, int y0, int x1, int y1, int width, unsigned colour) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y1 - y0 : y0 - y1, n = dx > dy ? dx : dy;
    for (int i = 0; i <= n; ++i) {
        int x = n ? x0 + (x1 - x0) * i / n : x0, y = n ? y0 + (y1 - y0) * i / n : y0;
        op1f_paint_box(canvas, x - (width >> 1), y - (width >> 1), width, width, colour);
    }
}
extern "C" void op1f_paint_box(void*, int x, int y, int w, int h, unsigned colour) {
    for (int r = y; r < y + h; ++r) for (int c = x; c < x + w; ++c)
        if (r >= 0 && r < TALL && c >= 0 && c < WIDE) picture[r * WIDE + c] = (unsigned short)colour;
}
extern "C" int op1f_paint_text(void* canvas, int x, int y, const char* text, unsigned colour, int scale) {
    int n = 0;
    for (; text[n]; ++n) {
        unsigned code = (unsigned char)text[n];
        if (code < 0x20 || code > 0x7e) code = '?';
        for (int r = 0; r < 7; ++r) for (int b = 0; b < 5; ++b)
            if (FONT[code - 0x20][r] & (0x10u >> b)) op1f_paint_box(canvas, x + (n * 6 + b) * scale, y + r * scale, scale, scale, colour);
    }
    return n ? (6 * n - 1) * scale : 0;
}

static unsigned ms = 0, shift_held = 0;
static void frames(int n) {
    for (int i = 0; i < n; ++i) {
        for (int k = 0; k < WIDE * TALL; ++k) picture[k] = 0;
        Op1fFrame f;
        std::memset(&f, 0, sizeof f);
        f.bytes = 40; f.frame = ms >> 4; f.ms = ms; f.shift = shift_held; f.page = &op1f_card_iris; f.canvas = picture;
        iris_frame(&f);
        ms += 16;
    }
}
static void key(int index, int down) {
    Op1fKey e;
    std::memset(&e, 0, sizeof e);
    e.bytes = 32; e.what = down ? OP1F_DOWN : OP1F_UP; e.key = index; e.note = (unsigned)(53 + index); e.velocity = down ? 100 : 0;
    iris_key(&e);
}
static void turn(unsigned knob, int steps, unsigned shift) {
    Op1fInput e;
    std::memset(&e, 0, sizeof e);
    e.bytes = 40; e.what = OP1F_TURN; e.key = knob; e.turn = steps * 1024; e.shift = shift; e.mine = 1;
    iris_input(&e);
}
static void click(unsigned knob) {
    Op1fInput e;
    std::memset(&e, 0, sizeof e);
    e.bytes = 40; e.what = OP1F_DOWN; e.key = 54 + knob; e.mine = 1;
    iris_input(&e);
}
static void press(unsigned knob, int down) {
    Op1fInput e;
    std::memset(&e, 0, sizeof e);
    e.bytes = 40; e.what = down ? OP1F_DOWN : OP1F_UP; e.key = 61 + knob; e.mine = 1;
    iris_input(&e);
}
static void tick(int n) {
    Op1fTick t;
    std::memset(&t, 0, sizeof t);
    t.bytes = 32; t.us = 5208;
    for (int i = 0; i < n; ++i) iris_tick(&t);
}
static void write(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    std::fprintf(f, "P6\n%d %d\n255\n", WIDE, TALL);
    for (int k = 0; k < WIDE * TALL; ++k) {
        unsigned p = picture[k], r = p >> 11, g = (p >> 5) & 63u, b = p & 31u;
        unsigned char rgb[3] = { (unsigned char)((r << 3) | (r >> 2)), (unsigned char)((g << 2) | (g >> 4)), (unsigned char)((b << 3) | (b >> 2)) };
        std::fwrite(rgb, 1, 3, f);
    }
    std::fclose(f);
}

int main(int argc, char** argv) {
    std::string dir = argc > 1 ? argv[1] : "build";
    frames(2);
    write(dir + "/page-1-idle.ppm");
    key(4, 1); key(3, 1); key(12 + 7, 1);                 // maj + m7 held, the root C
    tick(4); frames(8);
    write(dir + "/page-2-chord.ppm");
    tick(40); frames(6); write(dir + "/page-2b-dance.ppm");
    tick(96); frames(6); write(dir + "/page-2c-dance.ppm");
    key(12 + 7, 0); key(4, 0); key(3, 0);
    click(2); frames(2); turn(2, 3, 0); frames(2);
    write(dir + "/page-2d-bass-asked.ppm");               // the bass switched on for the first time: where does it play?
    turn(2, -3, 0); frames(1); click(2); frames(1);       // back to the chord's sound, and kept
    turn(1, 4, 0); turn(0, 2, 0); click(3); frames(1); turn(3, 1, 0); key(10, 1); key(10, 0);   // arp, voicing +2, bass, key on, hold
    frames(2);
    key(2, 1); key(7, 1); key(12 + 4, 1); tick(60); frames(8);                                   // min + 9, the root A
    write(dir + "/page-3-turned.ppm");                    // just after the knobs: each one's second line is lit
    frames(120);
    write(dir + "/page-4-arp-bass-hold.ppm");             // a moment later: the second lines are grey again
    state.cut = CUT_HEAVY; state.cut_at = ms; frames(1);
    write(dir + "/page-4b-bass-cut.ppm");                 // the unit cut the bass: the knob says so for a while
    state.cut = 0;
    shift_held = 1; turn(2, 3, 1); frames(2);
    write(dir + "/page-5-shift.ppm");                     // shift held: the bass on sound 3
    shift_held = 0; turn(1, 2, 0); tick(30); frames(130);
    write(dir + "/page-6-pattern.ppm");
    key(12 + 4, 0); key(2, 0); key(7, 0); key(10, 1); key(10, 0);                                // let go, hold off
    press(3, 1); frames(2);
    write(dir + "/page-7-key-asked.ppm");                 // orange held down: the page asks for the key
    key(12 + 2, 1); key(12 + 2, 0); press(3, 0); click(3); frames(4);                            // the key G: G major, and the click passed over
    key(12 + 3, 1); tick(4); frames(8);                                                          // G#, outside the key: Gsus
    write(dir + "/page-8-key-picked.ppm");
    key(12 + 3, 0); turn(1, -6, 0); frames(60);                                                  // let go; block again
    key(2, 1); key(3, 1); key(1, 1); key(7, 1); key(12 + 7, 1); tick(4); frames(30);             // min + m7 + 6 + 9 on C: six notes, with neighbours
    write(dir + "/page-9-six-notes.ppm");
    key(12 + 7, 0); key(2, 0); key(3, 0); key(1, 0); key(7, 0);
    press(3, 1); frames(2); turn(3, -12, 0); frames(2);                                          // orange held down and turned: the transposition
    write(dir + "/page-10-transposing.ppm");
    press(3, 0); click(3); turn(3, 5, 0); frames(2);                                             // let go: the key, and the transposition after it
    key(4, 1); key(12 + 7, 1); tick(4); frames(30);
    write(dir + "/page-11-transposed.ppm");
    press(2, 1); frames(2); turn(2, -3, 0); frames(2);                                           // grey held down and turned: the bass's level
    write(dir + "/page-12-bass-level.ppm");
    return 0;
}
