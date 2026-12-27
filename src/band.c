// Copyright (c) 2026 FMM. MIT, see LICENSE. Written from zero; nothing is recorded.
//
// A singing toy: three saws, a little apart, go through four "mouth" peaks that glide from syllable to syllable. Neighbours
// among the peaks have opposite signs, or they would cancel each other and leave a thin telephone tone. Under it lies the
// plain note, so the voice stays warm. The places of the peaks are rounded values as phonetics books print them. Keys that
// follow each other are sung on one breath. Only the knob ROBOT makes it rough. Badum has no voice: he plays the drums,
// see beat.c. The voices run at 22050 a second and are smoothed up.
//
// The groove leads. While Badum plays, held notes speak on his strokes, Findi hums the bass on his low drum, Effi answers in
// the gaps, everybody gives way to the kick, and the tricks begin and end on a step.
#include "band.h"
#include "beat.h"
#include "maths.h"

#define VOICES 8
#define RATE ((float) BAND_RATE)
#define PEAKS 4
#define FRAMES 64

float waves[513];

// ---- what they say ---------------------------------------------------------------------------------------------------
enum { mA, mO, mU, mE, mI, mW, mY, mB, mD, mL };
// Where the peaks lie, and how loud each is in percent.
typedef struct { int16_t at[3]; uint8_t loud[3]; } Mouth;
static const Mouth mouths[] = { { { 740, 1150, 2600 }, { 100, 58, 28 } }, { { 480, 880, 2500 }, { 100, 50, 20 } }, { { 340, 760, 2350 }, { 130, 40, 14 } },
    { { 520, 1850, 2550 }, { 100, 46, 34 } }, { { 300, 2200, 2950 }, { 128, 48, 40 } }, { { 310, 640, 2250 }, { 85, 22, 8 } }, { { 300, 2100, 2850 }, { 92, 34, 26 } },
    { { 230, 850, 2200 }, { 45, 10, 4 } }, { { 280, 1700, 2600 }, { 48, 20, 11 } }, { { 370, 1150, 2650 }, { 78, 28, 15 } } };
typedef struct { uint8_t ms10, mouth, voice, hiss; int16_t high; } Step;    // starts after ms10 / 100 s; voice and hiss in percent
typedef struct { uint8_t steps; Step step[3]; } Word;
static const Word words[] = {
    { 3, { { 0, mY, 50, 0, 0 }, { 7, mO, 100, 0, 0 }, { 22, mU, 90, 0, 0 } } },                 //  0 yo
    { 3, { { 0, mE, 30, 30, 1500 }, { 5, mE, 100, 0, 0 }, { 18, mI, 85, 0, 0 } } },             //  1 hey
    { 3, { { 0, mA, 90, 0, 0 }, { 10, mB, 0, 0, 0 }, { 17, mO, 100, 0, 0 } } },                 //  2 uh-oh
    { 3, { { 0, mY, 60, 0, 0 }, { 9, mE, 100, 0, 0 }, { 20, mA, 100, 0, 0 } } },                //  3 yeah
    { 3, { { 0, mW, 60, 0, 0 }, { 9, mA, 100, 0, 0 }, { 26, mW, 80, 0, 0 } } },                 //  4 wow
    { 3, { { 0, mD, 40, 35, 3000 }, { 3, mD, 80, 0, 0 }, { 6, mA, 100, 0, 0 } } },              //  5 da
    { 3, { { 0, mB, 60, 10, 700 }, { 3, mB, 80, 0, 0 }, { 7, mA, 100, 0, 0 } } },               //  6 ba
    { 3, { { 0, mD, 40, 35, 3000 }, { 3, mD, 80, 0, 0 }, { 7, mI, 100, 0, 0 } } },              //  7 dee
    { 3, { { 0, mD, 40, 30, 2600 }, { 3, mD, 80, 0, 0 }, { 8, mU, 100, 0, 0 } } },              //  8 doo
    { 2, { { 0, mL, 70, 0, 0 }, { 8, mA, 100, 0, 0 } } },                                       //  9 laaa
    { 2, { { 0, mU, 80, 0, 0 }, { 12, mA, 100, 0, 0 } } },                                      // 10 wah
    { 0, { { 0 } } }, { 0, { { 0 } } }, { 0, { { 0 } } },                                       // 11 boom 12 tss 13 ka: only written, Badum drums them
    { 3, { { 0, mU, 90, 0, 0 }, { 9, mI, 100, 0, 0 }, { 42, mB, 0, 0, 0 } } },                  // 14 wip
    { 2, { { 0, mB, 70, 0, 0 }, { 3, mI, 100, 0, 0 } } },                                       // 15 bee
    { 2, { { 0, mU, 100, 0, 0 }, { 8, mI, 100, 0, 0 } } },                                      // 16 oui
    { 2, { { 0, mB, 70, 0, 0 }, { 3, mU, 100, 0, 0 } } } };                                     // 17 boo
enum { UHOH = 2, BOOM = 11, TSS, KA, WIP };
// Three ways to sing. Clear: real syllables. Choir: soft and wide on open vowels. Talk box: one bright tone and a quick mouth.
typedef struct { float start, light, spread, narrow, bright, air, quick, warm, hall, loud[4]; } Feel;
typedef struct { uint8_t words[4][8]; Feel feel; } Way;
static const Way ways[NUM_WAYS] = {
    { { { 5, 0, 1, 2, 3, 4 }, { 7, 5, 6, 7, 8, 9, 6, 10 }, { 0 }, { 4, WIP, 15, 16, 17 } }, { 1, 1, 1, 0.9f, 1.15f, 0.045f, 1, 0.9f, 1, { 1, 1, 1, 1 } } },
    { { { 5, 0, 1, 2, 3, 4 }, { 4, 9, 8, 9, 10 }, { 0 }, { 4, WIP, 15, 16, 17 } }, { 0.45f, 0.75f, 2.1f, 1.1f, 0.8f, 0.10f, 0.7f, 1, 1.35f, { 1.12f, 1.13f, 1, 1.12f } } },
    { { { 5, 0, 1, 2, 3, 4 }, { 5, 10, 16, 4, 10, 3 }, { 0 }, { 4, WIP, 15, 16, 17 } }, { 1.2f, 1.15f, 0.25f, 0.62f, 1.7f, 0.012f, 1.7f, 0.75f, 0.8f, { 1.07f, 1.04f, 1, 0.98f } } } };
#define NOW (&B.feel)                               // glides from one way to the other, so a note that sounds never clicks

static const float level[4] = { 0.66f, 0.50f, 0.70f, 0.34f }, together[4] = { 0.62f, 1.0f, 0.6f, 0.42f };
#ifdef ONLY                                         // for measuring: one of them alone
#define HEARD(who) ((who) == ONLY ? 1.0f : 0.0f)
#else
#define HEARD(who) 1
#endif
static const float seat[4] = { -0.32f, 0, 0.06f, 0.36f }, to_echo[4] = { 0.5f, 0.8f, 0.04f, 1.0f }, to_room[4] = { 0.6f, 0.8f, 0.35f, 0.9f };
static const float body[4] = { 0.20f, 0.20f, 0, 0.22f }, mouth_size[4] = { 0.86f, 1, 1, 1.32f };
static const float width_hz[PEAKS] = { 80, 100, 150, 420 };         // of each peak
static const uint8_t low_note[4] = { 46, 48, 0, 57 }, high_note[4] = { 75, 86, 127, 81 };
static const uint8_t far_low[4] = { 29, 29, 0, 24 }, far_high[4] = { 115, 115, 127, 103 };      // with the octave buttons: from 22 Hz, one hears its overtones, to 3100 Hz

