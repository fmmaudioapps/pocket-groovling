// Badum's beat: the rhythms and the drums. Copyright (c) 2026 FMM. MIT, see LICENSE.
#pragma once
#include <stdint.h>
#define NUM_GROOVES 19
#define BEAT_RATE 44100
void beat_start(void);
void beat_groove(int row);
const char* beat_name(int row);
int beat_fits(int row);                             // does it feel at home in this tempo
void beat_knobs(float talk, float tone, float dirt, float human);  // 0 to 1, -1 to 1 (up to a fifth), 0 to 1, 0 to 1
void beat_key(int note, float velocity, float half_tones, int with_others);   // plays while a key is down
void beat_key_up(int note);
void beat_keys_up(void);
void beat_slide(float busy, float half_tones);      // a finger slides: -1 thin, 0 as written, 1 a roll; and the tuning
int beat_plays_on(void);                            // is PLAY down
void beat_wants(int on);                            // the same from a saved song: he waits for the start of the song
int beat_steady(void);                              // PLAY: on without a hand, off
void beat_clock(int status);                        // 0xfa, 0xf8 (24 to a quarter), 0xfc
float beat_quarter(void);                           // its length in samples
int beat_soon(float seconds);                      // will a loud stroke of the groove come within this time? 1 high, 2 low
int beat_render(float* out, int frames);           // adds nothing, writes; 44100 a second
int beat_step(char* kind, int* at, int* bar);       // did a step begin in the last piece; its sign in the rhythm, its place in the bar, which bar
int beat_per(void);                                 // steps in a beat, 3 or 4
int beat_runs(void);
int beat_drums_on(void);                            // PLAY is on and he really drums
int beat_has_low(void);                             // does the rhythm use two drums
double beat_place(void);                            // in beats since the first one
int beat_event(void);                               // 0, or how the last stroke was: 1 high, 2 low, 4 more for a loud one
float beat_mouth(void);
int beat_look(const char** pattern, int* steps);    // the step it is at, -1: rests
