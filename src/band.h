// Pocket Groovling: four little robots with four voices. Copyright (c) 2026 FMM. MIT, see LICENSE.
// The band knows nothing about screens or devices: notes go in, sound comes out.
#pragma once
#include <stdint.h>
enum { FINDI, MELO, BADUM, EFFI, ALL };
enum { TALK, SIZE, SPACE, ROBOT, NUM_KNOBS };
enum { STUTTER, WOBBLE, DROP, THROW, NUM_FX };     // Effi's four tricks, in the order of his words
#define NUM_WAYS 3
#define BAND_RATE 22050
typedef struct { int8_t who, word; } BandEvent;
void band_start(void);
void band_knob(int knob, float value);              // 0 to 1
void band_who(int who);
void band_range(int far);                            // 0: each stays in his small range, as the oldest songs know it; 1: keys outside the panel go further; 2: all go further
void band_way(int way);                             // how they sing: 0 clear, 1 choir, 2 talk box
void band_fx(int kind, int down);                   // a trick on everything, as long as it is held
float band_fx_now(int kind, float* turn);           // how strong it is, and where it is in its round
void band_note_on(int note, float velocity);
void band_note_off(int note);
void band_bend(float semitones);
// Fingers that slide, 1 to 15; 0 is a plain key. Say who it is before a note goes on or off.
void band_finger(int finger);
void band_slide(int finger, float semitones);       // sideways: only this voice moves
void band_shade(int finger, float shade);           // up and down, -1 dark and closed to 1 bright and open
void band_beat(int samples);                        // length of a quarter note
void band_all_off(void);
void band_restart(void);                            // the song starts: count from one again
void band_render(int16_t* stereo, int frames);      // 44100 a second, an even number
int band_event(BandEvent* e);                       // which syllables started since the last question
void band_lips(int who, float* open, float* wide);
float band_height(int who, float* held);            // how high it sings (60 is the middle C key), and for how many seconds this breath; 0 seconds: silent
float band_place(int knob);                         // 0 to 1