typedef struct {
    int8_t used, who, word, out, told;
    uint8_t note, key;                              // key: the one under the finger, note: the one it sings
    int age, wait, turn, hold, since_out, slid, spoken;   // slid, spoken: when it last went on to another key, and began this word
    uint8_t finger; int moving; float slide, shade, parked;   // which finger leads it, for how long it still slides, how far, and how open the mouth is
    int8_t bass; int life;                                       // a short bass note ends by itself after so many samples; 0: it does not
    uint8_t under[4]; int8_t unders;                // keys that are still down below the one it sings
    uint32_t seed;
    float hz, from, now_hz, velocity, env, p, q, r, b, open, wide;
    float at[PEAKS], loud[PEAKS], want[PEAKS], wanted[PEAKS], z[2 * PEAKS], g[PEAKS], a[PEAKS], k[PEAKS], level[PEAKS];
    float keep, say, hiss, round, crush, held, smooth, rise, fall, metal, rough, grain, steps, q2, skip, tilt, glide, last, hurry, front, pulse, beat, floor, breath, warm, deep, spread;
} Voice;

// Effi's hands: what he does to the others, or, with a button held, to everything.
typedef struct { float now, soft; int left, held, on, asked; } Fx;
#define ECHO 8192                                   // at 11025 a second: it is dark anyway, and memory is small
#ifdef SMALL
#define TAPE 4096
#define STOP 3.0f                                   // a tape that short has to stop sooner
typedef int16_t Room;                               // half the memory
#define TO_ROOM(x) ((int16_t) (clamp(x, -3.9f, 3.9f) * 8192))
#define OF_ROOM(x) ((float) (x) * 1.2207e-4f)
#else
#define TAPE 16384
#define STOP 2.0f
typedef float Room;
#define TO_ROOM(x) (x)
#define OF_ROOM(x) (x)
#endif
static struct { float slide, shade; } finger[16];
static struct {
    int finger; float bent[NUM_FX], loop_place;
    Voice v[VOICES];
    float knob[NUM_KNOBS], aim[NUM_KNOBS], bend;
    Feel feel; int quarter, who, way, count[4], steps;
    BandEvent events[8]; int first, events_waiting;
    int16_t echo[2][ECHO]; int echo_at, echo_long, echo_goal, half; float to_line[1], from_line[2][2];
    Room room[4][1804]; float blur[2][400], wide[512]; int room_at[4], blur_at[2], wide_at;
    float damp[4], tone[2], low, press, swirl, w1, w2, x[2][7];
    int16_t tape[TAPE]; int tape_at; Fx fx[NUM_FX]; int loop_from, loop_long, loop_at, loops; float lag, speed, deep, turn, duck, ducks, back; int stepped; float velocity, sweep[2][3], svf[2][2];
    int far;                                        // see band_range
    int alone;                                      // samples since the singer was last doubled
    int taped, looks_at;                            // empty samples on the tape in a row; which part is looked at next
    int rests;                                // nothing sounds and nothing is left in the room: no work
} B;
static const int room_long[4] = { 1117, 1361, 1559, 1801 }, blur_long[2] = { 142, 379 };

// What gets smaller and smaller ends at nothing. Numbers that are nearly nothing cost some processors a hundred times the work.
static inline float settled(float x) { return size_of(x) < 1e-15f ? 0 : x; }

static float noise(Voice* v) { v->seed = v->seed * 1664525u + 1013904223u; return (float) (int32_t) v->seed * 4.6566e-10f; }

static void set_peak(Voice* v, int i, float hz, float loud)
{
    hz = clamp(hz, 80, RATE * 0.4f);
    const float wide = larger(width_hz[i] * NOW->narrow, v->now_hz * 0.36f), k = wide / hz, g = tangent(3.141593f * hz / RATE);
    v->g[i] = g; v->k[i] = k; v->a[i] = 1 / (1 + g * (g + k));
    // As loud as asked at its peak, whatever the width; a saw gets weaker upwards, this makes up for it. Every second one upside down.
    v->level[i] = k * loud * 2.4f * clamp(hz * 0.002f, 0.6f, 7) * (i & 1 ? -1 : 1);
}

// The mouth. It glides all the time; only a real ROBOT moves it in jumps.
#define PIECE 32
static void move_mouth(Voice* v)
{
    if (v->keep < 1e-6f) v->keep = 0;                 // numbers next to nothing cost a processor many times the work
    for (int i = 0; i < 2 * PEAKS; ++i) if (size_of(v->z[i]) < 1e-12f) v->z[i] = 0;
    const float t = (float) (v->age - v->spoken) / RATE * v->hurry + v->skip, life = (float) (v->age - v->slid) / RATE, robot = B.knob[ROBOT], talk = B.knob[TALK]; const int who = v->who;
    // ROBOT: a person with breath and a swinging voice, then a straight machine (0.4), then metal, then a broken toy.
    v->rough = clamp((robot - 0.42f) / 0.58f, 0, 1);
    const float human = clamp(1 - robot / 0.42f, 0, 1), alive = clamp(1 - robot / 0.7f, 0, 1);
    v->glide = 15 + 70 * v->rough; v->breath = NOW->air * (0.6f + 0.9f * alive) + 0.10f * human;
    v->spread = 0.0042f * NOW->spread * (0.5f + 0.9f * alive);
    const Word* w = &words[v->word]; int i = 0;
    while (i + 1 < w->steps && t * 100 >= (float) w->step[i + 1].ms10) ++i;
    const Step* s = &w->step[i]; const Mouth* m = &mouths[s->mouth];
    // How it moves in pitch. All of it comes to rest on the note; a held note swings a little, as singers do.
    const float swing = sine(life * (4.6f + 0.9f * alive) + 0.1f * (float) v->key) * clamp((life - 0.3f) * 2.2f, 0, 1) * (0.35f + 1.5f * human) * (alive > 0 ? 1 : 0)
        + human * 0.16f * sine((float) v->age / RATE * 1.3f + 0.37f * (float) v->key);
    float bend = v->from * power2(-(float) (v->age - v->slid) / RATE * v->glide);
    if (who == FINDI) bend += 2.6f * power2(-t * 15) + (v->word == UHOH && t < 0.1f ? 3 : 0) + swing * 0.12f - clamp((float) v->since_out / RATE * 26, 0, 7);
    else if (who == MELO) bend += swing * 0.24f;
    else bend += -2.5f * power2(-t * 20) + (v->word == WIP ? 5 * clamp(t * 9, 0, 1) * power2(-t * 7) : 0) + swing * 0.34f;
    if (v->rough > 0 && who != EFFI) { const float whole = (float) (int) (bend + (bend < 0 ? -0.5f : 0.5f)); bend = mix(bend, whole, v->rough); }
    // The finger. It moves the voice through the pitch as a singer does, and opens or closes the mouth. No new word meanwhile.
    const float to_slide = v->finger ? finger[v->finger].slide : v->parked, to_shade = v->finger ? finger[v->finger].shade : v->shade;
    if (size_of(to_slide - v->slide) > 0.03f) v->moving = (int) (0.25f * RATE); else if (v->moving > 0) v->moving -= PIECE;
    v->slide += (to_slide - v->slide) * 0.13f; v->shade += (to_shade - v->shade) * 0.08f; if (v->moving > 0) v->floor += (1 - v->floor) * 0.02f;
    bend += v->rough > 0.2f ? (float) (int) (v->slide + (v->slide < 0 ? -0.5f : 0.5f)) : v->slide;                 // a machine slides in whole steps
    const float hz = v->now_hz = clamp(v->hz * power2((bend + B.bend) / 12), v->hz < 36 ? 20 : 32, larger(2600, v->hz * 1.1f));
    if ((v->hold -= PIECE) <= 0)
    {
        v->hold = (int) (v->rough > 0 ? RATE / mix(120, 26, v->rough) : 0);
        const float size = power2(mix(0.62f, -0.52f, B.knob[SIZE])) * mouth_size[who], much = clamp(0.08f + 1.05f * talk, 0, 1);       // from a hum to clear words
        for (int n = 0; n < 3; ++n)
        {
            const Mouth* far = &mouths[v->shade > 0 ? mA : mU]; const float by = size_of(v->shade) * 0.85f;
            v->want[n] = mix(mix((float) mouths[mO].at[n], (float) m->at[n], much), (float) far->at[n], by) * size;
            v->wanted[n] = mix(mix((float) mouths[mO].loud[n], (float) m->loud[n], much), (float) far->loud[n], by) * 0.01f * (n > 0 ? NOW->light * (who == EFFI ? 0.72f : 1) : 1);
        }
        if (s->high > 1000) { v->want[3] = (float) s->high * 1.2f; v->wanted[3] = 0.5f; } else { v->want[3] = 3900 * size; v->wanted[3] = 0.42f * v->wanted[2]; }
        v->want[0] = larger(v->want[0], hz * 0.95f);       // a singer opens the mouth for high notes
        v->want[1] = larger(v->want[1], v->want[0] * 1.35f);
        v->say = (float) s->voice * 0.01f; v->hiss = (float) s->hiss * 0.004f;
        v->open = clamp(((float) m->at[0] - 230) / 520, 0, 1) * v->say; v->wide = clamp(((float) m->at[1] - 700) / 1500, 0, 1);
    }
    const float slow = v->age == 0 ? 1 : clamp(mix(0.05f * NOW->quick * (0.4f + 0.6f * v->hurry), 0.5f, v->rough), 0, 0.6f);
    for (int n = 0; n < PEAKS; ++n)
    { v->at[n] += (v->want[n] - v->at[n]) * slow; v->loud[n] += (v->wanted[n] - v->loud[n]) * slow; set_peak(v, n, v->at[n], v->loud[n]); }
    const float tail = 0.12f + B.knob[SPACE] * 0.75f;
    v->fall = 1 / (RATE * (0.05f + tail * 0.13f)); v->metal = v->rough * 0.75f;
    v->tilt = clamp(1 - power2(-9.0647f * NOW->bright * power2(v->shade * 0.9f) * (900 + 2600 * v->velocity + 1500 * v->rough + hz * 3) / RATE), 0.2f, 0.93f);   // soft highs; a harder key sings brighter
    v->warm = NOW->warm * mix(0.35f, 1.75f, B.knob[SIZE]) * clamp(hz * 0.0105f, 0.4f, 1); v->deep = (0.12f + 1.1f * clamp(B.knob[SIZE] * 1.8f - 0.8f, 0, 1)) * clamp((hz * 0.5f - 42) * 0.045f, 0, 1);   // a giant has a second, deeper tone, but nothing rumbles below 45 Hz
    if (v->hz < 45) { v->warm *= clamp((hz - 20) * 0.04f, 0, 1); }                                    // so deep the plain note would only eat the loudness; the voice above it is what one hears
    v->grain = larger(6, (float) (int) (clamp(0.28f * RATE / hz, 0, 90) * mix(1, 0.32f, v->rough) + 0.5f)); v->steps = mix(200, 26, v->rough);
    if (v->out) v->since_out += PIECE;
}

