// Copyright (c) 2026 FMM. MIT, see LICENSE.
//
// Pocket Groovling as an .rfm1 file: the small piece between the band, the stage and a player for such files. All of it is
// our own code. The names of the calls and the order of the places in memory follow the public description of the format
// (remotefm1format, docs/RFM1-FORMAT.md and docs/HOST-ABI.md); without them no player could talk to it.
#include "band.h"
#include "beat.h"
#include "stage.h"

#define EXPORT(name) __attribute__((export_name(#name), used)) name
__attribute__((no_builtin("memset"))) void* memset(void* to, int v, unsigned long n) { unsigned char* p = to; while (n--) *p++ = (unsigned char) v; return to; }
__attribute__((no_builtin("memcpy"))) void* memcpy(void* to, const void* from, unsigned long n) { unsigned char* p = to; const unsigned char* q = from; while (n--) *p++ = *q++; return to; }

// ---- the panel: what the player writes and reads -----------------------------------------------------------------------
enum { FX, SEL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC, OCT_DOWN, OCT_UP, NUM_BUTTONS };
enum { KNOB_WHO, KNOB_GROOVE, KNOB_MOOD, KNOB_1, KNOB_2, KNOB_3, KNOB_4, PANEL_KNOBS };
#define KEYS 27                                     // from F3 to G5
// The place of each button and knob in the panel. A player may read these numbers from button_ids and knob_ids, or take the usual
// order of the FM-1 for granted, as remotefm1.com does (seen there on 27 December 2026 with this instrument). So we use that order.
static const int8_t button_at[NUM_BUTTONS] = { 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 0, 1 }, knob_at[PANEL_KNOBS] = { 0, 1, 6, 2, 3, 4, 5 };
static uint32_t by_name(uint32_t bits) { uint32_t to = 0; for (int i = 0; bits && i < NUM_BUTTONS; ++i) to |= (bits >> button_at[i] & 1) << i; return to; }
static struct {
    uint32_t keys, buttons, keys_tap, buttons_tap;  // a bit for each; tap: pressed and gone again before we could look
    int32_t turns[PANEL_KNOBS];                     // steps since the last look
    uint32_t master;                                // the volume knob, 0 to 1023
    uint8_t hard[KEYS], lean[KEYS], lamps[11][4], play_lamp;
    uint8_t screen[SCREEN * SCREEN * 2] __attribute__((aligned(2)));   // only players need it; a device sends the stripes to its display
    uint32_t pictures;
    int8_t button_ids[NUM_BUTTONS], knob_ids[PANEL_KNOBS], knob_ways[PANEL_KNOBS];
    uint32_t ready;
} panel;
#ifdef SMALL
void stage_put(int y, int lines, const uint16_t* pixels) { __builtin_memcpy(panel.screen + y * SCREEN * 2, pixels, (unsigned long) lines * SCREEN * 2); }
#endif
// Who we are. build.py gives name, version and source; the label of the file says the same.
#ifndef VERSION
#define VERSION "0"
#define SOURCE_URL ""
#define LICENCE ""
#define CREDITS ""
#define ID "unnamed"
#define NAME "Unnamed"
#endif
// What a player keeps for us: the eight settings. A few bytes would do, but the description says 1 MiB, and a player may count on it.
// LEAN is for a player that is known to need less, SMALL for a device.
#if defined(LEAN) || defined(SMALL)
#define FLASH 256
#define SPARE 4096
#else
#define FLASH (1 << 20)
#define SPARE (FLASH + 65536)                       // room for a player that hands in a whole flash image, and for its small things
#endif
static uint8_t flash[FLASH];
static const uint8_t no_keymap[256];                // we have none; empty, but really there
// What a player asks for before rfm1_init. The functions stand in it once more as a list, in the order of the public description (HOST-ABI.md). That text says no player reads it; with an
// empty list remotefm1.com never asked for anything to keep, so it is filled and the table it points into is given out as well.
void rfm1_options(int, int, int, int); int rfm1_boot_options(int, int, int); void rfm1_init(int); void rfm1_tick(uint32_t); void rfm1_frame(void); void rfm1_idle(void); void rfm1_audio(int16_t*, int);
int rfm1_midi_in(uint32_t); int rfm1_midi_out_take(int); void rfm1_stats(int, int); void rfm1_ui_info(char*, int); void rfm1_shutdown(void); int rfm1_halted(void);
int rfm1_flash_stage(const uint8_t*, uint32_t); void* rfm1_flash(void); int rfm1_flash_dirty(void); int rfm1_flash_sync(void);
static void no_dump(void) {}
#define LIST(name) (const void*) rfm1_##name
static const struct {
    uint32_t abi; const char *id, *name, *version, *source, *family, *licence, *gated; uint32_t flash_size; const char* buttons[NUM_BUTTONS];
    const void* params; uint32_t num_params; void* panel; const void* keymap; const void* calls[20]; const char* credits;
} core = { 6, ID, NAME, VERSION, SOURCE_URL, ID, LICENCE, 0, sizeof flash,
    { "FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC", "OCT-", "OCT+" }, .panel = &panel, .keymap = no_keymap, .credits = CREDITS,
    .calls = { LIST(options), LIST(boot_options), LIST(init), LIST(tick), LIST(frame), LIST(idle), LIST(audio), LIST(midi_in), LIST(midi_out_take), (const void*) no_dump,
        LIST(stats), LIST(ui_info), LIST(shutdown), LIST(halted), LIST(flash_stage), LIST(flash), LIST(flash_dirty), LIST(flash_sync), 0, 0 } };      // the last two only with a list of parameters
