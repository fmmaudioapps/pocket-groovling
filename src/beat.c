// Copyright (c) 2026 FMM. MIT, see LICENSE. Written from zero; nothing is recorded.
//
// The rhythms, and a small drum synthesis for them: a body that rings in three places, a
// hiss, a cymbal of six pulses, a click. Badum plays them on the beat of the clock and rests when nobody holds a key.
#include "beat.h"
#include "maths.h"

#define RATE ((float) BEAT_RATE)
#define HANDS 4
#define SILENT 0.0001f                              // 80 dB down: that part stops costing time

// Times in ms until a part is 40 dB down. What is not named is 0.
typedef struct {
    float hz, ms, gain, shape, sweep, sweep_ms, at2, ms2, gain2, at3, ms3, gain3, drive;
    float metal, metal_hz, metal_ms, metal_low, metal_wide;
    float air, air_ms, air_low, air_high, air_in, air_q, dust, claps, clap_ms;
    float tail, tail_ms, tail_low, tail_high, tail_wait, tail_in;
    float click, click_hz, click_ms;
} Drum;
// X loud, x normal, - a soft touch. O, o: the same on the low drum.
typedef struct { char name[14]; uint8_t per_beat, slowest, fastest; const char* steps; float db; Drum high, low; } Groove;

#define BODY(f, t, g) .hz = f, .ms = t, .gain = g
#define SECOND(r, t, g) .at2 = r, .ms2 = t, .gain2 = g
#define THIRD(r, t, g) .at3 = r, .ms3 = t, .gain3 = g
#define SWEEP(r, t) .sweep = r, .sweep_ms = t
#define CLICK(g, f, t) .click = g, .click_hz = f, .click_ms = t
#define AIR(g, t, l, h) .air = g, .air_ms = t, .air_low = l, .air_high = h
#define METAL(g, f, t, l) .metal = g, .metal_hz = f, .metal_ms = t, .metal_low = l
static const Groove grooves[NUM_GROOVES] = {
    { "SON CLAVE", 4, 80, 140, "X..x..x.-.x.x.-.", -9.3f, { BODY(2350, 110, .8f), SECOND(1.52f, 60, .2f), CLICK(.3f, 5200, 2) }, { 0 } },
    { "RUMBA CLAVE", 4, 80, 140, "X..x-..x..x.x.-.", -9.7f, { BODY(2050, 130, .8f), SECOND(1.47f, 70, .25f), CLICK(.3f, 4600, 2) }, { 0 } },
    { "BOSSA NOVA", 4, 60, 160, "X.-x..x.-.x..x-.", -5.0f, { BODY(980, 55, .8f), SECOND(1.71f, 35, .45f), CLICK(.5f, 4200, 2) }, { 0 } },
    { "SAMBA SURDO", 4, 90, 140, "o.-.O.-xo.-.O.-x", -3.2f, { BODY(118, 90, .7f), SECOND(1.6f, 60, .3f), CLICK(.8f, 2200, 5) },
        { BODY(74, 420, .95f), SWEEP(1.35f, 40), SECOND(1.6f, 160, .3f), THIRD(2.9f, 60, .15f), CLICK(.7f, 1900, 5) } },
    { "TAMBORIM", 4, 90, 140, "X.x.xx.x-x.x.xx.", -6.4f, { BODY(720, 85, .8f), SWEEP(1.12f, 12), SECOND(1.59f, 50, .45f), THIRD(2.3f, 30, .25f), CLICK(.5f, 3800, 2) }, { 0 } },
    { "BAIAO", 4, 90, 130, "O..o-.x.O..o-.x.", -3.1f, { BODY(240, 70, .6f), SECOND(1.8f, 50, .4f), AIR(.5f, 40, 1800, 8000), CLICK(.4f, 3000, 2) },
        { BODY(82, 260, .95f), SWEEP(1.5f, 30), SECOND(1.7f, 90, .3f), CLICK(.3f, 1400, 4) } },
    { "CUMBIA", 4, 80, 115, "O.xxO.xxO.xxO.xx", 3.0f, { AIR(1, 45, 2600, 8500), .air_in = 3, .air_q = 1.2f, .dust = 5200, CLICK(.45f, 4200, 2) },
        { AIR(1, 150, 2200, 7800), .air_in = 10, .air_q = 1.2f, .dust = 2600, CLICK(.5f, 3200, 3) } },
    { "DEMBOW", 4, 80, 115, "O..x-.x.O..x-.x.", -4.2f, { BODY(310, 60, .6f), SECOND(1.7f, 40, .4f), AIR(.6f, 70, 1600, 9000), CLICK(.4f, 3400, 2) },
        { BODY(68, 200, .95f), SWEEP(3, 30), CLICK(.3f, 1800, 3), .drive = 1.6f } },
    { "ONE DROP", 4, 60, 95, "-.x.-.x.O.x.-.x.", -6.4f, { AIR(.9f, 40, 6500, 14000), METAL(.35f, 420, 30, 7000) },
        { BODY(640, 90, .8f), SECOND(1.66f, 60, .5f), CLICK(.7f, 3600, 3), .tail = .15f, .tail_ms = 260, .tail_low = 700, .tail_high = 4000, .tail_wait = 12, .tail_in = 6 } },
    { "SWING", 3, 100, 220, "x..X.xx..X.x", 0.9f, { METAL(.5f, 380, 420, 4800), .metal_wide = 1.2f, BODY(3100, 330, .10f), SECOND(1.52f, 260, .08f), CLICK(.7f, 5200, 4) }, { 0 } },
    { "SHUFFLE", 3, 80, 150, "x.xX.xx.xX.x", 4.3f, { METAL(.9f, 420, 60, 6000), AIR(.4f, 50, 7000, 15000), CLICK(.3f, 6000, 2) }, { 0 } },
    { "SECOND LINE", 4, 85, 130, "X..x-.x.-.xxX.-.", -4.3f, { BODY(205, 80, .6f), SECOND(1.6f, 60, .4f), AIR(.7f, 95, 1700, 9500), CLICK(.4f, 3000, 2) }, { 0 } },
    { "STANDARD BELL", 3, 90, 150, "X.x.xx.x.x.x", -10.6f, { BODY(860, 240, .5f), .shape = 3, SECOND(1.51f, 190, .45f), THIRD(2.74f, 110, .25f), CLICK(.4f, 4800, 2) }, { 0 } },
    { "GAHU BELL", 4, 90, 140, "O..x..x.-.x.-.x.", -10.2f, { BODY(1120, 200, .5f), .shape = 3, SECOND(1.49f, 160, .45f), THIRD(2.81f, 90, .25f), CLICK(.4f, 5200, 2) },
        { BODY(745, 260, .5f), .shape = 3, SECOND(1.49f, 210, .45f), THIRD(2.81f, 110, .2f), CLICK(.35f, 4200, 2) } },
    { "MAQSUM", 4, 80, 130, "O.x.-.x.O.-.x.-.", -6.3f, { BODY(610, 110, .7f), SECOND(1.58f, 80, .5f), THIRD(2.31f, 50, .3f), CLICK(.5f, 4600, 2) },
        { BODY(108, 330, .95f), SWEEP(1.3f, 25), SECOND(2.1f, 90, .3f), CLICK(.3f, 1700, 3) } },
    { "MALFUF", 4, 80, 140, "O..x..x.O..x..x.", -5.9f, { BODY(680, 95, .7f), SECOND(1.61f, 70, .5f), THIRD(2.4f, 40, .3f), CLICK(.5f, 5000, 2) },
        { BODY(118, 280, .95f), SWEEP(1.3f, 25), SECOND(2.1f, 80, .3f), CLICK(.3f, 1700, 3) } },
    { "BULERIA", 3, 70, 130, "X--x--X-X-X-", -3.1f, { AIR(1, 70, 900, 7500), .air_q = 1.5f, .claps = 1, .clap_ms = 7, BODY(950, 25, .3f), CLICK(.4f, 2600, 3) }, { 0 } },
    { "KEHERWA", 4, 70, 130, "O.x.X.x.x.-.o.x.", -9.4f, { BODY(415, 260, .7f), SECOND(2.01f, 180, .4f), THIRD(3.02f, 110, .25f), CLICK(.45f, 4300, 2) },
        { BODY(92, 420, .95f), SWEEP(.8f, 90), SECOND(2, 120, .25f), CLICK(.25f, 1500, 3) } },
    { "DADRA", 3, 60, 130, "OxxoxxOxxoxx", -7.4f, { BODY(370, 230, .7f), SECOND(2.01f, 160, .4f), THIRD(3.02f, 100, .25f), CLICK(.45f, 4000, 2) },
        { BODY(86, 400, .95f), SWEEP(.8f, 90), SECOND(2, 120, .25f), CLICK(.25f, 1500, 3) } },
};

