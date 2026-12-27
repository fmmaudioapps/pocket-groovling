// Copyright (c) 2026 FMM. MIT, see LICENSE (the drawings of the four are not under it).
//
// Four robots peek into a square screen from its four sides. Who sings leans in, the others look. A picture is made in
// small pieces, one each millisecond, so the sound never waits for it. Each has a character. Melo is the star: he climbs with
// the note, and a long one costs him all his breath. Findi snaps in, freezes, and slides away as if nothing had been. Badum
// lives in his strokes and shakes the others. Effi is nervous. The knobs are seen too: size, broken toy, echo. Places are in units: the screen is 600 wide.
#include "stage.h"
#include "band.h"
#include "beat.h"
#include "sprites.h"

#define PX 0.4f                                     // one unit in pixels
#ifndef PICTURE_MS
#define PICTURE_MS 45                               // players look every 15 ms: three looks for each picture, so none stays longer than the other
#endif
#define PIECE 2600                                  // how many pixels to look at in one millisecond

typedef struct { float x, y, r; } Place;
static const Place peeking[4] = { { 14, 290, 17 }, { 300, 600, 0 }, { 300, 0, 180 }, { 586, 330, -17 } };
static const Place singing[4] = { { 122, 306, 7 }, { 300, 502, 0 }, { 300, 104, 180 }, { 482, 322, -9 } };
static const Place alone[4] = { { 262, 318, 4 }, { 300, 340, 0 }, { 300, 318, 360 }, { 330, 318, -4 } };
static const int8_t shoulder[4][2][2] = { { { -127, -27 }, { 127, -37 } }, { { -126, 21 }, { 126, -1 } }, { { -127, -27 }, { 127, -27 } }, { { -126, 21 }, { 126, -1 } } };   // from the middle of the body
static const float hop_of[4] = { 150, 90, 70, 120 };
static const uint8_t smile[5] = { 0, 11, 17, 11, 0 };
static const uint16_t ground[5][2] = { { 0x2225, 0x2A66 }, { 0x294C, 0x318E }, { 0x4928, 0x5169 }, { 0x49C3, 0x5204 }, { 0x290A, 0x314B } };   // plain, ring

typedef struct {
    float x, y, r, s, vx, vy, vr, vs, lean, open, wide, lid, blink, hop, vh, hit[2], lx, ly, brow, glance, side, up, held, tired, spin, scare, smug, rush, start, beside, shifty, busy, again;
} Robot;
typedef struct { float x, y, r, hop, lx, ly, arm[2]; } Pose;
typedef struct { int on, cut, again; float life, x, y, tilt, zoom; } Said;
typedef struct { int16_t cut, from, to; float x, y, angle, zoom; } Draw;       // from, to: the lines it touches

static Robot p[4]; static Pose pose[4]; static Said said[4]; static int picture;
static Draw list[112]; static int list_long, list_at, drawing;
#ifdef SMALL
#define LINES 16                                    // the picture is made in stripes of so many lines
extern const uint8_t pixels[UNPACKED];              // lies ready in the program
#else
#define LINES SCREEN
static uint8_t* shown; static int finished; static uint8_t pixels[UNPACKED];
static uint16_t ready[UNPACKED];                    // the colour as the screen wants it; 0: nothing, 1: a soft edge, see pixels
static uint16_t wall[SCREEN * SCREEN]; static float wall_ripple = -1; static int wall_who = -1;      // the wall behind them, kept as long as it stands still
#endif
static uint16_t back[SCREEN * LINES]; static uint32_t cut_at[NUM_CUTS]; static int top;
static int who = ALL, lead = MELO, finger_x = -1, finger_y, flip; static float quiet = 3, now, dots, ripple, ripple_to; static struct { const char* name; char value[17]; int part; float left; } told; static uint32_t last_ms, dice = 4711;

// Bedtime: when a song has ended, or after a long silence, they get tired one after the other, yawn, lean on each other and sleep.
static int lesson, lesson_done;                     // the welcome and the tour, see rfm1.c
static float doze[4], stay[4], over = -1;           // how far asleep, 0 to 1; how long he sleeps on when the others wake; seconds since the song ended, -1: it did not
static const Place bed[4] = { { 176, 292, 13 }, { 300, 474, -5 }, { 296, 46, 187 }, { 428, 300, -14 } };
static void waking(void) { over = -1; for (int i = 0; i < 4; ++i) if (doze[i] > 0.5f && stay[i] <= 0) stay[i] = 0.05f + 0.11f * (float) ((i + 3) & 3); }

// What they notice: a note and how high and hard it is, a knob and which way it went, and that nobody has touched anything for long.
static struct { float note, slid, high, loud, knob, dizzy, hand; int which, by, every, now; } seen = { .loud = 0.7f };
// Little jokes while a loop runs and no hand is there. Each begins on a stroke; none comes again before all have been.
enum { NOD, STARE, YAWN, WAVE, PEEK, TWIRL, BUMP, BROWS, FLY, NUM_JOKES };
static struct { int now, left, who; float t, next; float fly_x, fly_y; } joke = { .now = -1, .next = 7 };
static const float joke_long[NUM_JOKES] = { 3.4f, 2.6f, 4.4f, 2.2f, 2.6f, 1.2f, 2.4f, 2.8f, 4.2f };

static float sine(float turns)                      // 1 is a whole round
{
    turns -= (float) (int) turns; if (turns < 0) turns += 1;
    float x = turns < 0.5f ? turns : turns - 0.5f; const float y = x * (0.5f - x), v = 16 * y / (1.25f - y * 4) * 1.0f;
    return turns < 0.5f ? v : -v;
}
static float rad(float seconds_times_speed) { return sine(seconds_times_speed * 0.1591549f); }
static float mixed(float a, float b, float t) { return a + (b - a) * t; }
static float least(float a, float b) { return a < b ? a : b; }
static float most(float a, float b) { return a > b ? a : b; }
static float size(float a) { return a < 0 ? -a : a; }
static float root(float x) { if (x <= 0) return 0; union { float f; int32_t i; } u = { x }; u.i = (u.i >> 1) + 0x1fbd1df5; float y = u.f; for (int i = 0; i < 3; ++i) y = 0.5f * (y + x / y); return y; }   // half the exponent is a good first guess
static float chance(void) { dice = dice * 1664525u + 1013904223u; return (float) (dice >> 16) / 65536; }
static uint16_t turned(uint32_t v) { return (uint16_t) (v >> 8 | v << 8); }

static void paint_wall(void)
{   // rings of 10 pixels, 28 apart, as a loudspeaker has them. A loud drum and the echo push them outwards
#ifdef SMALL
    uint16_t* const on = back;
#else
    uint16_t* const on = wall; if (wall_who == who && size(wall_ripple - ripple) < 0.02f) { __builtin_memcpy(back, wall, sizeof back); return; }
    wall_who = who; wall_ripple = ripple;
#endif
    const uint16_t plain = turned(ground[who][0]), ring = turned(ground[who][1]);
    static uint16_t line[2][SCREEN]; if (line[0][0] != plain) for (int x = 0; x < SCREEN; ++x) { line[0][x] = plain; line[1][x] = ring; }
    for (int y = top; y < top + LINES; ++y)
    {
        if (LINES == SCREEN && y >= SCREEN / 2) { __builtin_memcpy(on + y * SCREEN, on + (SCREEN - 1 - y) * SCREEN, sizeof line[0]); continue; }     // the lower half is the upper one in a mirror
        uint16_t* to = on + (y - top) * SCREEN; const float b = (float) (2 * y - SCREEN + 1); __builtin_memcpy(to, line[0], sizeof line[0]);
        for (float r = 38 + ripple - 56; r < 360; r += 56)
        {
            const float in = most(0, r), out = r + 20; if (out <= size(b)) continue;
            int o = (int) (root(out * out - b * b) * 0.5f); const int i = in > size(b) ? (int) (root(in * in - b * b) * 0.5f) : 0; if (o > SCREEN / 2) o = SCREEN / 2;
            if (i < o) { __builtin_memcpy(to + SCREEN / 2 + i, line[1], (unsigned long) (o - i) * 2); __builtin_memcpy(to + SCREEN / 2 - o, line[1], (unsigned long) (o - i) * 2); }
        }
    }
#ifndef SMALL
    __builtin_memcpy(back, wall, sizeof back);
#endif
}

