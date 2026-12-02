// Cowhop 3DS - trophies (the original oAchievement object)
#pragma once
#include <stdbool.h>

#define TROPHY_COUNT 14

typedef struct {
    const char* title;
    const char* desc;
    const char* reward;
    int hat;          // head item unlocked (-1 none)
    int blueCoins;    // cowbelly coins given
} TrophyDef;

extern const TrophyDef TROPHIES[TROPHY_COUNT];
extern const int TROPHY_ORDER[TROPHY_COUNT];   // display order on the trophy page (achievement[])

typedef struct {
    bool got[TROPHY_COUNT];
    // per session (reset when the game starts)
    int death50, kill20Spiked;
    // per run (oAchievement Room Start)
    int kill40Green, open10box, frozen10, hearts6;
    // live combos
    int jumpBoostCombo, monsterCombo, rocket5;
    int jumpBest, monsterBest, rocketBest;   // this run's best of each combo (the counters' "3/7")
    bool shipSink;
    // "ACHIEVEMENT UNLOCKED" popup
    int popId;
    float popAlpha;
    int checkTimer;
} Trophies;
extern Trophies T;

void trophies_run_start(void);
void trophies_update(void);       // every frame, in menus too (alarm[1] checks every 20 steps)
void trophies_draw_popup(void);   // top screen
int  trophies_count(void);
// Progress toward a trophy for the Trophies page: cur/target and what the count is ("This run",
// "Best height", ...). False for trophies without a count (the flying ship).
bool trophy_progress(int id, int* cur, int* target, const char** label);
unsigned trophies_mask(void);
void trophies_set_mask(unsigned m);
