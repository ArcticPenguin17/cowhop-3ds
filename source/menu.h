// Cowhop 3DS - title menu, intro, settings / radio / scores, shop, pets, wardrobe and trophy pages
#pragma once
#include <stdbool.h>


#define GAP_PRESET_COUNT 8
#define GAP_MAX 160
typedef struct { const char* name; int px; } GapPreset;   // px < 0 = custom
extern const GapPreset GAP_PRESETS[GAP_PRESET_COUNT];
void gap_pattern(bool topScreen);

void menu_draw_top(void);
void intro_start(void);
void intro_draw_top(void);
void intro_draw_bottom(void);
void menu_draw_bottom(void);
void pages_draw_bottom(bool inGame);
void menu_before_frame(void);   // runs the 3DS keyboard for the secret code room when asked

// radio stations (COWHOP RADIO / PERSONAL RADIO)
void radio_fix(void);          // keep the current track inside the current station (-1 if it's empty)
int  radio_next(int cur);      // oMusic: loop, or a random other playable track of the station; -1 = none
void radio_switch(void);