static float saw(float p, float d)
{
#pragma clang fp reciprocal(off)
    float x = 2 * p - 1;
    if (p < d) { const float a = p / d; x -= a + a - a * a - 1; }
    else if (p > 1 - d) { const float a = (p - 1) / d; x -= a * a + a + a + 1; }
    return x;
}
static float after(float p, float d) { p += d; return p >= 1 ? p - 1 : p; }

static void sing(Voice* v, float* out, int count)
{
    if (v->life > 0 && v->age > v->life) v->out = 1;
    const float fading = 1 - 2.1f * (float) beat_per() / (float) larger(4000, (float) B.quarter);
    static const float edge[4] = { 320, 600, 0, 900 };      // above what each sang before there were real octaves: softer and softer, or it would sting
    const int who = v->who; const float gain = level[who] * v->velocity * NOW->loud[who] * HEARD(who) * (v->hz > edge[who] ? power2(-5.0f * (v->hz - edge[who]) / (v->hz + edge[who])) : 1);
    for (int n = 0; n < count;)
    {
        if (v->turn <= 0) { move_mouth(v); v->turn = PIECE; }
        int many = count - n < v->turn ? count - n : v->turn; if (v->age < 6000 && 6000 - v->age < many) many = 6000 - v->age;
        // For these few samples nothing of this changes, and what does change is kept at hand instead of in memory.
        const float d = v->now_hz / RATE, dq = d * (1 + v->spread), dq2 = d * (1 - v->spread * 0.95f), dr = d * 0.5f, tilt = v->tilt, deep = v->deep, say = v->say, hurry = v->hurry, hiss_by = v->hiss, breath = v->breath, warm = v->warm, fall = v->fall, rise = v->rise, rough = v->rough, base = v->floor;
        const float target = v->out ? 0 : v->age < 6000 ? 1 : 0.84f; const int out_now = v->out;
        float p = v->p, q = v->q, q2 = v->q2, b = v->b, r = v->r, round = v->round, env = v->env, keep = v->keep, last = v->last, pulse = v->pulse, beat = v->beat; uint32_t seed = v->seed;
        float z[2 * PEAKS]; const float g[PEAKS] = { v->g[0], v->g[1], v->g[2], v->g[3] }, k[PEAKS] = { v->k[0], v->k[1], v->k[2], v->k[3] }, a[PEAKS] = { v->a[0], v->a[1], v->a[2], v->a[3] }, loud[PEAKS] = { v->level[0], v->level[1], v->level[2], v->level[3] };
        for (int i = 0; i < 2 * PEAKS; ++i) z[i] = v->z[i];
        for (int m = 0; m < many; ++m)
        {
            p = after(p, d); q = after(q, dq); q2 = after(q2, dq2); b = after(b, d); r = after(r, dr);
            float buzz, low = round_of(b);
            if (who == MELO) { buzz = saw(p, d) * 0.5f + (saw(q, d) + saw(q2, d)) * 0.4f; low += deep * round_of(r); }
            else if (who == FINDI) { buzz = saw(p, d) * 0.75f + saw(q, d) * 0.35f - saw(after(p, 0.3f), d) * 0.3f; low += deep * round_of(r); }
            else { buzz = (saw(p, d) - saw(after(p, 0.5f), d)) * 0.55f; low += 0.3f * sine(b + b); }
            round += (buzz - round) * tilt; buzz = round;
            env += (target - env) * (out_now ? fall : target > env ? rise : 0.0002f);
            if (out_now && env < 0.0006f) { v->used = 0; v->seed = seed; return; }
            keep += (say - keep) * 0.0045f * hurry;
            seed = seed * 1664525u + 1013904223u;
            const float hiss = (float) (int32_t) seed * 4.6566e-10f, in = buzz * keep, high = in + (hiss_by + breath * keep) * hiss;
            float sum = low * keep * body[who] * warm + (hiss - last) * breath * keep * 0.10f; last = hiss;    // the plain note below, a little air above
#define PEAK(i, from) { const float z0 = z[2 * i], z1 = z[2 * i + 1], x = g[i] * (from - (k[i] + g[i]) * z0 - z1) * a[i], y = x + z0, w = g[i] * y; z[2 * i] = y + x; z[2 * i + 1] = w + w + z1; sum += y * loud[i]; }
            PEAK(0, in) PEAK(1, high) PEAK(2, high) PEAK(3, high)       // four resonances (trapezoidal state variable filter), band output
            if (rough > 0)                                // the robot: metal one octave below, and a toy's small speaker
            {
                sum *= 1 - v->metal * (0.5f - 0.5f * round_of(r));
                v->crush += d * v->grain;
                if (v->crush >= 1) { v->crush -= (float) (int) v->crush; const float s = sum * v->steps; v->held = (float) (int) (s + (s < 0 ? -0.5f : 0.5f)) / v->steps; }
                v->smooth += (v->held - v->smooth) * 0.75f;
                const float part = 0.7f * rough; sum = (sum * (1 - part) + v->smooth * part) * (1 + 0.75f * rough);
            }
            sum = sum * env * gain; if (base < 1) { pulse *= fading; beat += (pulse - beat) * 0.02f; sum *= base + (1 - base) * beat; }
            out[n + m] = sum;
        }
        v->p = p; v->q = q; v->q2 = q2; v->b = b; v->r = r; v->round = round; v->env = env; v->keep = keep; v->last = last; v->pulse = settled(pulse); v->beat = settled(beat); v->seed = seed;
        for (int i = 0; i < 2 * PEAKS; ++i) v->z[i] = z[i];
        v->age += many; v->turn -= many; n += many;
    }
}