typedef struct { float g, k, a1, a2, a3, s1, s2; } Filter;
typedef struct {
    const Drum* d; int left, clap, clap_count, clap_long, wait; uint32_t seed;
    float gain, pitch, attack, depth, drive_down, shape_down;
    float sweep, body, two, three, metal, air, air_up, tail, tail_up, click, grain;    // how loud each part still is
    float f_sweep, f_body, f_two, f_three, f_metal, f_air, f_clap, f_tail, f_click;     // what they lose in each sample
    float p1, p2, p3, pc, pm[6], step[6], low1, low2, pole;
    Filter one, other, third;
} Hand;
static struct {
    Hand hand[HANDS]; int row, wanted; float talk, tone, dirt, human, held;
    double at, origin; float each; long long last;            // where we are, in clocks; clocks in one sample; the step played last
    float busy, lift; int part; int began; long long began_at; int song, next_is_one, steady, freely, owed, greets, event, fresh; float mouth;
    uint8_t keys[128]; int down; float velocity, half_tones, rest;
    uint32_t now, told[6]; int heard; double number;           // the last six clocks
} S;

static float fall(float ms)                         // what is left after one sample, 40 dB down in ms. A tiny fault here would grow with each sample
{
    if (ms <= 0) return 0;
    const float x = -4605.1702f / (ms * RATE); return 1 + x * (1 + x * (0.5f + x * (0.1666667f + x * 0.0416667f)));
}
static void set_filter(Filter* f, float hz, float q)
{
    f->g = tangent(3.1415927f * clamp(hz, 10, 11000) / RATE); f->k = 1 / larger(0.3f, q);
    f->a1 = 1 / (1 + f->g * (f->g + f->k)); f->a2 = f->g * f->a1; f->a3 = f->g * f->a2;
}
static inline float high_of(Filter* f, float in)
{
    const float v = in - f->s2, band = f->a1 * f->s1 + f->a2 * v, low = f->s2 + f->a2 * f->s1 + f->a3 * v;
    f->s1 = 2 * band - f->s1; f->s2 = 2 * low - f->s2; return in - f->k * band - low;
}
static float root(float x) { float y = x > 1 ? x : 1; for (int i = 0; i < 8; ++i) y = 0.5f * (y + x / y); return y; }