// ---- drawing -----------------------------------------------------------------------------------------------------------
// Which steps k of a walk that begins at `at` and goes on by `by` are inside 0 to size - 1? Narrows first and last.
static inline void inside(int32_t at, int32_t by, int32_t size, int* first, int* last)
{
    if (by < 0) { at = size - 1 - at; by = -by; }           // the same walk, seen from the other end
    if (at >= size || (by == 0 && at < 0)) { *last = -1; return; }
    if (by == 0) return;
    if (at < 0) { const int a = (int) (((uint32_t) -at + (uint32_t) by - 1) / (uint32_t) by); if (a > *first) *first = a; }
    const int b = (int) ((uint32_t) (size - 1 - at) / (uint32_t) by); if (b < *last) *last = b;
}
// The edge of a drawing: a third or two of it over what is there. Red, green and blue lie apart from each other in one number, so all three are mixed at once.
static uint32_t apart(uint32_t c) { return (c | c << 16) & 0x07e0f81f; }
static uint32_t edge[256];                              // the part of the drawing, ready for each colour and strength
static uint16_t soft(int v, uint16_t under)
{
    const uint32_t c = (edge[v] + apart(turned(under)) * ((v & 3) == 1 ? 21 : 11)) >> 5 & 0x07e0f81f;
    return turned((c | c >> 16) & 0xffff);
}
static int draw(Draw* w)
{
    if (top > 0 && (w->from >= top + LINES || w->to < top)) return 2;                 // it is not in this stripe
    if (top == 0) { w->from = SCREEN; w->to = -1; }
    const Cut* c = &cuts[w->cut]; if (c->w == 0) return 0;
    if (w->zoom < 0.02f) return 8;                    // smaller than a dot
    const uint8_t* const from = pixels + cut_at[w->cut]; const float co = sine(w->angle / 360 + 0.25f), si = sine(w->angle / 360), z = w->zoom;
    float l = 1e9f, r = -1e9f, t = 1e9f, u = -1e9f;
    for (int k = 0; k < 4; ++k)
    {
        const float a = ((float) c->x + (k & 1 ? (float) c->w : 0)) * z, b = ((float) c->y + (k & 2 ? (float) c->h : 0)) * z, x = w->x + a * co - b * si, y = w->y + a * si + b * co;
        l = least(l, x); r = most(r, x); t = least(t, y); u = most(u, y);
    }
    if (top == 0 && r >= 0 && l < SCREEN) { w->from = (int16_t) (t < -9 ? -9 : t > SCREEN ? SCREEN : t); w->to = (int16_t) (u < -9 ? -9 : u > SCREEN ? SCREEN : u + 1); }
    int x0 = l < 0 ? 0 : (int) l, x1 = r > SCREEN - 1 ? SCREEN - 1 : (int) r + 1, y0 = t < (float) top ? top : (int) t, y1 = u > (float) (top + LINES - 1) ? top + LINES - 1 : (int) u + 1;
    if (r < 0 || u < 0 || x0 > x1 || y0 > y1) return 8;
    if (x1 > SCREEN - 1) x1 = SCREEN - 1;
    if (y1 > top + LINES - 1) y1 = top + LINES - 1;
#ifndef SMALL
    // The big bodies are most of a picture. All their lines walk the same way through the drawing, so the way is worked out once for each quarter of a dot they may begin at.
    static int path[16][SCREEN]; int known = 0; const int big = c->h >= 64;
#endif
    const float dx = co / z, dy = -si / z; const int32_t du = (int32_t) (dx * 65536), dv = (int32_t) (dy * 65536), wide = c->w << 16, high = c->h << 16;
    for (int y = y0; y <= y1; ++y)
    {
        const float a = (float) x0 + 0.5f - w->x, b = (float) y + 0.5f - w->y;
        int32_t pu = (int32_t) (((a * co + b * si) / z - (float) c->x) * 65536), pv = (int32_t) (((b * co - a * si) / z - (float) c->y) * 65536);
#ifndef SMALL
        if (big) { pu = (pu & ~0x3fff) | 0x2000; pv = (pv & ~0x3fff) | 0x2000; }
        const int whole = pu >> 16, down = pv >> 16, quarter = (pu >> 14 & 3) | (pv >> 12 & 12);
#endif
        int k = 0, last = x1 - x0; inside(pu, du, wide, &k, &last); inside(pv, dv, high, &k, &last); if (k > last) continue;      // only where the drawing is
        uint16_t* to = back + (y - top) * SCREEN + x0 + k; uint16_t* const end = to + (last - k + 1); pu += k * du; pv += k * dv; const int across = c->w;
#ifdef SMALL
        for (; to < end; ++to, pu += du, pv += dv) { const int v = from[(pv >> 16) * across + (pu >> 16)], see = v & 3; if (see == 3) *to = palette[v >> 2]; else if (see) *to = soft(v, *to); }
#else
        const uint16_t* const colour = ready + cut_at[w->cut];
        if (big)
        {
            int* const way = path[quarter]; if (! (known >> quarter & 1)) { known |= 1 << quarter; int32_t a1 = (quarter & 3) << 14 | 0x2000, b1 = (quarter >> 2) << 14 | 0x2000; for (int i = 0; i <= x1 - x0; ++i, a1 += du, b1 += dv) way[i] = ((b1 >> 16) * across + (a1 >> 16)) * 2; }      // in bytes
            const uint8_t* const begin = (const uint8_t*) (colour + down * across + whole); const int* at = way + k;
#define DOT(n) { const uint32_t v = *(const uint16_t*) (begin + at[n]); if (v > 1) to[n] = (uint16_t) v; else if (v) to[n] = soft(from[down * across + whole + at[n] / 2], to[n]); }
            for (; to + 8 <= end; to += 8, at += 8) { DOT(0) DOT(1) DOT(2) DOT(3) DOT(4) DOT(5) DOT(6) DOT(7) }
            for (; to < end; ++to, ++at) DOT(0)
#undef DOT
            continue;
        }
#define DOT(n) { const int at = (pv >> 16) * across + (pu >> 16); const uint32_t v = colour[at]; if (v > 1) to[n] = (uint16_t) v; else if (v) to[n] = soft(from[at], to[n]); pu += du; pv += dv; }
        for (; to + 8 <= end; to += 8) { DOT(0) DOT(1) DOT(2) DOT(3) DOT(4) DOT(5) DOT(6) DOT(7) }
        for (; to < end; ++to) DOT(0)
#endif
    }
    return (x1 - x0 + 1) * (y1 - y0 + 1);
}
// A part of a robot, turned by `by` degrees around (px, py) and moved, all in units from the middle of its body.
static void part(int n, int which, float by, float px, float py, float dx, float dy)
{
    const Robot* b = &p[n]; const int big = b->s > 1.15f, cut = CUT(n, which, big); if (cuts[cut].w == 0 || list_long >= (int) (sizeof list / sizeof *list)) return;
    const float ca = sine(by / 360 + 0.25f), sa = sine(by / 360), qx = px + dx - (px * ca - py * sa), qy = py + dy - (px * sa + py * ca);
    const float turn = b->r - (n == FINDI ? 6 : 0), co = sine(turn / 360 + 0.25f), si = sine(turn / 360), k = b->s * PX, up = b->hop * (n == BADUM && who != BADUM ? -1 : 1);
    list[list_long++] = (Draw) { (int16_t) cut, 0, 0, b->x * PX + (qx * co - qy * si) * k, (b->y + up) * PX + (qx * si + qy * co) * k, turn + by, b->s / (big ? 1.5f : 0.92f) };
}