static struct { uint8_t version, a; uint16_t size; uint32_t count; int8_t knob; uint8_t kind, b[2]; int16_t part; char name[17], value[17]; } readout = { .version = 1, .size = 48, .knob = -1 };

#define AT(field) ((int) __builtin_offsetof(__typeof__(panel), field))
int EXPORT(rfm1_layout)(int i)
{
#define IN(field) ((int) __builtin_offsetof(__typeof__(core), field))
    static const int at[34] = { sizeof panel, AT(keys), AT(buttons), AT(keys_tap), AT(buttons_tap), AT(turns), AT(master), AT(hard), AT(lean), AT(lamps), AT(play_lamp), AT(screen), AT(pictures),
        AT(button_ids), AT(knob_ids), AT(knob_ways), AT(ready), sizeof core, IN(abi), IN(id), IN(name), IN(version), IN(source), IN(family), IN(licence), IN(gated), IN(flash_size), IN(buttons),
        IN(params), IN(num_params), IN(panel), IN(keymap), IN(calls), IN(credits) };
    return i >= 0 && i < 34 ? at[i] : -1;
}
int EXPORT(rfm1_version)(void) { return 1; }
const void* EXPORT(rfm1_get)(int i) { return i == 5 || i == 6 ? &core : 0; }

static uint8_t spare[SPARE] __attribute__((aligned(16))); static uint32_t taken, given;
void* EXPORT(rfm1_alloc)(uint32_t bytes)
{
    bytes = (bytes + 15) & ~15u; if (bytes > sizeof spare - taken) return 0;
    void* p = spare + taken; taken += bytes; ++given; return p;
}
void EXPORT(rfm1_free)(int at) { if (at && given > 0 && --given == 0) taken = 0; }      // all given back: start again from the front
void EXPORT(rfm1_options)(int a, int b, int c, int d) { (void) a; (void) b; (void) c; (void) d; }
int EXPORT(rfm1_boot_options)(int a, int b, int c) { (void) a; (void) b; (void) c; return 1; }
int EXPORT(rfm1_flash_stage)(const uint8_t* from, uint32_t n) { memset(flash, 0xff, sizeof flash); if (from) memcpy(flash, from, n < sizeof flash ? n : sizeof flash); return 1; }
void EXPORT(rfm1_stats)(int a, int b) { (void) a; (void) b; }
void EXPORT(rfm1_ui_info)(char* to, int n) { if (to && n > 0) to[0] = 0; }
int EXPORT(rfm1_midi_out_take)(int at) { (void) at; return 0; }
int EXPORT(rfm1_halted)(void) { return 0; }
void EXPORT(rfm1_frame)(void) { if (stage_frame()) ++panel.pictures; }
void EXPORT(rfm1_idle)(void) {}