// ---- who sings when --------------------------------------------------------------------------------------------------
static int at_home(int who, int note)
{   // the panel in its normal place sounds as it always did. Further out he really goes there, as far as it sounds good; in the band only the tune does
    const int far = (B.who == who || who == MELO) && (B.far == 2 || (B.far == 1 && (note < 53 || note > 79)));
    const int low = far ? far_low[who] : low_note[who], high = far ? far_high[who] : high_note[who];
    while (note < low) note += 12;
    while (note > high) note -= 12;
    return note;
}
static float pitch_of(int who, int note) { return 440 * power2((float) (note - 69) / 12) * (who == EFFI ? 1 : 0.5f); }   // Findi and Melo sing in the warm octave below the key
// On one breath: Melo goes on to another key without a new word.
static void slide_to(Voice* v, int key)
{
    const int note = at_home(v->who, key); const float left = v->from * power2(-(float) (v->age - v->slid) / RATE * v->glide);
    v->from = clamp((float) (v->note - note) + left, -14, 14); v->slid = v->age; v->note = (uint8_t) note; v->key = (uint8_t) key; v->hz = pitch_of(v->who, note); v->told = 0;
    // TALK: he hums on, he sings the next vowel, or he babbles the whole next syllable, all without a new breath.
    const float talk = B.aim[TALK]; if (talk < 0.3f) return;
    const uint8_t* list = ways[B.way].words[v->who]; v->word = (int8_t) list[1 + B.count[v->who]++ % list[0]]; v->spoken = v->age;
    const Word* w = &words[v->word]; v->skip = talk > 0.92f || B.way == 2 ? 0 : (float) w->step[w->steps - 1].ms10 * 0.01f;
}
static int glides(int key)                          // a second key while one is held: glide. A chord comes at once and stays a chord
{
    if (B.finger) return 0;                             // fingers that slide sing one voice each
    Voice* v = 0;
    for (int i = 0; i < VOICES; ++i) if (B.v[i].used && B.v[i].who == MELO && ! B.v[i].out) { if (v != 0) return 0; v = &B.v[i]; }
    if (v == 0 || v->age < 1300 || v->key == key) return 0;
    if (v->unders == 4) { for (int i = 0; i < 3; ++i) v->under[i] = v->under[i + 1]; v->unders = 3; }
    v->under[v->unders++] = v->key; slide_to(v, key); return 1;
}
static void let_go(int key)
{
    for (int i = 0; i < VOICES; ++i)
    {
        Voice* v = &B.v[i]; if (! v->used) continue;
        int n = 0; for (int k = 0; k < v->unders; ++k) if (v->under[k] != key) v->under[n++] = v->under[k];
        v->unders = (int8_t) n;
        if (v->key != key || v->finger != B.finger || v->out) continue;
        if (v->finger) { v->parked = finger[v->finger].slide; v->finger = 0; }                  // it rings out where it is, the finger may go on elsewhere
        if (n > 0) { --v->unders; slide_to(v, v->under[n - 1]); } else v->out = 1;
    }
}
static Voice* one(int who, int key, int note, float velocity, float wait)
{
    Voice* v = 0; int mine = 0, joined = 0; Voice* oldest = 0;
    for (int i = 0; i < VOICES; ++i)
    {
        Voice* o = &B.v[i];
        if (! o->used) { if (v == 0) v = o; continue; }
        if (o->who == who && o->age > 2200 && (! o->out || o->since_out < 2600)) joined = 1;    // the last note still sounds
        if (o->who == who && ! o->out) { ++mine; if (oldest == 0 || o->age > oldest->age) oldest = o; }
    }
    if (oldest != 0 && mine >= (who == MELO ? 4 : 2)) oldest->out = 1;
    if (v == 0) { v = &B.v[0]; for (int i = 1; i < VOICES; ++i) if (B.v[i].age > v->age) v = &B.v[i]; }
    const uint8_t* list = ways[B.way].words[who];
    static const uint8_t of_key[12] = { 0, 0, 1, 1, 2, 3, 3, 0, 0, 1, 1, 2 };   // Effi alone: each white key is one of his four tricks
    const int word = who == EFFI && B.who == EFFI ? list[1 + of_key[key % 12]] : list[1 + B.count[who]++ % list[0]];
    note = at_home(who, note);
    const uint32_t seed = v->seed;
    *v = (Voice) { 0 };
    v->used = 1; v->who = (int8_t) who; v->word = (int8_t) word; v->note = (uint8_t) note; v->key = (uint8_t) key; v->velocity = velocity;
    v->wait = (int) (wait * RATE); v->seed = seed * 69069u + 7919u * (uint32_t) (note + 128 * who) + 1;
    v->hz = pitch_of(who, note); v->finger = (uint8_t) B.finger; if (B.finger) { v->slide = finger[B.finger].slide; v->shade = finger[B.finger].shade; }
    v->p = size_of(noise(v)); v->q = size_of(noise(v)); v->q2 = size_of(noise(v)); v->env = 0.001f;
    // On one breath: a soft start without the hard beginning of the syllable, and a slide from the note before.
    static float last[4]; v->rise = (joined ? 0.0016f : 0.0042f) * NOW->start; v->skip = joined || B.aim[TALK] < 0.3f ? 0.06f : 0; v->glide = 17;
    v->from = last[who] > 0 && joined ? clamp(last[who] - (float) note, -12, 12) : who == MELO ? -1.2f : 0; last[who] = (float) note; v->pulse = v->beat = 1; v->hurry = beat_runs() ? 2.6f : 1;      // with a beat the vowel has to open on the stroke, not after it
    v->floor = who == MELO && beat_runs() ? mix(1, 0.3f, clamp(B.aim[TALK] * 1.4f - 0.35f, 0, 1)) : 1;
    return v;
}