// ---- acting ------------------------------------------------------------------------------------------------------------
static void spring(float* at, float* speed, float to, float stiff, float soft, float dt) { *speed += ((to - *at) * stiff - *speed * soft) * dt; *at += *speed * dt; }


static float nearest(float v, float step) { const float a = v / step; return (float) (int) (a + (a < 0 ? -0.5f : 0.5f)) * step; }
static float grown(void) { const float v = band_place(SIZE); return v < 0.44f ? 0.6f + 0.4f * v / 0.44f : 1 + 0.36f * (v - 0.44f) / 0.56f; }   // SIZE is seen as well

static void act(int n, float dt)
{
    Robot* b = &p[n]; const int solo = who == n, away = who != ALL && ! solo, asleep = doze[n] > 0.8f; float open, wide, held; band_lips(n, &open, &wide);
    float again, swing, tape; const float stutter = band_fx_now(STUTTER, &again), wobble = band_fx_now(WOBBLE, &swing), drop = band_fx_now(DROP, &tape) * tape, thrown = band_fx_now(THROW, &held);
    const float busy = most(most(stutter, wobble), most(band_fx_now(DROP, &held), thrown)); const int victim = n != EFFI && ! away;
    const float robot = band_place(ROBOT), talk = band_place(TALK), broken = most(0, robot - 0.72f) * 3.57f, person = most(0, 1 - robot * 2.6f), high = band_height(n, &held);
    if (b->start > 0 && (b->start -= dt) <= 0) { b->vh -= 330; b->brow = 1.6f; }                                      // woken up, one after the other
    if (held > 0) { b->up += (high - 62 - b->up) * least(1, dt * 14); b->held = held; b->tired = 0; if (n == MELO) b->lean = 1; }
    else { if (n == MELO && b->held > 1.3f) { b->tired = 1.5f; b->vy += 700; } b->held = 0; b->up *= most(0, 1 - dt * 4); }
    b->tired = most(0, b->tired - dt); b->scare = most(0, b->scare - dt); b->smug = most(0, b->smug - dt);
    const float was = b->rush; b->rush = most(0, b->rush - dt * 1.5f); if (was > 0.9f && b->rush <= 0.9f) b->smug = 0.9f;   // a fill is over: how good was that
    b->spin *= most(0, 1 - dt * 7); if (b->spin < 2) b->spin = 0;
    b->lean = most(0, b->lean - dt * (open > 0.05f || b->tired > 0 ? 0.25f : n == FINDI ? 0.9f : 1.5f));
    const int points = lesson == 1 && n == FINDI && who == ALL; if (points) b->lean = 0.9f; if (lesson == 1 && n == EFFI) b->lean = 0;                                                        // here, this one!
    // Effi has his fingers in the sound. He leans in and works like mad, the others cannot help it.
    if (n == EFFI) { if (busy > 0.1f) { b->lean = 1; b->busy = 0.25f; } else if (b->busy > 0 && (b->busy -= dt) <= 0) b->smug = 0.9f; }      // it was not me
    if (victim && stutter > 0.1f && again < b->again) { b->vh -= 120 * stutter; b->brow = 1; if (n == BADUM) b->hit[0] = b->hit[1] = 1; }
    if (n == BADUM) { const int stroke = beat_soon(0.045f); if (stroke) b->hit[stroke == 2 ? 0 : 1] = 1; }                 // this picture is seen a little later: his arm is on its way already
    b->again = again; if (victim) { open *= (1 - drop) * (stutter > 0.3f && again > 0.55f ? 0.2f : 1); }      // the mouths do what one hears
    const float star = n == MELO ? least(1, most(0, held - 0.9f) * 0.6f) : 0, jealous = n != MELO && who == ALL ? least(1, most(0, p[MELO].held - 2.2f)) : 0;
    // A silence nobody planned. All look at you. Then at each other. Then Effi wants to know it.
    const float jt = joke.t; const int jokes = who == ALL && finger_x < 0 && doze[n] <= 0 ? joke.now : -1, singing_now = open > 0.12f && n != BADUM;
    static const float turn_of[4] = { 0, 1.9f, 2.8f, 0.95f }; const float gape = jokes == YAWN && (n != MELO || ! singing_now) && jt > turn_of[n] && jt < turn_of[n] + 1.15f ? sine((jt - turn_of[n]) / 2.3f) : 0;      // one yawns, and it goes round
    const float yawn = gape > 0 ? gape : doze[n] > 0.14f && doze[n] < 0.64f ? sine(doze[n] - 0.14f) : 0, sunk = most(0, doze[n] * 1.5f - 0.5f), deep = sunk * sunk * (3 - 2 * sunk);
    const float still = finger_x < 0 && over < 0 && quiet > 2 && quiet < 7 ? quiet - 2 : 0; if (still > 2.4f && still < 3.7f && n == EFFI && who == ALL && lesson != 1) b->lean = 0.9f;
    const float u = least(1, b->lean * (n == FINDI ? 3 : 1.6f)), in = away ? 0 : u; float x, y, r;
    if (solo) { x = alone[n].x; y = alone[n].y; r = alone[n].r; }
    else { x = peeking[n].x + (singing[n].x - peeking[n].x) * in; y = peeking[n].y + (singing[n].y - peeking[n].y) * in; r = peeking[n].r + (singing[n].r - peeking[n].r) * in; }
    if (! solo && ! away) { x = mixed(x, bed[n].x, deep); y = mixed(y, bed[n].y, deep); r = mixed(r, bed[n].r, deep); }
    y += (n == BADUM && ! solo ? 1.0f : -1.0f) * 30 * yawn + deep * 7 * rad(now * 1.9f + (float) n * 0.4f); r += (n & 1 ? 7.0f : -7.0f) * yawn;      // a yawn makes him tall, then he breathes slowly
    if (lesson > 1 && n == MELO) y -= solo ? 40 : 85;                                                                 // the words of the tour are below, he stays seen
    if (points) x -= 24;
    if (lesson == 1 && n == EFFI && ! away) x += 96;                                                                      // room for the key
    if (n != BADUM && ! away)
    {   // high notes are up, low ones are down
        y -= least(solo ? 100 : n == MELO ? 120 : 50, most(-60, b->up * (n == MELO || solo ? 6 : 3))); r += (n == MELO ? 0.5f : 0.3f) * least(16, most(-16, b->up));
        if (n == MELO) { y -= 34 * star; r += star * (-7 + 5 * rad(now * 33)); x += rad(now * 2.6f) * 22 * in * (1 - star); }        // a very long note: he shakes with it
    }
    if (victim && wobble > 0.02f) { r += 19 * wobble * sine(swing + 0.06f * (float) n); x += 30 * wobble * sine(swing + 0.1f + 0.06f * (float) n); y += 12 * wobble * sine(2 * swing); }    // jelly, all in time
    if (victim && drop > 0.02f) { y += (n == BADUM && ! solo ? 60 : 74) * drop; r += (n & 1 ? 17 : -17) * drop; }                     // somebody pulled the plug
    if (thrown > 0.02f) { const float wave = sine(now * 44100 / (0.75f * beat_quarter()) - 0.25f * (float) n); y -= 46 * thrown * most(0, wave) * (n == BADUM && ! solo ? -1 : 1); }     // the echo runs through all four
    if (n == EFFI && busy > 0.1f) { x += 9 * rad(now * 43); r += 5 * rad(now * 37); }
    if (b->tired > 0) { y += (solo ? 60 : 26) + 9 * rad(now * 21); r += 6; }
    const int frozen = n == FINDI && ! solo && ! points && b->lean > 0.55f;                                                       // the pause is the joke
    if (! frozen && still <= 0) r += rad(now * 2.3f + (float) n * 1.7f) * (1.5f + open * 4 + person * 3) * (1 - deep);
    b->brow = most(b->brow, 1.1f * yawn);
    y += person * 6 * rad(now * 1.9f + (float) n);
    if (b->scare > 0) { x += (n == EFFI ? 46 : 0) * b->scare * 4; r += rad(now * 60) * 7; }
    if (jealous > 0 && n == EFFI) r += jealous * 5 * rad(now * 31);
    float poked = 0;
    if (finger_x >= 0)
    {   // a finger comes too close
        const float a = b->x - (float) finger_x * 4.72f, c = b->y - (float) finger_y * 4.72f, d = most(1, root(a * a + c * c)), near = 150 * b->s; if (d < near) { poked = 1 - d / near; x += a / d * poked * 110; y += c / d * poked * 110; b->brow = 1.3f; }
    }
    float nearer = 1;
    if (jokes == NOD) { const float p4 = (float) (beat_place() - (double) (long long) beat_place()); y += (n == BADUM ? -1.0f : 1.0f) * 34 * (1 - least(1, p4 * 3.4f)); }          // all as one
    if (jokes == STARE && jt < 1.7f) { const float in_by = 34 * least(1, jt * 2); x += n == FINDI ? in_by : n == EFFI ? -in_by : 0; y += n == MELO ? -in_by : n == BADUM ? in_by : 0; r += (n == MELO || n == EFFI ? -13.0f : 13.0f) * least(1, jt * 5); }
    if (jokes == PEEK && n == EFFI) { const float close = least(1, jt * 4) * least(1, most(0, (joke_long[PEEK] - jt) * 5)); x = mixed(x, 350, close); y = mixed(y, 320, close); r = mixed(r, -3, close); nearer = 1 + 0.95f * close; }      // he sticks to the glass
    if (jokes == BUMP) { if (n == FINDI) { y += 120 * least(1, jt * 2); x += jt < 0.8f ? -30 * jt : jt < 1 ? 130 : 0; } if (n == MELO && jt > 0.9f && jt < 1.8f) { x += 150 * (1.8f - jt); r += 34 * (1.8f - jt); } }
    if (jokes == WAVE && n == joke.who) r += (n == EFFI ? -1.0f : 1.0f) * (9 + 5 * rad(jt * 7));
    if (jokes >= 0 && (jokes != WAVE || n == joke.who) && (jokes != PEEK || n == EFFI) && (jokes != BROWS || n == FINDI) && (jokes != BUMP || n == FINDI || n == MELO)) b->lean = most(b->lean, 0.9f);      // who is in it comes on stage
    if (jokes == FLY) { r += (joke.fly_x - 300) * 0.055f * (n == BADUM ? -1 : 1); x += (joke.fly_x - 300) * 0.10f; }
    if (seen.dizzy > 0) { r += 9 * seen.dizzy * rad(now * 7 + (float) n); x += 8 * seen.dizzy * rad(now * 5.3f + (float) n); }
    if (seen.knob > 0) y += 9 * least(1, seen.knob * 3) * (n == BADUM && ! solo ? -1 : 1);                                                   // they bend to the knob
    const float stiff = n == FINDI ? 420 : n == EFFI ? 300 : 230, soft = n == FINDI ? 34 : n == EFFI ? 9 : 16, big = grown();
    for (float left = dt; left > 0; left -= 0.0125f)     // small steps, so nothing jumps too far
    {
        const float d = least(left, 0.0125f); spring(&b->x, &b->vx, x, stiff, soft, d); spring(&b->y, &b->vy, y, stiff, soft, d); spring(&b->r, &b->vr, r, n == BADUM ? 330 : stiff, n == BADUM ? 11 : soft, d);
        spring(&b->s, &b->vs, (solo ? 1.5f : 0.92f) * big * nearer, 190, 12, d); spring(&b->hop, &b->vh, 0, 380, 15, d);
    }
    // The eyes: at a finger, at the one who sings, at you, or about.
    if ((b->glance -= dt) < 0) { b->glance = 1 + chance() * 2.5f; b->side = chance(); }
    float gx = sine(b->side + 0.25f) * 0.6f, gy = sine(b->side) * 0.5f; int at_you = 0, target = lead;
    if (finger_x < 0)
    {
        if (n == lead || frozen || b->smug > 0 || b->tired > 0) at_you = 1;
        if (still > 0) { at_you = still < 0.9f || (n == EFFI && still > 2.4f) || still > 3.9f; target = still > 2.4f && still < 3.9f ? EFFI : (n + 1) & 3; }
        if (jealous > 0) { target = MELO; at_you = n != EFFI && rad(now * (n == FINDI ? 2.1f : 2.9f)) > 0.1f; }      // to him, to you, to him: does he ever stop?
    }
    const int card = lesson == 1 && finger_x < 0 && (int) (now * 0.7f + (float) n * 0.35f) % (points ? 4 : 2) > 0;                       // what does it say there?
    if (n == EFFI && busy > 0.1f && who == ALL) { gx = -1; gy = 0.35f * rad(now * 9); }
    else if (b->shifty > 0) { b->shifty -= dt; gx = b->shifty > 0.42f ? -1.35f : b->shifty > 0.12f ? 1.35f : 0; gy = 0; }           // uh-oh: did anybody see that?
    else if (at_you && ! card) gx = gy = 0;
    else if (n == BADUM && (b->hit[0] > 0.35f || b->hit[1] > 0.35f)) { gx = b->hit[0] > b->hit[1] ? -0.9f : 0.9f; gy = -0.5f; }       // he looks after his own sticks
    else if (card || finger_x >= 0 || quiet < 7)
    {
        const float tx = card ? 410 : finger_x >= 0 ? (float) finger_x * 4.72f : p[target].x, ty = card ? 270 : finger_x >= 0 ? (float) finger_y * 4.72f : p[target].y;
        const float a = tx - b->x, c = ty - b->y, d = most(1, root(a * a + c * c)), m = least(1, d / 120) / d, co = sine(0.25f - b->r / 360), si = sine(-b->r / 360);
        gx = (a * co - c * si) * m; gy = (a * si + c * co) * m;
    }
    if (b->tired <= 0 && ! asleep && finger_x < 0)
    {   // a new note: up to it or down to it, all but the one who sings it; a knob: what is that hand doing there?
        if (seen.note > 0 && (n != lead || seen.slid > 0)) { gx *= 0.5f; gy = -1.15f * seen.high; }
        if (seen.knob > 0) { gx = seen.which < 4 ? -0.95f + 0.63f * (float) seen.which : 0; gy = 1.1f; if (seen.which == SIZE && seen.by < 0) { gx *= 0.3f; gy = -1.1f; } if (n == BADUM && ! solo) { gx = -gx; gy = -gy; } if (seen.which == 4 && n != BADUM) { gx = 300 > b->x ? 0.6f : -0.6f; gy = -0.9f; } }
        if (jokes == NOD || (jokes == STARE && jt > 1.75f) || (jokes == WAVE && n == joke.who) || (jokes == PEEK && n == EFFI) || (jokes == BROWS && n == FINDI) || (jokes == BUMP && n == FINDI && jt > 0.9f)) gx = gy = 0;      // at you
        else if (jokes == STARE || jokes == FLY || jokes == TWIRL || jokes == PEEK || (jokes == BUMP && jt > 0.8f) || (jokes == BROWS && jt > 1))
        {
            static const uint8_t other[4] = { EFFI, BADUM, MELO, FINDI }; const int at = jokes == STARE ? other[n] : jokes == TWIRL ? BADUM : jokes == PEEK ? EFFI : FINDI;
            const float a = (jokes == FLY ? joke.fly_x : p[at].x) - b->x, c = (jokes == FLY ? joke.fly_y : p[at].y) - b->y, d = most(1, root(a * a + c * c)), co = sine(0.25f - b->r / 360), si = sine(-b->r / 360);
            if (at != n || jokes == FLY) { gx = 1.1f * (a * co - c * si) / d; gy = 1.1f * (a * si + c * co) / d; }
        }
        if (seen.dizzy > 0.05f) { gx = 1.1f * sine(now * 2.1f + 0.25f); gy = 1.1f * sine(now * 2.1f); }                                       // ROBOT makes dizzy
    }
    const float quick = least(1, dt * 22); b->lx += (gx - b->lx) * quick; b->ly += (gy - b->ly) * quick;           // eyes are quick, heads are slow
    if ((b->blink -= dt) < -0.1f) b->blink = 1.6f + chance() * 3.4f;
    if (still > 0) b->blink = still > 0.9f + 0.33f * (float) n && still < 1.02f + 0.33f * (float) n ? -0.01f : 1;    // one after the other
    b->brow *= most(0, 1 - dt * 3); b->open += (open * least(1, 0.4f + talk * 1.4f) - b->open) * least(1, dt * 40); b->wide += (wide - b->wide) * least(1, dt * 30);
    for (int e = 0; e < 2; ++e) b->hit[e] = most(0, b->hit[e] - dt * 5.5f);

    // ---- what to draw, from back to front
    const float o = yawn > 0.1f ? yawn : (b->tired > 0 ? 0.35f + 0.3f * rad(now * 21) : b->open) * (1 - deep), sway = -b->vr * 0.05f + rad(now * 9 + (float) n) * (2 + o * 8) + broken * 55; Pose now_as = { b->x, b->y, b->r + b->spin, b->hop, b->lx, b->ly, { 0, 0 } };
    for (int e = 0; e < 2; ++e)
    {
        const float w = e ? 1 : -1, limp = 1 - 0.85f * deep;
        now_as.arm[e] = (jokes == WAVE && n == joke.who && e == 0 ? -w * (12 + 36 * rad(jt * 15)) : 0) - w * 44 * yawn + limp * ( n == BADUM ? w * (b->hit[e] * 74 - 8) : n == MELO ? w * (rad(now * 5.2f + (float) e * 2) * (5 + u * 16) * (1 - star) - star * 34 + (b->tired > 0 ? 24 : 0))
               : n == FINDI ? (frozen ? (e ? -26 : 0) : e ? -8 * u + rad(now * 7) * 3 : rad(now * 6) * (4 + u * 15)) : rad(now * (e ? 14 : 5)) * (4 + o * 16 + b->scare * 90 + (busy > 0.1f ? 38 : 0)));
    }
    if (points) now_as.arm[1] = 66 + 7 * rad(now * 5);
    // A machine moves in steps, a broken toy hangs and jumps.
    Pose* q = &pose[n]; const int hold = robot < 0.5f ? 1 : robot < 0.72f ? 2 : 4;
    if (picture % hold == 0 || (n == BADUM && b->hit[0] + b->hit[1] > 1.7f))
    {
        *q = now_as; if (victim && stutter > 0.1f) { const float way = (again < 0.5f ? 1.0f : -1.0f) * stutter; q->x += 13 * way; q->r += (n & 1 ? 9.0f : -9.0f) * way; for (int e = 0; e < 2; ++e) q->arm[e] += 26 * way; }       // stuck between two pictures
        if (hold > 1) { const float g = hold == 2 ? 5 : 11; q->r = nearest(q->r, g); q->hop = nearest(q->hop, 12); for (int e = 0; e < 2; ++e) q->arm[e] = nearest(q->arm[e], 2 * g); }
        if (broken > 0 && chance() < 0.12f * broken) { q->r += chance() < 0.5f ? 17 : -17; q->x += chance() * 30 - 15; b->brow = 1.2f; }
    }
    const Robot kept = *b; b->x = q->x; b->y = q->y; b->r = q->r; b->hop = q->hop; const float* arm = q->arm;
    if (n == EFFI) part(n, CABLE, rad(now * 8) * (4 + o * 13), 132, 71, 0, 0);
    for (int e = 0; e < 2; ++e) part(n, e ? ARM_R : ARM_L, arm[e], shoulder[n][e][0], shoulder[n][e][1], 0, 0);
    part(n, ANTENNA, sway + (victim ? 60 * drop : 0), 100, -93, 0, 0); part(n, BASE, 0, 0, 0, 0, 0);
    const int bliss = n == MELO && (star > 0.15f || (open > 0.5f && b->up > 9)), wink = n == FINDI && ! frozen && rad(now * 0.7f) > 0.95f;
    const int tight = (n == BADUM && (b->rush > 0.9f || (b->hit[0] > 0.8f && b->hit[1] > 0.8f))) || b->scare > 0.05f || poked > 0.45f, proud = b->smug > 0 && b->smug < 0.6f;
    for (int e = 0; e < 2; ++e)
    {
        const float at = e ? 124 : 0; const int happy = bliss || proud || (wink && e && doze[n] <= 0), shut = asleep || yawn > 0.7f || b->blink < 0 || tight || (victim && drop > 0.75f);
        if (happy || shut) { part(n, happy && ! tight ? LID_HAPPY : LID_SHUT, 0, 0, 0, at, 0); continue; }
        float ex = q->lx, ey = q->ly; if (broken > 0.15f) { const float t = now * (e ? 1.7f : 1.1f); ex = mixed(ex, e ? -0.95f : 0.95f, least(1, broken * 1.6f)); ey = mixed(ey, rad(t) * 0.8f, broken); }   // cross-eyed
        const float reach = broken > 0.15f ? 18 : 12; part(n, PUPIL, 0, 0, 0, at + ex * reach, ey * reach * 0.8f);
        if (b->tired > 0 || doze[n] > 0.04f || frozen || (victim && drop > 0.2f) || (jealous > 0.3f && n == FINDI) || (talk < 0.24f && still <= 0) || (n == EFFI && open > 0.3f && rad(now * 3) > 0.6f)) part(n, LID_HALF, 0, 0, 0, at, 0);
    }
    const float lift = -9 * least(1.5f, b->brow) - o * 5 - star * 9 + (asleep || b->tired > 0 ? 5 : 0), tilt = tight ? -16 : jealous > 0.3f && n == BADUM ? -12 : 9 * b->brow + star * 14, dance = jokes == BROWS && n == FINDI ? 21 * sine((float) (beat_place() * 0.5 - (double) (long long) (beat_place() * 0.5))) : 0, one = (frozen ? -15 : 0) - dance;
    part(n, BROW_L, -tilt, -62, -75, 0, lift - broken * 12 + dance); part(n, BROW_R, tilt, 62, -75, 0, lift + one + broken * 6);     // Findi: only one of them
    if (n == EFFI) for (int e = 0; e < 5; ++e)
    {
        const float m = least(1, o * 3), at = (1 - m) * smile[e] + m * (9 + 9 * rad(now * 23 + (float) e * (1.3f + b->wide * 2))); part(n, MOUTH_0, 0, 0, 0, 17 * (float) e, at);
    }
    else
    {   // the mouth that is nearest to the sound
        static const float shapes[6][2] = { { 0.95f, 0.35f }, { 0.5f, 0.1f }, { 0.2f, 0.05f }, { 0.6f, 0.77f }, { 0.16f, 1 }, { 0.2f, 1 } }; int best = 0; float near = 9;
        if (o > 0.08f) for (int k = 0; k < 6; ++k)
        { if ((k == 5) != (n == BADUM && b->wide > 0.85f)) continue; const float d1 = o - shapes[k][0], d2 = (yawn > 0.1f ? 0.35f : b->wide) - shapes[k][1], d = d1 * d1 + d2 * d2; if (d < near) { near = d; best = k + 1; } }
        part(n, MOUTH_0 + best, 0, 0, 0, 0, 0);
    }
    for (int e = 0; e < 2; ++e) part(n, e ? HAND_R : HAND_L, arm[e], shoulder[n][e][0], shoulder[n][e][1], 0, 0);
    b->x = kept.x; b->y = kept.y; b->r = kept.r; b->hop = kept.hop;
}