// ---- knobs and buttons -------------------------------------------------------------------------------------------------
static const char* const names[PANEL_KNOBS] = { "WHO", "GROOVE", "MOOD", "TALK", "SIZE", "SPACE", "ROBOT" };
static const char* const singers[5] = { "ALL", "FINDI", "MELO", "BADUM", "EFFI" };
static const char* const says[4][4] = { { "mumble", "chatty", "chatty", "babble" }, { "baby", "small", "big", "giant" }, { "dry", "small room", "hall", "huge hall" }, { "nearly human", "robot", "tin can", "broken toy" } };
static const struct { const char* name; uint8_t knob[4], groove, way; } moods[9] = {     // the four knobs, 0 to 50, the beat and the voice that fit
    { "THE BAND", { 42, 22, 20, 20 }, 7, 0 }, { "PARTY", { 48, 13, 15, 22 }, 3, 2 }, { "BIG ONES", { 45, 38, 18, 18 }, 14, 0 }, { "CATHEDRAL", { 42, 22, 38, 10 }, 8, 1 }, { "BABIES", { 50, 6, 10, 28 }, 2, 0 },
    { "SLOW GIANT", { 35, 44, 28, 30 }, 10, 1 }, { "BROKEN", { 50, 25, 13, 42 }, 13, 2 }, { "HUMAN", { 25, 18, 42, 5 }, 9, 0 }, { "TIN BAND", { 45, 15, 25, 25 }, 0, 2 } };
static const char* const ways_said[NUM_WAYS] = { "CLEAR", "CHOIR", "TALK BOX" };
// Four buttons to hold: Effi's tricks on everything. On the FM-1 they carry names that fit.
static const struct { uint8_t button; const char* name; } trick[NUM_FX] = { { ARP, "STUTTER" }, { LFO, "WOBBLE" }, { ENV, "DROP" }, { FX, "ECHO" } };
static int value[4], who, way, mood, groove, octave, old_octave, shown_by_app; static uint32_t seen_buttons, seen_keys; static uint8_t sounds_as[128], on_finger[16];

// ---- the start and the short tour ----------------------------------------------------------------------------------------
// "New here?" FX says yes, it lies next to the screen; GLO calls the tour at any time, it has no other job. Anything else closes it at once and does what it always does. Then six steps, each
// one real playing. Getting out is as fast: a knob or button nobody asked for ends the tour. Keys never do, one hears a knob only while
// something sounds; and the control of the step before may still be moving. The volume knob closes nothing.
enum { NO_TOUR, WELCOME, A_KEY, WHO_KNOB, SOUND_KNOB, A_TRICK, PLAY_KEY, GROOVE_KNOB, THE_END };
static int tour, tour_done, known; static uint32_t tour_at, tour_first, now_ms;     // known: somebody has seen it, a player may keep that
static void tour_show(int step) { tour = step; tour_done = 0; tour_at = now_ms; stage_tour(step, 0); }
static void tour_leave(int by_hand) { if (tour == NO_TOUR) return; if (by_hand) known = 1; tour_show(NO_TOUR); }
static void did(int what)                           // a hand did something: one of the above, NO_TOUR: something else
{
    if (tour == NO_TOUR || (tour == A_KEY && what != A_KEY && ! tour_done && now_ms - tour_at < 500)) return;      // what a player sends right after GLO is no hand
    if (tour == WELCOME || tour == THE_END) tour_leave(1);
    else if (what == tour) { if (! tour_done) { tour_done = 1; tour_at = tour_first = now_ms; stage_tour(tour, 1); } else if (what != A_KEY && now_ms - tour_first < (what == GROOVE_KNOB ? 8000u : 3000u)) tour_at = now_ms; }
    else if (what != A_KEY && what != tour - 1) tour_leave(1);
}
static void tour_goes_on(void)
{
    if (tour <= WELCOME) return;
    const uint32_t gone = now_ms - tour_at;
    // After the trick: when he drums already, PLAY would stop him, so that step is left out.
    if (tour_done) { if (gone > 900) { known = 1; tour_show(tour == A_TRICK && beat_drums_on() ? GROOVE_KNOB : tour + 1); } } else if (gone > (tour == THE_END ? 2200u : 20000u)) tour_leave(1);      // nobody follows it any more
}

