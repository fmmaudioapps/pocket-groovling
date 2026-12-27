// No pictures: for listening tests only.
#include "stage.h"
void stage_start(uint8_t* s) { (void) s; } void stage_who(int w) { (void) w; } void stage_event(int a, int b) { (void) a; (void) b; }
void stage_beat(int h) { (void) h; } void stage_dots(void) {} void stage_hop(void) {} void stage_finger(int x, int y) { (void) x; (void) y; } void stage_work(uint32_t ms) { (void) ms; } int stage_frame(void) { return 0; }
void stage_tell(const char* name, const char* value, int part) { (void) name; (void) value; (void) part; }
void stage_tour(int s, int d) { (void) s; (void) d; } void stage_rest(void) {} void stage_slide(float k) { (void) k; } void stage_note(int k, float l) { (void) k; (void) l; } void stage_turned(int k, int b) { (void) k; (void) b; } void stage_save(int n) { (void) n; }