void band_finger(int n) { B.finger = n & 15; }
static void finger_beat(int n) { if (B.who == BADUM) beat_slide(finger[n].slide / 9, finger[n].shade * 8); }
void band_slide(int n, float semitones) { finger[n & 15].slide = clamp(semitones, -48, 48); finger_beat(n & 15); }
void band_shade(int n, float shade) { finger[n & 15].shade = clamp(shade, -1, 1); finger_beat(n & 15); }
void band_note_on(int note, float velocity)
{
    if (note < 0 || note > 127) return;
    if (B.who == BADUM) { const int n = note % 12; beat_key(note, velocity, (float) (n > 6 ? n - 12 : n), 0); return; }    // C is the drum as it is, the others tune it
    if (B.who != ALL) { if (B.who != MELO || ! glides(note)) one(B.who, note, note, velocity, 0); return; }
    // The whole band: Melo sings it, Badum plays his groove to it, and with his strokes the others come in, see groove().
    B.velocity = velocity;
    beat_key(note, velocity, 0, 1);
    if (! glides(note)) one(MELO, note, note, velocity * together[MELO], 0);
}
void band_note_off(int note) { beat_key_up(note); let_go(note); if (B.finger) finger[B.finger].slide = finger[B.finger].shade = 0; }
void band_all_off(void) { beat_keys_up(); for (int i = 0; i < VOICES; ++i) { Voice* v = &B.v[i]; v->out = 1; v->unders = 0; if (v->finger) { v->parked = finger[v->finger].slide; v->finger = 0; } } for (int i = 0; i < 16; ++i) finger[i].slide = finger[i].shade = 0; B.finger = 0; }
void band_way(int way) { B.way = way; }
void band_range(int far) { B.far = far; }
void band_fx(int kind, int down) { if (kind >= 0 && kind < NUM_FX) B.fx[kind].held = down; }
float band_fx_now(int kind, float* turn) { *turn = kind == WOBBLE ? B.turn : kind == STUTTER && B.loop_long > 0 ? (float) B.loop_at / (float) B.loop_long : 1 - B.speed; return B.fx[kind].now; }
void band_restart(void) { B.steps = -1; for (int i = 0; i < 4; ++i) B.count[i] = 0; }
void band_who(int who) { if (who == B.who) return; band_all_off(); B.who = who; band_restart(); }
void band_knob(int knob, float value) { B.aim[knob] = clamp(value, 0, 1); }
void band_bend(float semitones) { B.bend = semitones; }
void band_beat(int samples)                               // the echo comes three sixteenths later
{
    int n = samples * 3 / 8; while (n > 16000) n >>= 1;   // samples: 44100 a second, the echo: 22050
    if (n > 2000) B.echo_goal = n;
    B.quarter = samples >> 1;
}
int band_event(BandEvent* e)
{
    if (B.events_waiting == 0) return 0;
    *e = B.events[B.first]; B.first = (B.first + 1) & 7; --B.events_waiting; return 1;
}
void band_lips(int who, float* open, float* wide)
{
    *open = 0; *wide = 0.5f;
    if (who == BADUM) { *open = B.who == ALL || B.who == BADUM ? beat_mouth() : 0; return; }
    for (int i = 0; i < VOICES; ++i)
    { const Voice* v = &B.v[i]; if (v->used && v->who == who && v->wait <= 0 && v->told) { const float o = v->open * v->env; if (o >= *open) { *open = o; *wide = v->wide; } } }
}
float band_place(int knob) { return B.knob[knob]; }
float band_height(int who, float* held)
{
    const Voice* v = 0; *held = 0;
    for (int i = 0; i < VOICES; ++i) { const Voice* o = &B.v[i]; if (o->used && o->who == who && ! o->out && o->told && (v == 0 || o->age < v->age)) v = o; }
    if (v == 0) return 60;
    *held = (float) (v->age + 1) / RATE; return (float) v->key + v->from * power2(-(float) (v->age - v->slid) / RATE * v->glide) + v->slide + B.bend;
}
void band_start(void)
{
    for (int i = 0; i <= 512; ++i)                        // a sine, by turning a pointer
    {
        const float x = (float) i / 512 * 6.283185f, y = x > 4.712389f ? x - 6.283185f : x > 1.570796f ? 3.141593f - x : x, q = y * y;
        waves[i] = y * (1 + q * (-0.1666667f + q * (0.00833333f + q * (-0.000198413f + q * 2.7557e-6f))));
    }
    static const float first[NUM_KNOBS] = { 0.85f, 0.45f, 0.4f, 0.4f };
    for (int i = 0; i < NUM_KNOBS; ++i) B.knob[i] = B.aim[i] = first[i];
    B.feel = ways[0].feel; B.who = ALL; B.press = 1; B.back = 1; B.echo_long = B.echo_goal = 9018; B.quarter = 12025; B.speed = 1; B.w1 = 309; B.w2 = 419;
    for (int i = 0; i < VOICES; ++i) B.v[i].seed = 12345u + 999u * (uint32_t) i;
    beat_start(); band_restart();
}

// ---- echo, room and the way out --------------------------------------------------------------------------------------
// Untouched up to 0.7, never more than 1.
static float knee(float x) { const float a = size_of(x); if (a <= 0.7f) return x; const float o = (a - 0.7f) / 0.3f, y = 0.7f + 0.3f * o / (1 + o); return x < 0 ? -y : y; }
static float wide_at(float back) { const int i = (int) back; const float f = back - (float) i; return B.wide[(B.wide_at - i) & 511] * (1 - f) + B.wide[(B.wide_at - i - 1) & 511] * f; }

// ---- with the strokes ------------------------------------------------------------------------------------------------
static const struct { uint8_t eighths; } answer[NUM_FX] = { { 2 }, { 4 }, { 1 }, { 2 } };       // each trick ends with the bar, so the one lands
static void groove(void)
{
    char c; int at, bar; B.stepped = beat_step(&c, &at, &bar); if (! B.stepped || B.who == BADUM) return;
    B.finger = 0;                                       // what the band adds by itself hangs on no finger
    const int per = beat_per(), all = 4 * per, low = c == 'O' || c == 'o', loud = c == 'O' || c == 'X', hit = low || loud || c == 'x', step = B.quarter / per; const float talk = B.aim[TALK];
    if (B.who != ALL && ! beat_plays_on()) return;
    if (c == 'O' || (c == 'X' && ! beat_has_low())) B.duck = c == 'O' ? 1 : 0.6f;
    int lowest = 128, highest = -1;
    for (int i = 0; i < VOICES; ++i)
    {
        Voice* v = &B.v[i]; if (! v->used || v->out || v->wait > 0 || v->who == EFFI || v->life > 0) continue;
        if (v->who == MELO) { if (v->key < lowest) lowest = v->key; if (v->key > highest) highest = v->key; }
        // A held note says its next syllable on the stroke. TALK: hum, the loud strokes, all strokes, the soft touches too.
        if (talk < 0.3f || ! (loud || (hit && talk > 0.55f) || (c == '-' && talk > 0.92f))) continue;
        if (v->age - v->spoken < step * 9 / 10 || v->age - v->slid < step * 14 / 5 || v->moving > 0) continue;     // a key has just said something here; a melody is left alone, a held chord speaks
        const uint8_t* list = ways[B.way].words[v->who]; v->word = (int8_t) list[1 + B.count[v->who]++ % list[0]]; v->spoken = v->age; v->skip = 0; v->told = 0; v->hurry = 2.6f;
        v->pulse = loud ? 1 : hit ? 0.72f : 0.45f; v->floor = mix(1, 0.22f, clamp(talk * 1.4f - 0.35f, 0, 1));
    }
    if (B.who != ALL || lowest > 127) return;
    // Findi: the bass, one with the low drum; it jumps up an octave at the end of every second bar. Every fourth bar he shouts.
    const int shout = (bar & 3) == 3 && at == all - per - per / 2 && talk >= 0.3f;
    if (shout) one(FINDI, lowest, lowest, B.velocity * together[FINDI] * 1.5f, 0)->life = step * 5 / 2;      // right after it Effi catches the shout in his stutter
    else if (beat_has_low() ? low : c == 'X')
    {
        int note = 52 + (lowest + 8) % 12;                 // E to D sharp: above the kick, so the two do not blur
        if ((bar & 1) && at > all / 2) note += 12;
        Voice* v = one(FINDI, lowest, note, B.velocity * (loud ? 1.9f : 1.35f), 0); v->word = bar & 1 && at > 0 ? 8 : 17; v->life = step * (loud ? 9 : 6) / 4; v->bass = 1; v->pulse = v->beat = 1; v->floor = 0.35f; v->skip = 0;
    }
    // Effi: one answer in each bar, always another trick.
    const int trick = (bar + 1) & 3, from = all - answer[trick].eighths * per / 2;      // wobble, drop, echo, stutter
    if (at == from && (talk >= 0.3f || trick == THROW)) { Voice* v = one(EFFI, highest, highest + 12, B.velocity * together[EFFI] * 0.9f, 0); v->word = (int8_t) (WIP + trick); v->life = step * 3; }
}