static void copy(char* to, const char* from) { int i = 0; for (; i < 16 && from[i]; ++i) to[i] = from[i]; to[i] = 0; }
static void tell(int knob, int part, const char* text)
{
    readout.knob = (int8_t) knob; readout.kind = 1; readout.part = (int16_t) part;
    copy(readout.name, names[knob]); copy(readout.value, text); ++readout.count;
    if (! shown_by_app) stage_tell(names[knob], text, part);      // nobody else says it: the own screen does
}
static void set(int i, int v) { const int before = value[i]; value[i] = v < 0 ? 0 : v > 50 ? 50 : v; if (value[i] != before) stage_turned(i, value[i] - before); band_knob(i, (float) value[i] * 0.02f); }
static void choose(int n) { who = (n % 5 + 5) % 5; band_who(who == 0 ? ALL : who - 1); stage_who(who == 0 ? ALL : who - 1); }
static void take_way(int n) { const int before = way; way = (n % NUM_WAYS + NUM_WAYS) % NUM_WAYS; band_way(way); if (way != before) stage_turned(5, 1); }
#define OCT_LOW (-2)
#define OCT_HIGH 3
static void take_octave(int n) { octave = n < OCT_LOW ? OCT_LOW : n > OCT_HIGH ? OCT_HIGH : n; old_octave = 0; band_range(octave ? 2 : 1); }
static void take_groove(int n) { const int before = groove; groove = (n % NUM_GROOVES + NUM_GROOVES) % NUM_GROOVES; beat_groove(groove); if (groove != before) stage_turned(4, 1); }
static void take_mood(int n) { mood = (n % 9 + 9) % 9; take_groove(moods[mood].groove); take_way(moods[mood].way); for (int i = 0; i < 4; ++i) set(i, moods[mood].knob[i]); }

