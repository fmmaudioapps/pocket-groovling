// Made by a script together with sprites.c. Do not edit.
#pragma once
#include <stdint.h>
typedef struct { uint16_t w, h; int16_t x, y; uint32_t at; } Cut;
enum { ARM_L, ARM_R, ANTENNA, CABLE, BASE, PUPIL, LID_SHUT, LID_HAPPY, LID_HALF, BROW_L, BROW_R, HAND_L, HAND_R, MOUTH_0, MOUTH_1, MOUTH_2, MOUTH_3, MOUTH_4, MOUTH_5, MOUTH_6, NUM_PARTS };
#define NUM_CUTS 179
#define CUT(who, part, big) (((who) * NUM_PARTS + (part)) * 2 + (big))
#define WORD_CUT(n) (4 * NUM_PARTS * 2 + (n))
#define UNPACKED 288564
extern const uint16_t palette[64];
extern const Cut cuts[NUM_CUTS];
extern const uint8_t packed[];