// ---- Effi's tricks ----------------------------------------------------------------------------------------------------
// STUTTER catches the last sixteenth and repeats it, shorter and shorter. WOBBLE is a mouth for the whole band, twice a beat.
// DROP is a tape somebody stops. ECHO throws everything into the echo. In the band he does it lightly with each word he says.
static void effi_did(int word)
{
    const int kind = word - WIP; if (kind < 0 || kind >= NUM_FX || B.who != ALL) return;
    static const float light[NUM_FX] = { 0.8f, 0.75f, 0.9f, 0.8f };
    B.fx[kind].left = B.quarter / 2 * answer[kind].eighths; B.fx[kind].soft = light[kind];
}
static float tape_at(float back) { const int i = (int) back; const float f = back - (float) i; return ((float) B.tape[(B.tape_at - 1 - i) & (TAPE - 1)] * (1 - f) + (float) B.tape[(B.tape_at - 2 - i) & (TAPE - 1)] * f) * 4.8828e-5f; }
static int tricks(float* left, float* right, const float* drums, float* dry, float* thrown, int count)
{
    float want[NUM_FX]; int any = 0; const int drums_silent = B.who != ALL && B.who != BADUM && ! beat_plays_on();
    for (int k = 0; k < NUM_FX; ++k)
    {
        Fx* f = &B.fx[k]; int key = 0; float by = 0; if (B.who == EFFI) for (int i = 0; i < VOICES; ++i) if (B.v[i].used && ! B.v[i].out && B.v[i].told && B.v[i].word == WIP + k) { key = 1; by = clamp(B.v[i].slide / 12, -1, 1); }
        B.bent[k] += (by - B.bent[k]) * 0.3f;
        const int asks = f->held || key; if (asks) f->asked = 1;             // also a short tap counts
        if (! beat_runs() || drums_silent) { f->on = asks; f->asked = 0; } else if (B.stepped) { f->on = asks || f->asked; f->asked = 0; }     // begin and end with a step
        want[k] = f->on ? 1 : f->left > 0 ? f->soft : 0; if (f->left > 0) f->left -= count;
        if (want[k] > 0 && f->now < 0.02f)          // it begins
        {
            if (k == STUTTER)
            {   // an eighth, exactly from step to step: the fullest of the last ones
                int n = B.quarter / (f->on ? 2 : 4); while (n > TAPE / 2 - 100) n >>= 1; int best = n; float most = -1;
                for (int back = n; back <= 4 * n && back < TAPE - 300; back += n) { float sum = 0; for (int i = 0; i < n; i += 7) sum += size_of((float) B.tape[(B.tape_at - back + i) & (TAPE - 1)]); if (sum > most * 1.1f) { most = sum; best = back; } }
                B.loop_long = n; B.loop_from = (B.tape_at - best) & (TAPE - 1); B.loop_at = B.loops = 0; B.loop_place = 0;
            }
            if (k == WOBBLE) B.turn = 0;
            if (k == DROP) { B.lag = 0; B.speed = 1; }
        }
        if (k == DROP) B.deep = f->on ? 1 : 0.4f;
        if (want[k] > 0 || f->now > 0.0005f) any = 1; else f->now = 0;
    }
    if (B.fx[DROP].now == 0 && want[DROP] == 0) B.speed = 1;
    if (B.rests && ! any) return 0;                   // the tape is empty and stays empty
    for (int c = 0; any && c < 2; ++c)
    {
        const float open = 0.5f + 0.5f * sine(B.turn + 0.25f + 0.07f * (float) c), g = tangent(3.141593f * 230 * power2(4.1f * open + 1.1f * B.bent[WOBBLE]) / RATE), k = 0.42f; B.sweep[c][0] = g; B.sweep[c][1] = 1 / (1 + g * (g + k)); B.sweep[c][2] = k;
    }
    const float stopping = larger(STOP > 2.5f ? STOP / RATE : 0, 1 / (1.0f * larger(6000, (float) B.quarter)));      // the tape takes a beat to stop
    static int plain; if (! any)
    {
        int at = B.tape_at, some = 0; for (int i = 0; i < count; ++i) { const int y = (int) (clamp((left[i] + right[i]) * 0.5f + (drums[2 * i] + drums[2 * i + 1]) * 0.5f, -1.59f, 1.59f) * 20480); some |= y; B.tape[at] = (int16_t) y; at = (at + 1) & (TAPE - 1); }
        B.tape_at = at; B.taped = some ? 0 : B.taped < TAPE ? B.taped + count : TAPE; if (! plain) for (int i = 0; i < FRAMES; ++i) { dry[i] = 1; thrown[i] = 0; } plain = 1; return 0;
    }
    plain = 0; B.taped = 0;
    for (int i = 0; i < count; ++i)
    {
        const float drum = (drums[2 * i] + drums[2 * i + 1]) * 0.5f, all = (left[i] + right[i]) * 0.5f + drum;
        if (B.fx[STUTTER].now < 0.02f && want[STUTTER] == 0) { B.tape[B.tape_at] = (int16_t) (clamp(all, -1.59f, 1.59f) * 20480); B.tape_at = (B.tape_at + 1) & (TAPE - 1); }
                for (int k = 0; k < NUM_FX; ++k) B.fx[k].now += (want[k] - B.fx[k].now) * (want[k] > B.fx[k].now ? 0.012f : 0.004f);
        float l = left[i] + drum, r = right[i] + drum, d = 1;
        const float s = B.fx[STUTTER].now, p = B.fx[DROP].now, w = B.fx[WOBBLE].now;
        if (s > 0.0005f && B.loop_long > 0)
        {
            const int n = B.loop_long, at = (int) B.loop_place; const float edge = clamp((float) at * 0.12f, 0, 1) * clamp((float) (n - at) * 0.01f, 0, 1), y = (float) B.tape[(B.loop_from + at) & (TAPE - 1)] * 4.8828e-5f * edge;
            B.loop_place += power2(B.bent[STUTTER]); B.loop_at = (int) B.loop_place;                   // slide: the caught sound goes up and down, faster and slower
            if (B.loop_at >= n) { B.loop_at = 0; B.loop_place = 0; if (++B.loops >= (n > B.quarter * 3 / 8 ? 2 : 4) && n > B.quarter / 14) 
                {   // half as long: keep the half that has the drum in it
                    float half[2] = { 0, 0 }; for (int j = 0; j < n; j += 7) half[j >= n / 2] += size_of((float) B.tape[(B.loop_from + j) & (TAPE - 1)]);
                    if (half[1] > half[0] * 1.2f) B.loop_from = (B.loop_from + n / 2) & (TAPE - 1);
                    B.loops = 0; B.loop_long = n / 2;
                } }
            l += (y - l) * s; r += (y - r) * s; d *= 1 - s;
        }
        if (p > 0.0005f)
        {
            B.speed = larger(B.speed - (B.deep > 0.9f ? stopping : 5.0f / RATE), 1 - B.deep); if (B.bent[DROP] > 0.03f) B.speed = 1.6f * B.bent[DROP];             // the finger turns the tape by hand
            B.lag = clamp(B.lag + 1 - B.speed, 0, TAPE - 40);
            const float y = tape_at(B.lag) * clamp(B.speed * 6, 0, 1); l += (y - l) * p; r += (y - r) * p; d *= 1 - p;
        }
        if (w > 0.0005f) for (int c = 0; c < 2; ++c)
        {
            float* z = B.svf[c]; const float g = B.sweep[c][0], a = B.sweep[c][1], x = c ? r : l, v3 = x - z[1], v1 = a * z[0] + g * a * v3, v2 = z[1] + g * v1;
            z[0] = 2 * v1 - z[0]; z[1] = 2 * v2 - z[1]; const float y = (v2 + v1 * 0.35f) * 1.15f; if (c) r += (y - r) * w; else l += (y - l) * w;
        }
        d *= 1 - w; thrown[i] = (l + r) * 0.5f * B.fx[THROW].now;
        dry[i] = d; left[i] = l - drum * d; right[i] = r - drum * d;
    }
    if (any)
    {
        if (beat_runs() && ! drums_silent) { const double p = beat_place(); const float in = (float) (p - (double) (long long) p); { const float fast = B.bent[WOBBLE] > 0.4f ? 2 : B.bent[WOBBLE] < -0.4f ? 0.5f : 1; const double at = p * fast; const float bit = (float) (at - (double) (long long) at); B.turn = ((long long) p & 3) == 3 ? bit * 4 : bit * 2; (void) in; } B.turn -= (float) (int) B.turn; if (B.turn < 0) B.turn += 1; }     // twice a beat, four times in the last one
        else { B.turn += (float) count * 2 / (float) larger(4000, (float) B.quarter); if (B.turn >= 1) B.turn -= 1; } for (int c = 0; c < 2; ++c) for (int k = 0; k < 2; ++k) if (size_of(B.svf[c][k]) < 1e-12f) B.svf[c][k] = 0; }
    return any;
}

