// Copyright (c) 2026 FMM. MIT, see LICENSE. The four on a square screen, 240 x 240, RGB565 with the high byte first.
#pragma once
#include <stdint.h>
#define SCREEN 240
void stage_start(uint8_t* screen);
void stage_who(int who);
void stage_event(int who, int word);
void stage_beat(int how);                           // Badum strikes: 1 high, 2 low, 4 more for a loud one
void stage_tell(const char* name, const char* value, int part);   // a knob was turned: its name, its value, 0 to 1000 for the bar, -1: none
void stage_note(int key, float loud);                // a key went down, wherever it comes from: they hear it before they sing it
void stage_slide(float key);                        // a finger slides, and here it is now
void stage_turned(int knob, int by);                // 0 to 3 the sound knobs, 4 groove, 5 mood or voice; by hand or by a recording
void stage_save(int pictures);                      // how many pictures a second somebody really looks at; 0: we decide, 127: nobody looks
void stage_tour(int step, int done);                // 0 nothing, 1 the welcome, 2 to 7 the steps, 8 the end; done: somebody just did it
void stage_dots(void);                              // show the rhythm for a while
void stage_rest(void);                              // the song has ended: they may get tired
void stage_hop(void);                               // everybody jumps: just for fun
void stage_finger(int x, int y);                    // 0 to 127, where a finger is on the pad; x < 0: nowhere
void stage_work(uint32_t ms);                       // call it each millisecond: it does a small piece of the next picture
int stage_frame(void);                              // the player shows the screen now; 1: there is a new picture
#ifdef SMALL                                         // a device takes the picture in stripes; then there is no screen in memory
void stage_put(int y, int lines, const uint16_t* pixels);
#endif