static void key_down(int a, int hard);
static void key_up(int a);
static void look_at_panel(void)
{
    const uint32_t tap = panel.keys_tap, keys = panel.keys; panel.keys_tap = 0;
    for (int i = 0; i < KEYS && (tap || keys != seen_keys); ++i)
    {
        const uint32_t bit = 1u << i; if ((keys | tap) & bit & ~seen_keys) key_down(53 + i, panel.hard[i] ? panel.hard[i] : 100);
        if ((seen_keys | tap) & bit & ~keys) key_up(53 + i);
    }
    seen_keys = keys;
    static const uint8_t order[PANEL_KNOBS] = { KNOB_WHO, KNOB_MOOD, KNOB_GROOVE, KNOB_1, KNOB_2, KNOB_3, KNOB_4 };   // a mood brings its groove, so it goes first
    for (int o = 0; o < PANEL_KNOBS; ++o)
    {
        const int k = order[o];
        const int by = panel.turns[knob_at[k]]; if (by == 0) continue;
        panel.turns[knob_at[k]] = 0; did(k == KNOB_WHO ? WHO_KNOB : k == KNOB_GROOVE ? GROOVE_KNOB : k >= KNOB_1 ? SOUND_KNOB : NO_TOUR);
        if (k == KNOB_WHO) { choose(who + (by > 0 ? 1 : -1)); tell(k, who * 250, singers[who]); }
        else if (k == KNOB_GROOVE)
        {
            take_groove(groove + by);                     // step by step one meets them all; a throw of the dice goes on to one that fits the tempo
            if (by > 2 || by < -2) for (int i = 0; i < NUM_GROOVES && ! beat_fits(groove); ++i) take_groove(groove + (by > 0 ? 1 : -1));
            stage_dots(); tell(k, groove * 1000 / (NUM_GROOVES - 1), beat_name(groove));
        }
        else if (k == KNOB_MOOD) { take_mood(mood + (by > 0 ? 1 : -1)); tell(k, mood * 125, moods[mood].name); }
        else { const int i = k - KNOB_1; set(i, value[i] + by); tell(k, value[i] * 20, says[i][value[i] >= 50 ? 3 : value[i] * 4 / 50]); }
    }
    // One press counts once, in whatever order a player tells it: held, counted as a tap, both, a moment apart, or with a shaky contact.
    uint32_t now = by_name(panel.buttons), tapped = by_name(panel.buttons_tap);
    static uint32_t yes_at; static int yes;               // FX says yes to the welcome; that press is no trick, however long it is held or how often it is told
    if (tour == WELCOME && ((now | tapped) & 1u << FX)) { yes = 1; yes_at = now_ms; tour_show(A_KEY); }
    if (yes) { if ((now & 1u << FX) || now_ms - yes_at < 500) { now &= ~(1u << FX); tapped &= ~(1u << FX); } else yes = 0; }
    const uint32_t moved = now ^ seen_buttons, on = now | tapped | seen_buttons; uint32_t down = (now | tapped) & ~seen_buttons; seen_buttons = now; panel.buttons_tap = 0;
    static uint32_t last_on[NUM_BUTTONS];
    for (int i = 0; on && i < NUM_BUTTONS; ++i)
    {
        const uint32_t bit = 1u << i, rest = i == GLO ? 500 : i == PLAY ? 250 : i == ARP || i == LFO || i == ENV || i == FX ? 0 : 150;
        if ((down & bit) && last_on[i] && now_ms - last_on[i] < rest) down &= ~bit;
        if (on & bit) last_on[i] = now_ms | 1;
    }
    if ((moved | down) == 0) return;
    for (int k = 0; k < NUM_FX; ++k) if (moved & (1u << trick[k].button))
    { const int held = (now >> trick[k].button) & 1; band_fx(k, held); if (held && ! shown_by_app) stage_tell("EFFI", trick[k].name, -1); }
    const uint32_t tricks = 1u << ARP | 1u << LFO | 1u << ENV | 1u << FX;
    if (down & (1u << GLO)) { if (tour > WELCOME && tour < THE_END) tour_leave(1); else tour_show(A_KEY); }
    else if (down) did(down & tricks ? A_TRICK : down & (1u << PLAY) ? PLAY_KEY : NO_TOUR);
    if ((down & ~tricks) == 0) return;
    if (down & (1u << HOME)) { take_octave(0); choose(0); }      // all four again; the sound stays
    if (down & (1u << SEL)) { take_way(way + 1); tell(KNOB_WHO, who * 250, ways_said[way]); if (! shown_by_app) stage_tell("VOICE", ways_said[way], way * 500); }
    if (down & (1u << OCT_DOWN | 1u << OCT_UP))
    {
        static const char* const says_octave[6] = { "2 DOWN", "1 DOWN", "NORMAL", "1 UP", "2 UP", "3 UP" };
        take_octave(octave + (down & (1u << OCT_UP) ? who == 4 && octave > 1 ? 0 : 1 : -1));      // Effi sings an octave above the others, so he is there one earlier
        if (! shown_by_app) stage_tell("OCTAVE", says_octave[octave - OCT_LOW], (octave - OCT_LOW) * 200);
    }
    if (down & (1u << PLAY)) { beat_steady(); stage_dots(); }    // Badum goes on without a hand, also under a singer
    stage_hop();
}
// All settings in eight signs, for songs: a song must keep playing when this instrument has a newer version. So the order of
// the singers, grooves, moods and signs stays for ever; new ones go to the end. The way they sing travels with WHO, the octave with PLAY. 64 reads them, controllers 20 to 27 set them.
static const char* settings(void)
{
    static char s[9]; const int v[8] = { who + 5 * way, groove, mood, value[0], value[1], value[2], value[3], beat_plays_on() + 2 * (old_octave ? (octave < 0 ? 2 - octave : octave) : octave < 0 ? 8 - octave : 5 + octave) };      // the octave: 0 to 4 the small range of the oldest songs, 5 to 8 up from normal, 9 and 10 down
    for (int i = 0; i < 8; ++i) s[i] = (char) ('0' + v[i]);
    return s;
}
static void use_setting(int i, int v)
{
    static int told;                                      // a song from the version without grooves tells none: then the mood brings its own
    if (i == 0) { take_way(v / 5); choose(v); told = 0; } else if (i == 1) { take_groove(v); told = 1; } else if (i == 2) { mood = v % 9; if (! told) take_groove(moods[mood].groove); } else if (i < 7) set(i - 3, v); else { const int o = v >> 1; if (o > 4) take_octave(o > 8 ? 8 - o : o - 5); else { octave = o > 2 ? 2 - o : o; old_octave = 1; band_range(0); } if ((v & 1) != beat_plays_on()) beat_wants(v & 1); }
}
const char* EXPORT(rfm1_label)(int i)
{
    if (i == 64) return settings();
    if (i == 65) return "MPE";                          // "each finger may slide on its own channel"
    if (i >= 0 && i < PANEL_KNOBS) return names[i];
    if (i == 8 + FX && tour == WELCOME) return "FX";     // as the welcome calls it
    for (int k = 0; k < NUM_FX; ++k) if (i == 8 + trick[k].button) return trick[k].name;
    return i == 8 + GLO ? "GLO" : i == 8 + SEL ? "VOICE" : i == 8 + HOME ? "HOME" : i == 8 + PLAY ? "PLAY" : i == 8 + OCT_DOWN ? "OCT -" : i == 8 + OCT_UP ? "OCT +" : 0;
}
int EXPORT(rfm1_labels_epoch)(void) { return tour == WELCOME ? 1 : 2; }      // one name changes when the welcome is gone
void* EXPORT(rfm1_readout)(void) { shown_by_app = 1; return &readout; }   // whoever asks shows the values itself