// Is there really nothing left, in the room, the echo and on the tape? Then all of it can rest, and wakes up exactly as if it had gone on.
static int empty(const void* at, unsigned long bytes) { const uint32_t* w = at; for (unsigned long i = 0; i < bytes / 4; ++i) if (w[i] & 0x7fffffff) return 0; return 1; }
static int all_empty(void)                          // one part at each call, so no call has much to do; anything that sounds begins it anew
{
#define EMPTY(x) empty(x, sizeof(x))
    const int part = B.looks_at; if (B.taped < TAPE) return 0;
    if (part < 8) { if (! empty(B.echo[part >> 2] + (part & 3) * (ECHO / 4), sizeof B.echo / 8)) return 0; }
    else if (part < 16) { if (! empty(B.room[(part - 8) >> 1] + (part & 1) * 902, sizeof(Room) * 902)) return 0; }
    if (++B.looks_at < 17) return 0;
    return EMPTY(B.damp) && EMPTY(B.tone) && empty(&B.low, sizeof B.low) && EMPTY(B.to_line) && EMPTY(B.from_line) && EMPTY(B.x) && EMPTY(B.wide) && EMPTY(B.blur);
}
static int nothing(const Room* at, int n) { for (int i = 0; i < n; ++i) if (at[i] != 0) return 0; return 1; }
static int echo_goes_to(void) { return B.bent[THROW] > 0.03f || B.bent[THROW] < -0.03f ? (int) clamp((float) B.echo_goal * (1 - 0.45f * B.bent[THROW]), 1200, 16000) : B.echo_goal; }