static void say(int n, int cut, float x, float y) { said[n] = (Said) { 1, cut, 0, 0, x, y, (x < 300 ? -1.0f : 1.0f) * (6 + chance() * 6), 1 }; }

// It is time for a joke, and something just sounded: begin right here, on the stroke.
static void laugh(void)
{
    if (joke.now >= 0 || joke.next > 0 || who != ALL || seen.hand < 7) return;
    if (joke.left == 0) joke.left = (1 << NUM_JOKES) - 1;
#ifdef SHOW_JOKES                                   // for looking at them: one after the other
    static int next_one; int n = next_one++ % NUM_JOKES; joke.left = (1 << NUM_JOKES) - 1;
#else
    int n = (int) (chance() * NUM_JOKES);
#endif
    while (! (joke.left >> n & 1)) n = (n + 1) % NUM_JOKES;
    joke.left &= ~(1 << n); joke.now = n; joke.t = 0; joke.who = n == WAVE ? (chance() < 0.5f ? FINDI : EFFI) : 0;
    if (n == TWIRL) { p[BADUM].spin = 360; p[BADUM].hit[0] = p[BADUM].hit[1] = 1; p[BADUM].vh += 180; }
}
void stage_note(int key, float loud)
{
    seen.note = 0.32f; seen.high = most(-1, least(1, (float) (key - 64) / 17)); seen.loud = loud; quiet = 0; waking();
    for (int i = 0; i < 4; ++i) { p[i].vh -= (i == BADUM ? -1.0f : 1.0f) * loud * (22 + 40 * chance()); if (loud > 0.92f && i != lead && chance() < 0.4f) p[i].blink = -0.01f; }      // all of them feel it, a hard one makes them blink
}
static void touched(void) { seen.hand = 0; joke.now = -1; joke.next = 4; }
void stage_slide(float key) { seen.note = seen.slid = 0.3f; seen.high = most(-1.1f, least(1.1f, (key - 64) / 15)); quiet = 0; waking(); }      // all eyes hang on the finger
void stage_turned(int knob, int by)
{
    if (now < 0.3f) return;                              // the first settings are not a hand
    if (seen.knob <= 0.05f || seen.which != knob) for (int i = 0; i < 4; ++i) p[i].brow = 1;
    seen.knob = 0.8f; seen.which = knob; seen.by = by; quiet = least(quiet, 1); waking();
    if (knob == ROBOT) seen.dizzy = least(1.2f, seen.dizzy + 0.09f * size((float) by) + 0.1f);
    if (knob == SIZE) for (int i = 0; i < 4; ++i) p[i].vs += (float) by * 0.22f;                // plop
    if (knob == SPACE) for (int i = 0; i < 4; ++i) if (p[i].shifty <= 0) p[i].shifty = 0.75f + 0.08f * (float) i;      // how big is it in here?
    if (knob == 4) p[BADUM].hit[0] = p[BADUM].hit[1] = 1;
    if (knob == 5) { p[MELO].vh -= 150; p[MELO].brow = 1.6f; }
}
void stage_save(int pictures) { if (seen.every < 0 && pictures != 127) seen.now = 1; seen.every = pictures == 0 ? 0 : pictures == 127 ? -1 : 1000 / (pictures > 40 ? 40 : pictures); }
void stage_event(int n, int word)
{
    static const int16_t corner[4][2] = { { 92, 150 }, { 100, 540 }, { 506, 78 }, { 506, 548 } }; Robot* b = &p[n];
    if (quiet > 6) for (int i = 0; i < 4; ++i) if (i != n) p[i].start = 0.06f + 0.09f * (float) ((i - n) & 3);
    quiet = 0; waking(); if (word < 0) { b->lean = most(b->lean, 0.5f); b->vh -= 75; b->vr += 40; return; }       // Findi hums the bass: he nods, no words
    if (n != BADUM || who == BADUM) lead = n;
    b->lean = 1; b->vh -= hop_of[n] * (0.35f + 0.95f * seen.loud); b->brow = 0.5f + 0.8f * seen.loud;       // a hard key throws him higher
    laugh();
    if (n == EFFI && word == 14) b->spin = 360;                                               // wip!
    if (n == FINDI && word == 2) b->shifty = 0.75f;
    if (n == FINDI && word == 4) { b->vh -= 160; b->brow = 1.9f; }                            // wow
    if (who == ALL) say(n, WORD_CUT(word), corner[n][0], corner[n][1]);
    else { flip = ! flip; for (int i = 0; i < 4; ++i) said[i].on = 0; say(n, WORD_CUT(word), flip ? 98 : 502, 120); }
}
void stage_beat(int how)
{
    float where; if (band_fx_now(STUTTER, &where) > 0.5f) return;                              // one hears the loop, not him
    if (band_fx_now(DROP, &where) > 0.5f && where > 0.6f) return;                               // the tape stands
    static int side; Robot* b = &p[BADUM]; const int loud = how & 4, low = how & 2;
    quiet = 0; waking(); b->lean = 1; b->hit[low ? 0 : 1] = 1; if (loud && low) b->hit[1] = 1;
    const float heavy = grown(); static int nod; nod = ! nod; b->rush += 0.36f;
    const float wild = who == BADUM ? 1.9f : 1; b->vh += wild * (loud && low ? 230 : loud ? -150 : -50); b->vr += wild * (nod ? 1.0f : -1.0f) * (loud ? 130 : 45);
    if (loud) { b->brow = 1; for (int i = 0; i < 4; ++i) if (i != BADUM) p[i].vh -= (low ? 95 : 35) * heavy * heavy; }       // his drum shakes the floor
    if (loud && low && p[EFFI].lean < 0.2f && ! p[EFFI].beside) { p[EFFI].scare = 0.22f; p[EFFI].beside = 6; } else if (loud && low && p[EFFI].beside > 0) p[EFFI].beside -= 1;    // he never gets used to it
    if (loud) ripple_to += low ? 15 : 6;
    if (loud) laugh();
    if (who == BADUM) { lead = BADUM; side = ! side; for (int i = 0; i < 4; ++i) said[i].on = 0; say(BADUM, WORD_CUT(low ? 11 : loud ? 13 : 12), side ? 98 : 502, 120); }
    else if (loud) say(BADUM, WORD_CUT(low ? 11 : 13), 506, 78);
}
void stage_tour(int step, int done) { lesson = step; lesson_done = done; if (done) stage_hop(); }
void stage_dots(void) { dots = 2.5f; }
void stage_tell(const char* name, const char* value, int part) { told.name = name; int i = 0; for (; i < 16 && value[i]; ++i) told.value[i] = value[i]; told.value[i] = 0; told.part = part; told.left = 1.3f; }
void stage_who(int n) { who = n; if (n != ALL) lead = n; for (int i = 0; i < 4; ++i) said[i].on = 0; stage_hop(); }
void stage_rest(void) { over = 0; }
void stage_hop(void) { touched(); waking(); if (quiet > 6) quiet = 3; for (int i = 0; i < 4; ++i) { p[i].vh -= 180 + chance() * 120; p[i].brow = 1.3f; } }
void stage_finger(int x, int y) { finger_x = x; finger_y = y; touched(); if (x >= 0) waking(); if (x >= 0) quiet = least(quiet, 1); }