// ---- what a player keeps for us ------------------------------------------------------------------------------------------
// It hands the bytes in before the start, and the counter moves with every write, so it knows when to save. Before the start
// nothing of ours may write, or the bytes just handed in would be lost; afterwards they are brought up to date without being asked.
// "PG1", the eight settings, and an S when the welcome was seen. As long as nothing changed since the start, nothing is written.
static int started, writes; static char kept[9]; static int kept_known;
static int good(const uint8_t* b)                   // can these be our settings? Anything else is a fresh start
{
    static const uint8_t most[8] = { 14, NUM_GROOVES - 1, 8, 50, 50, 50, 50, 21 };
    if (b[0] != 'P' || b[1] != 'G' || b[2] != '1') return 0;
    for (int i = 0; i < 8; ++i) if (b[4 + i] < '0' || b[4 + i] > '0' + most[i]) return 0;
    return 1;
}
static void remember(void) { const char* now = settings(); for (int i = 0; i < 9; ++i) kept[i] = now[i]; kept_known = known; }
static void keep_up(void)
{
    if (! started) return;
    const char* now = settings(); int same = known == kept_known; for (int i = 0; i < 8; ++i) if (now[i] != kept[i]) same = 0;
    if (same) return;
    remember(); flash[0] = 'P'; flash[1] = 'G'; flash[2] = '1'; for (int i = 0; i < 8; ++i) flash[4 + i] = (uint8_t) kept[i]; flash[12] = known ? 'S' : 0xff; ++writes;
}
int EXPORT(rfm1_flash_dirty)(void) { keep_up(); return writes; }
void EXPORT(rfm1_init)(int a)
{
    (void) a;
    for (int i = 0; i < NUM_BUTTONS; ++i) panel.button_ids[i] = button_at[i];
    for (int i = 0; i < PANEL_KNOBS; ++i) { panel.knob_ids[i] = knob_at[i]; panel.knob_ways[i] = 1; }
    band_start(); stage_start(panel.screen); choose(0); take_mood(0); take_octave(0);
    if (good(flash)) { for (int i = 0; i < 8; ++i) use_setting(i, flash[4 + i] - '0'); known = flash[12] == 'S'; }      // as they were left
    if (! known) tour_show(WELCOME);
    started = 1; remember();
}
void EXPORT(rfm1_shutdown)(void) { keep_up(); }
int EXPORT(rfm1_flash_sync)(void) { return rfm1_flash_dirty(); }
void* EXPORT(rfm1_flash)(void) { keep_up(); return flash; }
void EXPORT(rfm1_tick)(uint32_t ms) { now_ms = ms; look_at_panel(); tour_goes_on(); if (ms % 250 == 0) keep_up(); BandEvent e; while (band_event(&e)) stage_event(e.who, e.word);
    const int b = beat_event(); if (b && (who == 0 || who == 3)) stage_beat(b); stage_work(ms); }