static float luck(long long n, uint32_t of);
static void strike(const Drum* d, float loud, int touch, float db, long long n)
{
    Hand* h = &S.hand[0]; for (int i = 1; i < HANDS; ++i) if (S.hand[i].left < h->left) h = &S.hand[i];
    static const float ratios[6] = { 1, 1.3420f, 1.4871f, 1.7893f, 2.1379f, 2.6651f }; 
    // SIZE: around the middle it is the metronome's DARK and BRIGHT. Towards the ends it grows much more: a giant's drum is long and deep, a baby's is a short toy.
    const float far = clamp((size_of(S.tone) - 0.5f) * 2, 0, 1), way = S.tone < 0 ? -1 : 1, broken = clamp(S.dirt * 1.8f - 0.8f, 0, 1);
    const float time = (touch ? 0.76f : 1) * (way < 0 ? 1 + 0.9f * far : 1 - 0.45f * far);
    *h = (Hand) { .d = d, .seed = 0x75a3e119u, .sweep = 1, .body = 1, .two = 1, .three = 1, .metal = 1, .air = 1, .tail = 1, .click = 1, .pc = 0.25f };
    h->gain = loud * S.velocity * power2(db * 0.1660964f - S.tone * 0.25f + (way > 0 ? 0.3f : 0.12f) * far); h->pitch = power2((S.tone * 7 + way * far * 9 + S.half_tones + S.lift + S.human * (luck(n, 3) - 0.5f) * 0.5f + (float) (int) (broken * (luck(n, 4) * 15 - 7))) / 12);   // a broken toy hits the wrong drum
    if (d->hz > 0 && d->hz * h->pitch < 44) h->pitch = d->hz < 44 ? 1 : 44 / d->hz;                 // nothing below what a loudspeaker can play
    if (S.human > 0) h->seed ^= (uint32_t) (n + 7) * 7919u;
    h->attack = 0.55f + 0.45f * loud; h->depth = d->sweep > 0 ? d->sweep - 1 : 0;
    h->drive_down = d->drive > 0 ? 1 / soft(d->drive) : 1; h->shape_down = d->shape > 0 ? 1 / soft(d->shape) : 1;
    h->f_sweep = fall(d->sweep_ms); h->f_body = fall(d->ms * time); h->f_two = fall(d->ms2 * time); h->f_three = fall(d->ms3 * time);
    h->f_metal = fall(d->metal_ms * time); h->f_air = fall(d->air_ms * time); h->f_clap = fall(d->clap_ms * 1.1f); h->f_tail = fall(d->tail_ms * time); h->f_click = fall(d->click_ms);
    h->clap = (int) d->claps; h->clap_long = (int) (d->clap_ms * 0.001f * RATE); h->wait = (int) (d->tail_wait * 0.001f * RATE);
    const float by = root(h->pitch), hiss = (d->air > 0 ? d->air_high : d->tail_high) * by;
    for (int i = 0; i < 6; ++i) { h->step[i] = larger(0, d->metal_hz * (1 + (ratios[i] - 1) * (d->metal_wide > 0 ? d->metal_wide : 1)) / RATE * h->pitch); h->pm[i] = 0.17f * (float) i; }
    if (d->air > 0) set_filter(&h->one, d->air_low * by, d->air_q > 0 ? d->air_q : 0.7f);
    if (d->tail > 0) set_filter(&h->one, d->tail_low * by, 0.7f);
    if (d->metal > 0) { set_filter(&h->other, d->metal_low * by, 0.8f); set_filter(&h->third, d->metal_low * 0.8f * by, 0.7f); }
    h->pole = 1 - power2(-9.0647203f * clamp(hiss, 0, 0.46f * RATE) / RATE);
    float most = larger(larger(d->ms * time, larger(d->ms2, d->ms3) * time), larger(d->metal_ms * time, d->claps * d->clap_ms + d->air_ms * time + d->air_in));
    most = larger(most, d->tail_wait + d->tail_in + d->tail_ms * time); h->left = (int) (clamp(most * 1.35f, 20, 8000) * 0.001f * RATE);
}
static inline float hiss_of(Hand* h) { uint32_t s = h->seed; s ^= s << 13; s ^= s >> 17; s ^= s << 5; h->seed = s; return (float) (int32_t) s * 4.6566129e-10f; }
static inline float on(float p, float d) { p += d; return p >= 1 ? p - 1 : p; }
static inline float pulse(float p, float d)
{
    const int second = p >= 0.5f; const float half = second ? p - 0.5f : p; float v = 1;
    if (half < d) { const float t = half / d; v = t + t - t * t; } else if (half > 0.5f - d) { const float t = (half - 0.5f) / d; v = -t - t - t * t; }
    return second ? -v : v;
}
// Each part goes through the whole piece on its own: that is much less work for a small machine than all of them in turn.
static void ring(Hand* h, float* out, int count)
{
    static float sum[128]; const Drum* d = h->d; for (int i = 0; i < count; ++i) sum[i] = 0;
    if (d->gain > 0 && h->body > SILENT)
    {
        const float base = d->hz * h->pitch / RATE; float p1 = h->p1, p2 = h->p2, p3 = h->p3, l = h->body, l2 = h->two, l3 = h->three, sweep = h->sweep;
        for (int i = 0; i < count; ++i)
        {
            const float step = base * (1 + h->depth * sweep); sweep *= h->f_sweep; p1 = on(p1, step);
            float x = sine(p1); if (d->shape > 0) x = soft(x * d->shape) * h->shape_down;
            x *= l * d->gain; l *= h->f_body;
            if (l2 > SILENT && d->gain2 > 0) { p2 += step * d->at2; p2 -= (float) (int) p2; float y = sine(p2); if (d->shape > 0) y = soft(y * d->shape) * h->shape_down; x += y * l2 * d->gain2; l2 *= h->f_two; }
            if (l3 > SILENT && d->gain3 > 0) { p3 += step * d->at3; p3 -= (float) (int) p3; float y = sine(p3); if (d->shape > 0) y = soft(y * d->shape) * h->shape_down; x += y * l3 * d->gain3; l3 *= h->f_three; }
            sum[i] = d->drive > 0 ? soft(x * d->drive) * h->drive_down : x;
        }
        h->p1 = p1; h->p2 = p2; h->p3 = p3; h->body = l; h->two = l2; h->three = l3; h->sweep = sweep;
    }
    if (d->metal > 0 && h->metal > SILENT)
    {
        static float six[128]; for (int i = 0; i < count; ++i) six[i] = 0;
        for (int k = 0; k < 6; ++k) { float p = h->pm[k]; const float s = h->step[k]; for (int i = 0; i < count; ++i) { p = on(p, s); six[i] += pulse(p, s); } h->pm[k] = p; }
        for (int i = 0; i < count; ++i) { sum[i] += high_of(&h->third, high_of(&h->other, six[i] * 0.17f)) * h->metal * d->metal; h->metal *= h->f_metal; }
    }
    if (d->air > 0 && (h->air > SILENT || h->clap > 0))
    {
        const float up = d->air_in > 0 ? 1000 / (d->air_in * RATE) : 1, much = d->dust * 65536 / RATE; if (d->air_in <= 0) h->air_up = h->air_up > 0 ? 1 : 0;
        for (int i = 0; i < count; ++i)
        {
            float n = hiss_of(h); if (much > 0) { if ((float) (h->seed & 0xffff) < much) h->grain = 1; n *= h->grain; h->grain *= 0.9166f; }
            h->low1 += h->pole * (high_of(&h->one, n) - h->low1); h->low2 += h->pole * (h->low1 - h->low2);
            sum[i] += h->low2 * h->air * h->air_up * d->air; h->air_up = h->air_up + up > 1 ? 1 : h->air_up + up;
            if (h->clap > 0) { h->air *= h->f_clap; if (++h->clap_count >= h->clap_long) { h->clap_count = 0; --h->clap; h->air = 1; } } else h->air *= h->f_air;
        }
    }
    if (d->tail > 0 && h->tail > SILENT)
    {
        const float up = 1000 / (d->tail_in * RATE);
        for (int i = 0; i < count; ++i)
        {
            if (h->wait > 0) { --h->wait; continue; }
            h->low1 += h->pole * (high_of(&h->one, hiss_of(h)) - h->low1); h->low2 += h->pole * (h->low1 - h->low2); sum[i] += h->low2 * h->tail * h->tail_up * d->tail;
            h->tail_up = h->tail_up + up > 1 ? 1 : h->tail_up + up; if (h->tail_up >= 1) h->tail *= h->f_tail;
        }
    }
    if (d->click > 0) for (int i = 0; i < count && h->click > SILENT; ++i) { sum[i] += sine(h->pc) * h->click * d->click * h->attack; h->pc = on(h->pc, d->click_hz / RATE); h->click *= h->f_click; }
    for (int i = 0; i < count && h->left > 0; ++i, --h->left) out[i] += sum[i] * h->gain * (h->left < 441 ? (float) h->left / 441 : 1);
}