static void unpack(void)
{
    uint32_t at = 0;
    for (int i = 0; i < NUM_CUTS; ++i)
    {
        cut_at[i] = at; uint32_t left = (uint32_t) cuts[i].w * cuts[i].h;
#ifdef SMALL
        at += left;
#else
        const uint8_t* from = packed + cuts[i].at;
        while (left > 0) { uint32_t n = from[0]; if (n > left) n = left; const int see = from[1] & 3; for (uint32_t k = 0; k < n; ++k) { ready[at] = see == 3 ? palette[from[1] >> 2] : see ? 1 : 0; pixels[at++] = from[1]; } left -= n; from += 2; }
#endif
    }
}
void stage_start(uint8_t* screen)
{
#ifdef SMALL
    (void) screen;
#else
    shown = screen;
#endif
    for (int v = 0; v < 256; ++v) edge[v] = apart(turned(palette[v >> 2])) * ((v & 3) == 1 ? 11 : 21);
    unpack(); quiet = 3;
    for (int i = 0; i < 4; ++i) { p[i] = (Robot) { .x = peeking[i].x, .y = peeking[i].y, .r = peeking[i].r, .s = 0.92f, .wide = 0.5f, .blink = 1 + (float) i * 0.7f }; }
}

// The rhythm as a row of dots along the lower edge, the one that sounds is bright.
static void box(int x, int y, int w, int h, uint32_t colour)
{
    const uint16_t c = turned(colour); const int x1 = x + w > SCREEN ? SCREEN : x + w, y1 = y + h > top + LINES ? top + LINES : y + h; if (x < 0) x = 0;
    for (int j = y < top ? top : y; j < y1; ++j) { uint16_t* const line = back + (j - top) * SCREEN; for (int i = x; i < x1; ++i) line[i] = c; }
}
// Letters of 5 x 7 dots, drawn by us: + - 0 to 9, A to Z ? ! Each number is a line of five dots.
static const uint8_t letters[40][7] = { { 0, 4, 4, 31, 4, 4, 0 }, { 0, 0, 0, 31, 0, 0, 0 },
    { 14, 17, 19, 21, 25, 17, 14 }, { 4, 12, 4, 4, 4, 4, 14 }, { 14, 17, 1, 6, 8, 16, 31 }, { 30, 1, 1, 14, 1, 1, 30 }, { 2, 6, 10, 18, 31, 2, 2 }, { 31, 16, 30, 1, 1, 17, 14 }, { 6, 8, 16, 30, 17, 17, 14 }, { 31, 1, 2, 4, 8, 8, 8 }, { 14, 17, 17, 14, 17, 17, 14 }, { 14, 17, 17, 15, 1, 2, 12 },
    { 14, 17, 17, 31, 17, 17, 17 }, { 30, 17, 17, 30, 17, 17, 30 }, { 14, 17, 16, 16, 16, 17, 14 }, { 30, 17, 17, 17, 17, 17, 30 }, { 31, 16, 16, 30, 16, 16, 31 }, { 31, 16, 16, 30, 16, 16, 16 }, { 14, 17, 16, 23, 17, 17, 14 }, { 17, 17, 17, 31, 17, 17, 17 }, { 14, 4, 4, 4, 4, 4, 14 }, { 7, 2, 2, 2, 2, 18, 12 },
    { 17, 18, 20, 24, 20, 18, 17 }, { 16, 16, 16, 16, 16, 16, 31 }, { 17, 27, 21, 21, 17, 17, 17 }, { 17, 25, 21, 19, 17, 17, 17 }, { 14, 17, 17, 17, 17, 17, 14 }, { 30, 17, 17, 30, 16, 16, 16 }, { 14, 17, 17, 17, 21, 18, 13 }, { 30, 17, 17, 30, 20, 18, 17 }, { 15, 16, 16, 14, 1, 1, 30 }, { 31, 4, 4, 4, 4, 4, 4 },
    { 17, 17, 17, 17, 17, 17, 14 }, { 17, 17, 17, 17, 17, 10, 4 }, { 17, 17, 17, 21, 21, 27, 17 }, { 17, 17, 10, 4, 10, 17, 17 }, { 17, 17, 10, 4, 4, 4, 4 }, { 31, 1, 2, 4, 8, 16, 31 }, { 14, 17, 1, 6, 4, 0, 4 }, { 4, 4, 4, 4, 4, 0, 4 } };