// The volume knob. From 800 on it is all the way open; a player that never touches it hears everything.
static void volume(int16_t* out, int frames)
{
    static float is = 1; static int touched; if (panel.master) touched = 1;
    const float part = ! touched || panel.master >= 800 ? 1 : (float) panel.master / 800, want = part * part; if (is == 1 && want == 1) return;
    const float by = (want - is) / (float) frames;
    for (int i = 0; i < frames; ++i) { is += by; out[2 * i] = (int16_t) ((float) out[2 * i] * is); out[2 * i + 1] = (int16_t) ((float) out[2 * i + 1] * is); }
    is = want;
}
void EXPORT(rfm1_audio)(int16_t* out, int frames) { band_render(out, frames); band_beat((int) beat_quarter()); volume(out, frames); panel.play_lamp = beat_plays_on() ? 255 : 0; }

static void key_down(int a, int hard)
{
    did(A_KEY); const int n = a + 12 * octave; key_up(a);
    sounds_as[a] = (uint8_t) ((n < 0 ? n + 24 : n > 127 ? n - 24 : n) + 1); band_note_on(sounds_as[a] - 1, 0.35f + 0.65f * (float) hard / 127); stage_note(sounds_as[a] - 1, (float) hard / 127);
}
static void key_up(int a) { if (sounds_as[a]) band_note_off(sounds_as[a] - 1); sounds_as[a] = 0; }      // the key it was when it went down, whatever the octave is now

// One message: kind, status and two values in its four bytes.
int EXPORT(rfm1_midi_in)(uint32_t m)
{
    const int all = (m >> 8) & 0xff, hand = all < 0xf0 ? all & 15 : 0;                      // channels 2 to 16: one finger each, as MPE keyboards do
    const int status = all, a = (m >> 16) & 0x7f, b = (m >> 24) & 0x7f; static int x = 64;
    switch (status >= 0xf0 ? status : status & 0xf0)
    {
        case 0x90: if (b > 0) { const int n = a + 12 * octave;
                if (hand) { did(A_KEY); if (on_finger[hand]) { band_finger(hand); band_note_off(on_finger[hand] - 1); }
                    on_finger[hand] = (uint8_t) ((n < 0 ? n + 24 : n > 127 ? n - 24 : n) + 1); band_finger(hand); band_note_on(on_finger[hand] - 1, 0.35f + 0.65f * (float) b / 127); band_finger(0); stage_note(on_finger[hand] - 1, (float) b / 127); break; }
                key_down(a, b); break; }   // fall through
        case 0x80: if (hand) { if (on_finger[hand]) { band_finger(hand); band_note_off(on_finger[hand] - 1); band_finger(0); } on_finger[hand] = 0; break; }
            key_up(a); break;
        case 0xe0: if (hand) { const float by = (float) ((b << 7 | a) - 8192) * 48 / 8192; band_slide(hand, by); if (on_finger[hand]) stage_slide((float) (on_finger[hand] - 1) + by); break; }
            band_bend((float) ((b << 7 | a) - 8192) / 4096); break;
        case 0xb0:
            if (a == 120 || a == 123) { band_all_off(); memset(sounds_as, 0, sizeof sounds_as); memset(on_finger, 0, sizeof on_finger); }
            else if (a == 74 && hand) band_shade(hand, (float) (b - 64) / 63);
            else if (a == 16) x = b;                      // a finger on a player's pad: the four look at it
            else if (a == 17) stage_finger(x, b);
            else if (a == 18) stage_finger(-1, 0);
            else if (a == 19) stage_save(b);
            else if (a >= 28 && a < 28 + NUM_FX) { if (b >= 64) did(A_TRICK); band_fx(a - 28, b >= 64); }   // the four tricks for pads and pedals
            else if (a >= 20 && a < 28) { if (tour == WELCOME) tour_leave(0); else did(a == 20 ? WHO_KNOB : a == 21 ? GROOVE_KNOB : a == 27 ? PLAY_KEY : a > 22 ? SOUND_KNOB : NO_TOUR); use_setting(a - 20, b); }      // a player that sets everything at the start never shows the welcome
            break;
        case 0xfa: if (tour == WELCOME) tour_leave(0); band_restart(); beat_clock(status); break;
        case 0xfc: beat_clock(status); stage_rest(); break;
        case 0xf8: if (tour == WELCOME) tour_leave(0); beat_clock(status); break;             // 24 to a quarter note
        default: break;
    }
    return 1;
}
