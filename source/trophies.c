// Cowhop 3DS - trophies: the 14 achievements of the original oAchievement object, their
// counters (obj26.kill40Green etc.), rewards (Alarm_0 head items, cowbelly coins) and the
// "ACHIEVEMENT UNLOCKED" popup (Draw GUI, fades 0.003 per step).
#include "trophies.h"
#include "game.h"
#include "skins.h"
#include "audio.h"
#include "ui.h"
#include "sprites.h"
#include <string.h>

Trophies T;

// Read by the 3DS Achievements tracker (github.com/LiamTrader43/3ds-Achievements), which watches
// the running game's memory. Its definitions.txt points at this block, so it has to stay one plain
// global: in the .cia its address is fixed for a given build, and `make cia` writes the matching
// definitions (tools/make_achievements.sh reads the address from cowhop.elf). Layout (keep the script's
// offsets in step):
//   0  "CWHP" (the definitions' @version check: a build where this moved turns them off)
//   4  layout version     5..18  one byte per trophy (1 = earned)     19  all 14 earned
//   then each trophy's count, for the app's "23/50" (trophy_progress has the same numbers):
//   20 deaths this session    22 spiked Greenbas this session     (u16)
//   24 best height    28 coins held    (u32)
//   32 Greenbas stomped    34 boxes opened    36 times frozen    38 hearts    (u16, this run)
//   40 best jump boost combo    42 best stomp combo    44 best rocket kills    (u16, this run)
//   46 pets owned    47 trophies earned    (u8)
typedef struct {
    char magic[4];
    unsigned char layout;
    unsigned char got[TROPHY_COUNT];
    unsigned char all;
    unsigned short deaths, spiked;
    unsigned int height, coins;
    unsigned short green, boxes, frozen, hearts, jumpBest, monsterBest, rocketBest;
    unsigned char pets, count;
} AchvBlock;
_Static_assert(sizeof(AchvBlock) == 48, "make_achievements.sh's offsets");
__attribute__((used, aligned(4))) volatile AchvBlock cowhop_achv = { { 'C', 'W', 'H', 'P' }, 3 };

static int pets_owned(void) { int n = 0; for (int i = 0; i < PET_COUNT; i++) n += W.pet[i]; return n; }
static int best_height(void) {
    bool playing = G.gs == GS_PLAY || G.gs == GS_GAMEOVER;
    return playing && G.height > G.personalBest ? G.height : G.personalBest;
}
static unsigned short u16cap(int v) { return v < 0 ? 0 : v > 0xFFFF ? 0xFFFF : (unsigned short)v; }

static void achv_sync(void) {
    if (T.jumpBoostCombo > T.jumpBest) T.jumpBest = T.jumpBoostCombo;
    if (T.monsterCombo > T.monsterBest) T.monsterBest = T.monsterCombo;
    if (T.rocket5 > T.rocketBest) T.rocketBest = T.rocket5;
    for (int i = 0; i < TROPHY_COUNT; i++) cowhop_achv.got[i] = T.got[i];
    cowhop_achv.all = trophies_count() == TROPHY_COUNT;
    cowhop_achv.deaths = u16cap(T.death50);
    cowhop_achv.spiked = u16cap(T.kill20Spiked);
    cowhop_achv.height = (unsigned)(best_height() > 0 ? best_height() : 0);
    int coins = G.coins + G.runCoins;
    cowhop_achv.coins = (unsigned)(coins > 0 ? coins : 0);
    cowhop_achv.green = u16cap(T.kill40Green);
    cowhop_achv.boxes = u16cap(T.open10box);
    cowhop_achv.frozen = u16cap(T.frozen10);
    cowhop_achv.hearts = u16cap(T.hearts6);
    cowhop_achv.jumpBest = u16cap(T.jumpBest);
    cowhop_achv.monsterBest = u16cap(T.monsterBest);
    cowhop_achv.rocketBest = u16cap(T.rocketBest);
    cowhop_achv.pets = (unsigned char)pets_owned();
    cowhop_achv.count = (unsigned char)trophies_count();
}

bool trophy_progress(int id, int* cur, int* target, const char** label) {
    static const char *RUN = "This run", *SESSION = "This session", *BEST = "Best this run";
    switch (id) {
    case 0:  *cur = best_height(); *target = 10000; *label = "Best height"; break;
    case 8:  *cur = best_height(); *target = 20000; *label = "Best height"; break;
    case 1:  *cur = T.death50; *target = 50; *label = SESSION; break;
    case 9:  *cur = T.kill20Spiked; *target = 20; *label = SESSION; break;
    case 2:  *cur = T.kill40Green; *target = 40; *label = RUN; break;
    case 5:  *cur = T.open10box; *target = 10; *label = RUN; break;
    case 11: *cur = T.frozen10; *target = 10; *label = RUN; break;
    case 13: *cur = T.hearts6; *target = 6; *label = RUN; break;
    case 3:  *cur = T.jumpBest; *target = 50; *label = BEST; break;
    case 6:  *cur = T.monsterBest; *target = 7; *label = BEST; break;
    case 12: *cur = T.rocketBest; *target = 5; *label = BEST; break;
    case 4:  *cur = G.coins + G.runCoins; *target = 10000; *label = "Coins"; break;
    case 10: *cur = pets_owned(); *target = 5; *label = "Pets"; break;
    default: return false;   // 7: sink the flying ship (done or not)
    }
    if (*cur < 0) *cur = 0;
    if (*cur > *target) *cur = *target;
    return true;
}