static int width(const char* t) { int n = 0; while (t[n]) ++n; return n * 12 - 2; }
static void write_big(int x, int y, const char* t, uint32_t colour, int z)     // z: how many dots of the screen make one
{
    for (; *t; ++t, x += 6 * z)
    {
        const char c = *t >= 'a' && *t <= 'z' ? (char) (*t - 32) : *t; const int n = c == '+' ? 0 : c == '-' ? 1 : c >= '0' && c <= '9' ? c - '0' + 2 : c >= 'A' && c <= 'Z' ? c - 'A' + 12 : c == '?' ? 38 : c == '!' ? 39 : -1; if (n < 0 || y >= top + LINES || y + 7 * z <= top) continue;
        for (int j = 0; j < 7; ++j) for (int i = 0; i < 5; ++i) if (letters[n][j] >> (4 - i) & 1) box(x + z * i, y + z * j, z, z, colour);
    }
}
static void write(int x, int y, const char* t, uint32_t colour) { write_big(x, y, t, colour, 2); }
// The panel, small: four knobs in a square, the screen, four knobs in a row, two rows of buttons, the keys. What is asked for is lit.
#define GREY 0x632C
#define LIME 0xAF4B
#define PLACE_WHO 1                                 // which of the knobs in the table below is SELECT: 1 above, 3 below
static const struct { const char *does, *where, *done; uint8_t knobs; uint16_t buttons; } lessons[9] = { { 0, 0, 0, 0, 0 }, { "NEW HERE?", "PRESS FX", 0, 0, 1 << 0 }, { "HOLD A KEY", "JUST ONE", "THE BAND", 0, 0 },
    { "TURN WHO", "KNOB SELECT", "WHO SINGS", 1 << PLACE_WHO, 0 }, { "TURN ONE OF", "THESE FOUR", "NEW SOUND", 0xf0, 0 }, { "HOLD ONE OF", "THESE FOUR", "EFFI DID IT", 0, 1 << 0 | 1 << 2 | 1 << 3 | 1 << 8 },
    { "PRESS PLAY", "FOR A BEAT", "BADUM STAYS", 0, 1 << 10 }, { "TURN GROOVE", "KNOB ALGO", "YOUR DRUMMER", 1 << (4 - PLACE_WHO), 0 }, { "THAT IS ALL!", "AGAIN? GLO", 0, 0, 1 << 5 } };