#define HALF1 0.620919f
#define HALF2 -0.163379f
#define HALF3 0.058305f
#define HALF4 -0.015845f
#define B_ALONE 1.3f
#define B_TOGETHER 1.3f
void band_render(int16_t* stereo, int frames)
{
    static float left[FRAMES], right[FRAMES], echo[FRAMES], room[FRAMES], doubled[FRAMES], mine[FRAMES], drums[2 * FRAMES], effi[2][FRAMES], dry[FRAMES], thrown[FRAMES], room_for[FRAMES];
    while (frames > 0)
    {
        const int n = frames >> 1 > FRAMES ? FRAMES : frames >> 1; if (n == 0) return;
        for (int i = 0; i < NUM_KNOBS; ++i) B.knob[i] = settled(B.knob[i] + (B.aim[i] - B.knob[i]) * 0.08f);
        { float* f = (float*) &B.feel; const float* to = (const float*) &ways[B.way].feel; for (unsigned i = 0; i < sizeof(Feel) / sizeof(float); ++i) f[i] += (to[i] - f[i]) * 0.06f; }
        beat_knobs(B.knob[TALK], B.knob[SIZE] < 0.44f ? 1 - B.knob[SIZE] / 0.44f : (0.44f - B.knob[SIZE]) / 0.56f, clamp((B.knob[ROBOT] - 0.44f) / 0.56f, 0, 1), clamp(1 - B.knob[ROBOT] / 0.36f, 0, 1));
        const int drumming = beat_render(drums, 2 * n) != 0; int awake = drumming;
        const float drum = HEARD(BADUM) * (B.who == ALL ? B_TOGETHER : B.who == BADUM ? B_ALONE : beat_plays_on() ? B_TOGETHER : 0);
        groove();
        const int led = beat_runs() && (B.who == ALL || beat_plays_on());
        int choir = 0, top = -1; for (int j = 0; j < VOICES; ++j) if (B.v[j].used && B.v[j].who == MELO && ! B.v[j].out) { ++choir; if (B.v[j].key > top) top = B.v[j].key; }
        static const float share[5] = { 1, 1, 0.80f, 0.66f, 0.58f };      // a chord is wider than one note, not louder
        for (int j = 0; j < VOICES; ++j)                  // the highest note is the tune, the others stand behind it
        { Voice* v = &B.v[j]; const float to = v->who != MELO || choir < 2 || v->key == top ? 1 : share[choir > 4 ? 4 : choir]; if (v->front <= 0) v->front = to; else if (! v->out) v->front += (to - v->front) * 0.08f; }
        B.back += ((led ? 0.95f : 1) - B.back) * 0.05f;   // the groove is in front, the singers stand around it
        for (int j = 0; j < VOICES; ++j) awake |= B.v[j].used;
        if (awake) B.rests = B.looks_at = 0; else if (! B.rests && all_empty()) { B.rests = 1; for (int i = 0; i < FRAMES; ++i) left[i] = right[i] = 0; }
        const int tricked = B.rests && tricks(left, right, drums, dry, thrown, n);      // a trick wakes the tape, also in silence
        if (B.rests && ! tricked)
        {   // only what goes on by itself: the echo finds its new length, the loudness comes back up
            B.swirl += 0.55f * (float) n / RATE; if (B.swirl > 100) B.swirl -= 100;
            B.w1 = 309 + 62 * sine(B.swirl); B.w2 = 419 + 66 * sine(B.swirl * 0.83f + 0.3f);
            for (int i = 0; i < n && (B.duck != 0 || B.ducks != 0); ++i) { B.duck *= 0.99972f; B.ducks += (B.duck - B.ducks) * 0.012f; } B.duck = settled(B.duck); B.ducks = settled(B.ducks);
            const int goal = echo_goes_to(); for (int i = 0; i < n && B.echo_long != goal; ++i) if ((i & (goal == B.echo_goal ? 7 : 1)) == 0) B.echo_long += goal > B.echo_long ? 1 : -1;
            for (int i = 0; i < n; ++i) { const float before = B.press; B.press += (1 - B.press) * 0.00016f; if (B.press == before) break; }
            B.half ^= n & 1; for (int i = 0; i < 4 * n; ++i) stereo[i] = 0;
            stereo += 4 * n; frames -= 2 * n; continue;
        }
        int twice = 0; B.duck = settled(B.duck); B.ducks = settled(B.ducks);
        for (int i = 0; i < n; ++i) { B.duck *= 0.99972f; B.ducks += (B.duck - B.ducks) * 0.012f; room_for[i] = (1 - 0.42f * B.ducks) * B.back; }
        for (int i = 0; i < n; ++i) effi[0][i] = effi[1][i] = echo[i] = room[i] = doubled[i] = 0;
        if (! tricked) for (int i = 0; i < n; ++i) left[i] = right[i] = 0;
        for (int j = 0; j < VOICES; ++j)
        {
            Voice* v = &B.v[j]; if (! v->used) continue;
            if (v->wait > 0) { v->wait -= n; if (v->out && v->age == 0 && v->wait > 0 && v->who != EFFI) v->used = 0; continue; }
            if (! v->told)
            { v->told = 1; if (B.events_waiting < 8) { B.events[(B.first + B.events_waiting++) & 7] = (BandEvent) { v->who, v->bass ? -1 : v->word }; } if (v->who == EFFI) effi_did(v->word); }
            for (int i = 0; i < n; ++i) mine[i] = 0;
            const int who = v->who;
            sing(v, mine, n);
            const float s = seat[who], l = s > 0 ? 1 - s : 1, r = s < 0 ? 1 + s : 1, e = to_echo[who], o = to_room[who] * NOW->hall, w = who == MELO || who == EFFI ? 1 : 0;
            float* to_l = who == EFFI && B.who == ALL ? effi[0] : left; float* to_r = who == EFFI && B.who == ALL ? effi[1] : right;      // his own voice stays clear above his tricks
            for (int i = 0; i < n; ++i) { const float y = mine[i] * (v->bass ? 0.85f : room_for[i] * v->front); to_l[i] += y * l; to_r[i] += y * r; echo[i] += y * e; room[i] += y * o; }
            if (w > 0) { twice = 1; for (int i = 0; i < n; ++i) doubled[i] += mine[i] * (v->bass ? 0.85f : room_for[i] * v->front); }
        }
        if (drumming) for (int i = 0; i < 2 * n; ++i) drums[i] *= drum;
        if (drumming) for (int i = 0; i < n; ++i) { const float y = (drums[2 * i] + drums[2 * i + 1]) * B.knob[SPACE] * B.knob[SPACE]; echo[i] += y * 0.36f; room[i] += y * 1.6f; }
        if (tricked) B.rests = B.looks_at = 0; else tricks(left, right, drums, dry, thrown, n);
        const float throwing = B.fx[THROW].now;
        const float space = B.knob[SPACE], ring = mix(0.62f, 0.86f, space), wet = 0.08f + 0.85f * space, send = 0.5f * space;
        B.swirl += 0.55f * (float) n / RATE; if (B.swirl > 100) B.swirl -= 100;
        const float w1 = 309 + 62 * sine(B.swirl), w2 = 419 + 66 * sine(B.swirl * 0.83f + 0.3f), s1 = (w1 - B.w1) / (float) n, s2 = (w2 - B.w2) / (float) n;
        B.low = settled(B.low); for (int c = 0; c < 2; ++c) B.tone[c] = settled(B.tone[c]); for (int k = 0; k < 4; ++k) B.damp[k] = settled(B.damp[k]);
        static float back[2][FRAMES], around[2][FRAMES];
        {   // the echo, at half the speed: it is dark anyway
            const int goal = echo_goes_to(), every = goal == B.echo_goal ? 7 : 1; int at = B.echo_at, half = B.half, away = B.echo_long;
            const float keep0 = mix(0.42f, 0.9f, throwing), keep1 = mix(0.72f, 0.92f, throwing); float low = B.low, to = B.to_line[0], a0 = B.from_line[0][0], a1 = B.from_line[0][1], b0 = B.from_line[1][0], b1 = B.from_line[1][1], t0 = B.tone[0], t1 = B.tone[1]; int wrote = 0;
            for (int i = 0; i < n; ++i)
            {
                if (away != goal && (i & every) == 0) away += goal > away ? 1 : -1;   // like a tape that changes its speed
                low += (echo[i] - low) * 0.06f; const float go = (echo[i] - low) * send + thrown[i] * 0.55f; half ^= 1;
                if (half) { to = go; const int from = (at - away / 2) & (ECHO - 1); a0 = a1; a1 = (float) B.echo[0][from] * 3.05176e-5f; b0 = b1; b1 = (float) B.echo[1][from] * 3.05176e-5f; back[0][i] = a0; back[1][i] = b0; }
                else
                {
                    back[0][i] = (a0 + a1) * 0.5f; back[1][i] = (b0 + b1) * 0.5f; t0 += (b1 - t0) * 0.66f; t1 += (a1 - t1) * 0.66f;
                    const int e0 = (int) (clamp((to + go) * 0.5f + t0 * keep0, -0.99f, 0.99f) * 32767), e1 = (int) (clamp(t1 * keep1, -0.99f, 0.99f) * 32767); B.echo[0][at] = (int16_t) e0; B.echo[1][at] = (int16_t) e1; wrote |= e0 | e1;
                    at = (at + 1) & (ECHO - 1);
                }
            }
            if (wrote) B.looks_at = 0;                    // still travelling: look again from the first part
            B.echo_at = at; B.half = half; B.echo_long = away; B.low = low; B.to_line[0] = to; B.from_line[0][0] = a0; B.from_line[0][1] = a1; B.from_line[1][0] = b0; B.from_line[1][1] = b1; B.tone[0] = t0; B.tone[1] = t1;
        }
        for (int from = 0; from < n;)                    // the room, always up to where one of its lines begins again
        {
            int many = n - from; for (int k = 0; k < 4; ++k) if (room_long[k] - B.room_at[k] < many) many = room_long[k] - B.room_at[k];
            for (int k = 0; k < 2; ++k) if (blur_long[k] - B.blur_at[k] < many) many = blur_long[k] - B.blur_at[k];
            float* const u0 = B.blur[0] + B.blur_at[0]; float* const u1 = B.blur[1] + B.blur_at[1]; float d0 = B.damp[0], d1 = B.damp[1], d2 = B.damp[2], d3 = B.damp[3];
            Room* const r0 = B.room[0] + B.room_at[0]; Room* const r1 = B.room[1] + B.room_at[1]; Room* const r2 = B.room[2] + B.room_at[2]; Room* const r3 = B.room[3] + B.room_at[3];
            for (int i = 0; i < many; ++i)
            {
                float in = (room[from + i] + (back[0][from + i] + back[1][from + i]) * 0.3f) * 0.2f;
                { const float o = u0[i], y = settled(in + o * 0.6f); u0[i] = y; in = o - y * 0.6f; }      // two all-passes: they smear the beginning, so the room has no single echoes
                { const float o = u1[i], y = settled(in + o * 0.6f); u1[i] = y; in = o - y * 0.6f; }
                d0 += (OF_ROOM(r0[i]) - d0) * 0.42f; d1 += (OF_ROOM(r1[i]) - d1) * 0.42f; d2 += (OF_ROOM(r2[i]) - d2) * 0.42f; d3 += (OF_ROOM(r3[i]) - d3) * 0.42f;
                const float q0 = d0 * ring, q1 = d1 * ring, q2 = d2 * ring, q3 = d3 * ring, sum = (q0 + q1 + q2 + q3) * 0.5f;
#define LINE(r, q) { float y = in + q - sum; if (size_of(y) < 1e-9f) y = 0; r[i] = TO_ROOM(y); }
                LINE(r0, q0) LINE(r1, q1) LINE(r2, q2) LINE(r3, q3)
                around[0][from + i] = q0 - q2; around[1][from + i] = q1 - q3;
            }
            if (B.looks_at > 0 && ! (nothing(r0, many) && nothing(r1, many) && nothing(r2, many) && nothing(r3, many))) B.looks_at = 0;
            B.damp[0] = d0; B.damp[1] = d1; B.damp[2] = d2; B.damp[3] = d3; from += many;
            for (int k = 0; k < 4; ++k) if ((B.room_at[k] += many) >= room_long[k]) B.room_at[k] = 0;
            for (int k = 0; k < 2; ++k) if ((B.blur_at[k] += many) >= blur_long[k]) B.blur_at[k] = 0;
        }
        // Two more of the singer, a little late and a little out of tune. Nothing to do when he was silent long enough.
        if (twice) B.alone = 0; else if (B.alone < 1024) B.alone += n;
        if (B.alone < 600) for (int i = 0; i < n; ++i) { B.wide_at = (B.wide_at + 1) & 511; B.wide[B.wide_at] = doubled[i]; left[i] = left[i] + effi[0][i] + wide_at(B.w1 + s1 * (float) i) * 0.5f; right[i] = right[i] + effi[1][i] + wide_at(B.w2 + s2 * (float) i) * 0.5f; }
        else for (int i = 0; i < n; ++i) { left[i] += effi[0][i]; right[i] += effi[1][i]; }
        float press = B.press;
        for (int i = 0; i < n; ++i)
        {
            const float l = (left[i] + back[0][i] * 0.7f + around[0][i] * wet) * 1.2f, r = (right[i] + back[1][i] * 0.7f + around[1][i] * wet) * 1.2f;
            const float peak = larger(size_of(l), size_of(r)), want = peak > 0.68f ? 0.68f / peak : 1;
            press += (want - press) * (want < press ? 0.02f : 0.00016f);
            left[i] = knee(l * press); right[i] = knee(r * press);
        }
        B.press = press; B.w1 = w1; B.w2 = w2;
        for (int c = 0; c < 2; ++c)                       // back to 44100: the values between, from four neighbours on each side, so nothing false sounds above
        {
            static float line[FRAMES + 7]; const float* in = c ? right : left; int16_t* const to = stereo + c;
            for (int i = 0; i < 7; ++i) line[i] = B.x[c][i];
            for (int i = 0; i < n; ++i) line[i + 7] = in[i];
            for (int i = 0; i < 7; ++i) B.x[c][i] = line[n + i];
            float x0 = line[0], x1 = line[1], x2 = line[2], x3 = line[3], x4 = line[4], x5 = line[5], x6 = line[6];
            for (int i = 0; i < n; ++i)
            {
                const float x7 = line[i + 7]; float even = x3, odd = HALF1 * (x3 + x4) + HALF2 * (x2 + x5) + HALF3 * (x1 + x6) + HALF4 * (x0 + x7);
                if (drumming) { even += drums[2 * i] * dry[i]; odd += drums[2 * i + 1] * dry[i]; }
                to[4 * i] = (int16_t) (knee(even) * 30000); to[4 * i + 2] = (int16_t) (knee(odd) * 30000);
                x0 = x1; x1 = x2; x2 = x3; x3 = x4; x4 = x5; x5 = x6; x6 = x7;
            }
        }
        stereo += 4 * n; frames -= 2 * n;
    }
}