// ach[2..4][i]; hats from oAchievement Alarm_0, coins from Alarm_1. "We were just vibin :("
// promises 10 coins but the original never paid them out; here it does.
const TrophyDef TROPHIES[TROPHY_COUNT] = {
    { "Spacefaring Species", "Reach 10k height on campaign mode.", "a new space helmet", 5, 0 },
    { "What the hell?", "Die 50 times in one game session.", "5 cowbelly coins", -1, 5 },
    { "We were just vibin :(", "Stomp on 40 Greenbas in 1 run.", "10 cowbelly coins", -1, 10 },
    { "Blasting off again!", "Perform 50 consecutive jump boost combo.", "10 cowbelly coins", -1, 10 },
    { "Evil Corporation", "Have 10,000 coins in your possession.", "horns headgear", 4, 0 },
    { "Treasure Hunter", "Open 10 mystery boxes in one run.", "explorer hat", 13, 0 },
    { "Combo Master", "Stomp on 7 enemies without landing.", "a weird warrior helmet", 3, 0 },
    { "They both could have fit on the door!", "Sink the flying ship.", "captain's cap", 6, 0 },
    { "Deeeep Space", "Reach 20k height on campaign mode.", "super advanced helmet", 7, 0 },
    { "Gangsta", "Slay 20 spiked Greenbas in one session.", "backwards cap", 11, 0 },
    { "The very best", "Own 5 Pets.", "trainer hat", 12, 0 },
    { "Chill, friend", "Get frozen 10 times in 1 run.", "10 cowbelly coins", -1, 10 },
    { "Adrenaline Junkie", "Slay 5 enemies while on a rocket.", "10 cowbelly coins", -1, 10 },
    { "Lovestruck", "Collect 6 hearts in one run.", "lovestruck headgear", 17, 0 },
};
const int TROPHY_ORDER[TROPHY_COUNT] = { 0, 8, 2, 3, 4, 5, 6, 7, 1, 9, 10, 11, 12, 13 };

#define HAT_TROPHY 2   // "Trophy Helmet": a contest prize in the original; here, for getting all 14

int trophies_count(void) { int n = 0; for (int i = 0; i < TROPHY_COUNT; i++) n += T.got[i]; return n; }
unsigned trophies_mask(void) { unsigned m = 0; for (int i = 0; i < TROPHY_COUNT; i++) m |= (unsigned)T.got[i] << i; return m; }
void trophies_set_mask(unsigned m) {
    for (int i = 0; i < TROPHY_COUNT; i++) T.got[i] = (m >> i) & 1;
    for (int i = 0; i < TROPHY_COUNT; i++) if (T.got[i] && TROPHIES[i].hat >= 0) W.hat[TROPHIES[i].hat] = true;   // Alarm_0
    if (trophies_count() == TROPHY_COUNT) W.hat[HAT_TROPHY] = true;
}

void trophies_run_start(void) {   // oAchievement Room Start
    T.kill40Green = T.open10box = T.frozen10 = T.hearts6 = 0;
    T.jumpBoostCombo = T.monsterCombo = T.rocket5 = 0;
    T.jumpBest = T.monsterBest = T.rocketBest = 0;
    T.shipSink = false;
}

static void unlock(int i) {
    T.got[i] = true;
    if (TROPHIES[i].hat >= 0) W.hat[TROPHIES[i].hat] = true;
    G.cowCoins += TROPHIES[i].blueCoins;
    if (trophies_count() == TROPHY_COUNT) W.hat[HAT_TROPHY] = true;
    T.popId = i; T.popAlpha = 1;
    sfx_play(SND_ACHIEVEMENT, false, false);
    game_save();
}

void trophies_update(void) {
    achv_sync();   // every frame: unlocks, and trophies loaded from the save
    if (T.popAlpha > 0) T.popAlpha -= 0.003f;
    if (--T.checkTimer > 0) return;   // alarm[1] = 20
    T.checkTimer = 20;
    bool playing = G.gs == GS_PLAY || G.gs == GS_GAMEOVER;
    int pets = 0; for (int i = 0; i < PET_COUNT; i++) pets += W.pet[i];
    bool cond[TROPHY_COUNT] = {
        playing && G.height >= 10000,
        T.death50 >= 50,
        T.kill40Green >= 40,
        T.jumpBoostCombo >= 50,
        G.coins + G.runCoins >= 10000,
        T.open10box >= 10,
        T.monsterCombo >= 7,
        T.shipSink,
        playing && G.height >= 20000,
        T.kill20Spiked >= 20,
        pets >= 5,
        T.frozen10 >= 10,
        T.rocket5 >= 5,
        T.hearts6 >= 6,
    };
    for (int i = 0; i < TROPHY_COUNT; i++)
        if (!T.got[i] && cond[i]) { unlock(i); break; }   // one popup at a time; the rest follow
}

void trophies_draw_popup(void) {
    if (T.popAlpha <= 0) return;
    float a = T.popAlpha > 1 ? 1 : T.popAlpha, x = 8, y = TOP_H - 44;
    rect(x - 4, y - 4, 280, 40, C2D_Color32(20, 10, 50, (u8)(150 * a)));
    spr(SPR_UI_sAchievementBadge, T.popId, x, y, 1, 1, a);
    u32 col = C2D_Color32(255, 255, 255, (u8)(255 * a)), out = (COL_OUTLINE & 0x00FFFFFF) | ((u32)(u8)(255 * a) << 24);
    text("ACHIEVEMENT UNLOCKED", x + 40, y + 2, false, AL_LEFT, AL_TOP, col, out);
    text(TROPHIES[T.popId].title, x + 40, y + 17, false, AL_LEFT, AL_TOP, col, out);
}