static void draw_panel(int x, int y)
{
    static const uint8_t at[8][2] = { { 0, 0 }, { 9, 0 }, { 0, 9 }, { 9, 9 }, { 41, 0 }, { 51, 0 }, { 61, 0 }, { 71, 0 } };      // MASTER, right of it, PRESETS, right of it, K1 to K4
    const uint32_t lit = lesson_done || (int) (now * 3) & 1 ? LIME : 0xFFFF;                              // it blinks until somebody does it
    for (int i = 0; i < 8; ++i) { const int a = x + at[i][0], b = y + at[i][1]; const uint32_t c = lessons[lesson].knobs >> i & 1 ? lit : GREY; box(a + 1, b, 5, 7, c); box(a, b + 1, 7, 5, c); box(a + 3, b + 1, 1, 3, 0x1082); }
    box(x + 19, y, 18, 18, 0x39E7); box(x + 20, y + 1, 16, 16, 0x0841);
    for (int i = 0; i < 12; ++i) box(x + 40 + i % 6 * 7, y + 9 + i / 6 * 5, 6, 4, lessons[lesson].buttons >> i & 1 ? lit : GREY);
    for (int i = 0; i < 16; ++i) box(x + i * 5, y + 21, 4, 13, lesson == 2 ? lit : GREY);
}
static void middle(int y, const char* t, uint32_t colour) { write((SCREEN - width(t)) / 2, y, t, colour); }
static void draw_lesson(void)
{
    if (lesson == 1)
    {
        // Findi points at the key, and the key shows what to do with it. Below, small, where it is on the panel.
        const float beat = now * 0.8f - (float) (int) (now * 0.8f); const int in = beat < 0.28f ? 5 : 0, x = 130, y = 84;
        write(110, 62, lessons[1].does, 0x1082); write(108, 60, lessons[1].does, 0xFFFF);
        box(x + 2, y + 4, 64, 50, 0x0841); box(x, y + 6, 68, 46, 0x0841);                                     // the hole
        if (! in) { box(x + 4, y + 8, 60, 42, 0x8B8A); box(x + 2, y + 10, 64, 38, 0x8B8A); }                  // its side
        box(x + 4, y + in, 60, 42, in ? LIME : 0xEF39); box(x + 2, y + 2 + in, 64, 38, in ? LIME : 0xEF39); write_big(x + 18, y + 10 + in, "FX", 0x1082, 3);
        write(119, 142, lessons[1].where, 0x1082); write(117, 140, lessons[1].where, LIME);
        box(121, 158, 86, 42, 0x1082); draw_panel(125, 162);
        box(0, 220, SCREEN, 20, 0x1082); middle(223, "OR JUST PLAY", 0xC618);
    }
    if (lesson < 2 || top + LINES <= 196) return;
    box(0, 196, SCREEN, 44, 0x1082); for (int i = 0; i < 6; ++i) box(i * 40 + 1, 196, 38, 3, i < lesson - 2 + lesson_done ? LIME : 0x39E7);
    draw_panel(4, 202); write(89, 203, lesson_done ? "YES!" : lessons[lesson].does, lesson_done || lesson == 8 ? LIME : 0xFFFF); write(89, 221, lesson_done ? lesson == 2 && who != ALL ? "LISTEN" : lessons[lesson].done : lessons[lesson].where, lesson_done ? LIME : lesson == 8 ? 0xFFFF : 0xC618);
}
static void draw_told(void)
{
    if (told.left <= 0) return;
    box(0, 0, SCREEN, 28, 0x1082); write(6, 6, told.name, 0xAF4B); write(SCREEN - 6 - width(told.value), 6, told.value, 0xFFFF);
    if (told.part >= 0) { box(0, 25, SCREEN, 3, 0x39E7); box(0, 25, 4 + told.part * (SCREEN - 4) / 1000, 3, 0xAF4B); }
}
static void draw_dots(void)
{
    const char* pattern; int steps; const int at = beat_look(&pattern, &steps); if (dots <= 0 && (who != BADUM || at < 0)) return;
    const int wide = 224 / steps; box(0, 218, SCREEN, 22, 0x1082);
    for (int i = 0; i < steps; ++i)
    {
        const char c = pattern[i]; const int loud = c == 'X' || c == 'O', hit = loud || c == 'x' || c == 'o', s = loud ? 10 : hit ? 7 : 3;
        box(8 + i * wide + (wide - s) / 2, 229 - s / 2, s, s, i == at ? 0xFFFF : loud ? 0xFE00 : hit ? 0xC48A : 0x632C);
    }
}