// ---- when ------------------------------------------------------------------------------------------------------------
static int playing(void) { return S.down > 0 || S.owed || S.rest > 0 || (S.steady && (S.song || S.freely)); }
static double place(void) { return (S.at - S.origin) * grooves[S.row].per_beat / 24; }           // in steps
static long long whole(double x) { long long n = (long long) x; return (double) n > x ? n - 1 : n; }
// ROBOT all the way down: a person plays. Beats stay where they are, what lies between comes a little late and never twice the same.
static float luck(long long n, uint32_t of) { uint32_t h = ((uint32_t) n + of * 977u) * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return (float) (h >> 8) / 16777216; }
static float lag(long long n)                       // in steps
{
    const int per = grooves[S.row].per_beat; if (S.human <= 0 || n % per == 0) return 0;
    return S.human * ((per == 4 && (n & 1) ? 0.13f : 0) + 0.06f * luck(n, 1));
}
static void begin(void)                             // somebody wants a beat, and nothing plays yet
{
    if (! S.song) S.origin = S.at;                  // alone: it starts under the finger
    S.greets = S.song;
    const double p = place() + 1e-6; const long long n = whole(p);
    const float late = (float) (p - (double) n) * 24 / (grooves[S.row].per_beat * S.each * RATE);  // seconds since this step began
    S.last = late < 0.025f ? n - 1 : n;             // a step that has just begun is still played, an older one is left out
}
void beat_key(int note, float velocity, float half_tones, int with_others)
{
    const int rests = ! playing(); if (S.keys[note & 127] < 100) { ++S.keys[note & 127]; ++S.down; }                 // two fingers may hold the same key
    S.held = velocity; S.half_tones = half_tones; if (rests) begin();
    S.owed = 1; S.rest = with_others ? 12 : S.song ? 2 : 0;    // clocks he plays on after the last key: with the band short notes must not stop him, and a loop that starts again leaves no hole
}
void beat_key_up(int note) { if (S.keys[note & 127]) { --S.keys[note & 127]; --S.down; } if (S.down == 0) S.busy = S.lift = 0; }
void beat_slide(float busy, float half_tones) { S.busy = clamp(busy, -1, 1); S.lift = half_tones; }
void beat_keys_up(void) { S.busy = S.lift = 0; for (int i = 0; i < 128; ++i) S.keys[i] = 0; S.down = 0; S.owed = 0; S.rest = 0; }
int beat_plays_on(void) { return S.steady; }
void beat_wants(int on) { S.steady = on; S.freely = 0; if (on) S.held = 0.86f; }
int beat_steady(void)
{
    if (S.steady && (S.song || S.freely)) { S.steady = S.freely = 0; return 0; }
    const int rests = ! playing(); S.steady = 1; S.freely = ! S.song; S.held = 0.86f; S.half_tones = 0; if (rests) begin(); return 1;
}
// A clock is told at the beginning of a piece of 128 samples, though it belongs somewhere inside of it. So we do not follow
// each one: our own count runs on and leans towards them.
void beat_clock(int status)
{
    if (status == 0xfa) { S.next_is_one = 1; S.song = 1; S.freely = 0; return; }
    if (status == 0xfc) { S.song = S.freely = 0; S.owed = 0; S.rest = 0; return; }
    // Much faster or slower than before: the last six tell it at once.
    const uint32_t six = S.now - S.told[S.heard % 6]; S.told[S.heard % 6] = S.now;
    if (++S.heard > 6 && six > 1200 && six < 6 * 3700) { const float each = 6 / (float) six; if (size_of(each / S.each - 1) > 0.08f) S.each = each; }
    if (S.next_is_one)
    {
        const int bar = 4 * grooves[S.row].per_beat; const double p = place(); const long long n = whole(p), in = (n % bar + bar) % bar;
        const int struck = playing() && in == 0 && p - (double) n < 0.3 && S.last >= n;    // he was there already
        S.next_is_one = 0; S.at = S.origin = S.number = 0; S.last = struck ? 0 : -1; S.fresh = 8; return;
    }
    const double here = S.at + 64 * S.each; S.number += 1;
    if (here - S.number > 3 || S.number - here > 3) S.number = (double) whole(here + 0.5);  // clocks were away for a while
    const double e = S.number - here;
    S.at += e * (S.fresh > 0 ? 0.6 : 0.2); if (S.fresh > 0) { --S.fresh; return; }          // right after a start: quickly to the right place
    S.each = clamp(S.each * (float) (1 + e * 0.02), 24.0f / 88200, 24.0f / 7000);
}
int beat_soon(float seconds)
{
    if (! playing()) return 0;
    const int per = grooves[S.row].per_beat, bar = 4 * per; const double p = place(); const long long n = whole(p + 1e-6) + 1;
    if (p + (double) (seconds * RATE * S.each * (float) per / 24) < (double) n + lag(n)) return 0;
    const char c = grooves[S.row].steps[(n % bar + bar) % bar]; return c == 'O' ? 2 : c == 'X' ? 1 : 0;
}
float beat_quarter(void) { return 24 / S.each; }
static void step_now(long long n)
{
    const Groove* g = &grooves[S.row]; const int bar = 4 * g->per_beat, at = (int) ((n % bar + bar) % bar); char c = g->steps[at];
    const float babble = clamp((S.talk - 0.88f) / 0.12f, 0, 1); const int late = at >= bar - g->per_beat, fourth = (((n - at) / bar) & 3) == 3;
    if (c == '.' && babble > 0 && at >= bar - g->per_beat - 1) c = ',';        // babbling: small touches lead into the next bar
    const int low = c == 'O' || c == 'o', touch = c == '-' || c == ',';
    float loud = c == 'X' || c == 'O' ? 1 : c == 'x' || c == 'o' ? 0.62f : c == '-' ? 0.24f : c == ',' ? 0.28f * babble : 0;
    // TALK: first only what carries the rhythm, then the strokes between come up, then the soft touches, at last a fill in every fourth bar.
    if (c == '-') loud *= clamp((S.talk - 0.4f) / 0.3f, 0, 1);
    if (c == 'x') loud *= clamp((S.talk - 0.06f) / 0.36f, 0, 1);
    if (babble > 0.6f && late && fourth && loud < 0.62f) loud = 0.36f + 0.3f * (float) (at - bar + g->per_beat) / (float) g->per_beat;
    if (S.busy < -0.12f && loud < 0.7f) loud *= clamp(1.15f + S.busy * 2, 0, 1);                 // the finger went left: he leaves strokes out, at last all but the first
    if (S.busy < -0.75f && at != 0) loud = 0;
    if (loud < 0.03f) loud = 0;
    loud *= 1 - S.human * luck(n, 2) * (loud > 0.7f ? 0.12f : 0.38f);
    if (loud <= 0 && S.greets) loud = 0.45f;       // somebody came in the middle of a bar: a soft touch says "I am here"
    if (loud <= 0) return;
    S.greets = 0;
    S.velocity = S.held; strike(low ? &g->low : &g->high, loud, touch, g->db, n);
    if (! touch) { S.event = (low ? 2 : 1) + (loud > 0.7f ? 4 : 0); S.mouth = larger(S.mouth, loud); S.owed = 0; }
}
int beat_render(float* out, int frames)               // 0: all of it is nothing
{
    int sounds = 0;
    for (int i = 0; i < frames; ++i) out[i] = 0;
    if (S.wanted != S.row) { S.row = S.wanted; S.last = whole(place() + 1e-6); }
    for (int from = 0; from < frames;)
    {
        // Up to the next step in one go.
        const double p = place() + 1e-6; long long n = whole(p); double next = (double) (n + 1) + lag(n + 1); if (p < (double) n + lag(n)) { next = (double) n + lag(n); --n; } int count = frames - from;
        if (playing() && n > S.last) { step_now(n); S.began = 1; S.began_at = n; }
        S.last = n > S.last || n < S.last - 2 ? n : S.last;
        // The finger went right: he rolls between the steps, two and then four strokes to each, louder towards the next one.
        const int parts = S.busy > 0.6f ? 4 : S.busy > 0.2f ? 2 : 0;
        if (parts > 0)
        {
            const double in = p - (double) n; const int part = clamp((float) (in * parts + 1e-6), 0, (float) (parts - 1)) >= 1 ? (int) (in * parts + 1e-6) : 0;
            if (part != S.part && part > 0 && playing()) { const Groove* g = &grooves[S.row]; S.velocity = S.held; strike(&g->high, (0.26f + 0.3f * S.busy) * (0.7f + 0.3f * (float) part / (float) parts), 1, g->db, n * 4 + part); S.event = 1; S.mouth = larger(S.mouth, 0.5f); }
            S.part = part; const double then = (double) n + (double) (part + 1) / parts; if (then < next && then > p) next = then;
        }
        const double each = S.each * grooves[S.row].per_beat / 24, to = (next - p) / each; if (to < count) count = (int) to + 1;
        for (int h = 0; h < HANDS; ++h) if (S.hand[h].left > 0 && (sounds = 1)) for (int k = 0; k < count; k += 128) ring(&S.hand[h], out + from + k, count - k > 128 ? 128 : count - k);
        S.at += count * (double) S.each; from += count;
        if (S.down == 0 && S.rest > 0) S.rest -= (float) count * S.each;
    }
    S.now += (uint32_t) frames; S.mouth = S.mouth < 1e-9f ? 0 : S.mouth * 0.97f; if (S.dirt <= 0) return sounds;
    static float kept, count; if (kept != 0) sounds = 1; const float often = 1 - 0.8f * S.dirt, steps = 120 * power2(-3.7f * S.dirt);     // a toy that is nearly empty
    for (int i = 0; i < frames; ++i) { count += often; if (count >= 1) { count -= 1; const float x = out[i] * steps; kept = (float) (int) (x + (x < 0 ? -0.5f : 0.5f)) / steps; } out[i] = mix(out[i], kept, larger(0.4f, S.dirt)); }
    return sounds;
}
void beat_start(void) { S.each = 24.0f * 2 / RATE; S.last = -1; S.talk = 0.85f; S.held = 0.86f; }
void beat_groove(int row) { S.wanted = row; }
const char* beat_name(int row) { return grooves[row].name; }
int beat_fits(int row) { const float bpm = 60 * RATE * S.each / 24; return bpm >= grooves[row].slowest && bpm <= grooves[row].fastest; }
void beat_knobs(float talk, float tone, float dirt, float human) { S.human = human; S.talk = talk; S.tone = tone; S.dirt = dirt; }
int beat_event(void) { const int e = S.event; S.event = 0; return e; }
int beat_step(char* kind, int* at, int* bar)
{
    if (! S.began) return 0;
    const int all = 4 * grooves[S.row].per_beat; S.began = 0; *at = (int) ((S.began_at % all + all) % all); *bar = (int) (((S.began_at - *at) / all) & 63); *kind = grooves[S.row].steps[*at]; return 1;
}
int beat_per(void) { return grooves[S.row].per_beat; }
int beat_runs(void) { return playing(); }
int beat_drums_on(void) { return S.steady && (S.song || S.freely); }
int beat_has_low(void) { return grooves[S.row].low.gain > 0 || grooves[S.row].low.air > 0; }
double beat_place(void) { return (S.at - S.origin) / 24; }
float beat_mouth(void) { return S.mouth; }
int beat_look(const char** pattern, int* steps) { const Groove* g = &grooves[S.row]; *pattern = g->steps; *steps = 4 * g->per_beat; return playing() ? (int) ((S.last % *steps + *steps) % *steps) : -1; }