static void begin(float dt)
{
    static const uint8_t order[4] = { FINDI, BADUM, EFFI, MELO };
    now += dt; if (now > 1000) now -= 1000;
    quiet += dt; dots -= dt; if (dots < 0) dots = 0;
    if (over >= 0) over += dt;
    static const float after[4] = { 0.95f, 0.1f, 1.4f, 0.5f }; const float since = most(over, quiet - 7);       // Melo first, Badum drummed to the end
    for (int i = 0; i < 4; ++i) { if (since > after[i] && ! (lesson == 1 && i == FINDI)) doze[i] = least(1, doze[i] + dt * 0.75f); else if ((stay[i] -= dt) <= 0) doze[i] = most(0, doze[i] - dt * 6); }
    seen.note -= dt; seen.slid -= dt; seen.knob -= dt; seen.hand += dt; seen.dizzy = most(0, seen.dizzy - dt * 0.9f);
    if (joke.now < 0) joke.next -= dt;
    else
    {
        joke.t += dt; const float t = joke.t; joke.fly_x = 300 + 235 * sine(t * 0.31f) + 40 * sine(t * 1.7f); joke.fly_y = 290 + 120 * sine(t * 0.47f + 0.2f) + 30 * sine(t * 2.3f);     // nobody sees it but them
        if (joke.now == FLY && t > joke_long[FLY] - 0.5f && t - dt <= joke_long[FLY] - 0.5f) { p[BADUM].hit[0] = p[BADUM].hit[1] = 1; p[BADUM].vh += 260; for (int i = 0; i < 4; ++i) { if (i != BADUM) p[i].vh -= 150; p[i].brow = 1.5f; } }      // got it
        if (t > joke_long[joke.now] || quiet > 1.5f) { if (joke.now == FLY || joke.now == TWIRL) p[BADUM].smug = 0.8f; joke.now = -1; joke.next = 3 + 4 * chance();
#ifdef SHOW_JOKES
            joke.next = 1;
#endif
        }
    }
    list_long = 0; list_at = -1; drawing = 1; ++picture;
    told.left = most(0, told.left - dt); float turn; const float thrown = band_fx_now(THROW, &turn);
    ripple_to += dt * thrown * 190; ripple += (ripple_to - ripple) * least(1, dt * 11); if (ripple >= 56) { ripple -= 56; ripple_to -= 56; }
    top = 0;
    for (int k = 0; k < 4; ++k) if (who == ALL || order[k] != who) act(order[k], dt);
    if (who != ALL) act(who, dt);
    if (doze[(int) (now * 0.8f) & 3] > 0.95f && (int) (now * 0.8f) != (int) ((now - dt) * 0.8f)) { static const int16_t bed[4][2] = { { 150, 170 }, { 420, 470 }, { 440, 130 }, { 440, 210 } }; const int n = (int) (now * 0.8f) & 3; say(n, WORD_CUT(18), bed[n][0], bed[n][1]); }
    for (int i = 0; i < 4; ++i)
    {
        Said* s = &said[i]; if (! s->on) continue;
        s->life += dt; if (s->life < 0) continue;                           // an echo of a word that has not come back yet
        const float in = least(1, s->life * 14), out = 1 - most(0, s->life - 0.45f / (1 + (float) s->again)) * 4;
        if (out <= 0.1f)
        {
            const float space = band_place(SPACE); if (s->cut == WORD_CUT(18) || ++s->again > (int) (space * 4.4f - 0.6f)) { s->on = 0; continue; }
            s->life = -0.06f; s->zoom *= 0.68f; s->y -= 34; s->x += s->x < 300 ? 22 : -22; continue;
        }
        list[list_long++] = (Draw) { (int16_t) s->cut, 0, 0, s->x * PX, (s->y - s->life * 46) * PX, s->tilt, s->zoom * in * (1.25f - least(0.25f, s->life * 1.4f)) * least(1, out) };
    }
}
static uint32_t work_ms;
static void next_one(uint32_t ms)
{
    // Nobody turns anything: fewer pictures do. While they lie down there is much to see; asleep they only breathe.
    const float deep = doze[0] * doze[1] * doze[2] * doze[3]; const uint32_t gone = ms - last_ms;
    if (seen.every < 0 || (! seen.now && gone < (uint32_t) (seen.every > 0 ? seen.every : deep > 0.98f ? 2 * PICTURE_MS : seen.hand > 25 && quiet < 7 ? PICTURE_MS * 4 / 3 : PICTURE_MS))) return;
    const uint32_t by = work_ms > last_ms ? work_ms - last_ms : gone; seen.now = 0; last_ms = work_ms; begin(by > 200 ? 0.2f : (float) by * 0.001f);
}
void stage_work(uint32_t ms)
{
    work_ms = ms; if (drawing)
    {
        int done = 0; if (list_at < 0) { paint_wall(); list_at = 0; done = LINES * SCREEN / 8; }
        for (; done < PIECE && list_at < list_long; ++list_at) done += draw(&list[list_at]);
        if (list_at < list_long) return;
        if (lesson < 2) draw_dots(); draw_told(); draw_lesson();
#ifdef SMALL
        stage_put(top, LINES, back);
#else
        finished = 1;
#endif
        top += LINES; list_at = -1; if (top >= SCREEN) drawing = 0;
        return;
    }
#ifdef SMALL
    next_one(ms);
#endif
}
#ifdef SMALL
int stage_frame(void) { return 1; }                  // a device has shown each stripe at once
#else
// The player shows the screen now. A picture is worked on between two of these looks and handed over at the second one after it began,
// always the same time, however much there was to draw. So they come evenly, and nobody ever sees a half one.
int stage_frame(void)
{
    const int new_one = finished && work_ms - last_ms >= 28; if (new_one) { __builtin_memcpy(shown, back, sizeof back); finished = 0; }
    if (! drawing && ! finished) next_one(work_ms + 7);     // a look comes a little sooner or later than asked for
    return new_one;
}
#endif
