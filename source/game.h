// Cowhop 3DS - game state. All gameplay runs in the original 640x360 room
// coordinates so physics match the Android version; rendering scales by 0.5 (VS).
#pragma once
#include <stdbool.h>

#define ROOM_W 640
#define ROOM_H 360
#define MAX_ENTS 384
#define SERVER_VERSION 12   // used by the original chunk RNG seed

typedef enum { E_NONE, E_WALL, E_VANISH, E_BOX, E_SPIKE, E_COIN, E_DUST, E_SMOKE,
               E_EWALL,    // invisible copy of a platform that ground enemies patrol on (oEWall)
               E_ENEMY,    // oEnemy1..8 (etype)
               E_BULLET,   // oEnemy3's shot
               E_ECOIN,    // coins thrown out by enemies (oECoin gold / oEBCoin blue)
               E_FX,       // one-off animated effect (smoke, crit burst, explosion, ...)
               E_ITEM,     // oItemCollect: item popped out of a cow-belly box
               E_NUKE,     // oNuke: mom's sandals blast
               E_POTATO,   // popoato projectile
               E_SWORD,    // vibe checker slash
               E_SOIL,     // block of soil platform (oSoilBlock)
               E_CHEST,    // oTreasureChest
               E_BUFF,     // oBuffCollect: power-up orb from a chest
               E_PBULLET   // JK-47 bullet (oBulletJK47)
} EntKind;

#define BUFF_COUNT 7
extern const char* BUFF_NAMES[BUFF_COUNT];
extern const char* BUFF_DESCS[BUFF_COUNT];
enum { BUFF_SHIELD, BUFF_2XCOIN, BUFF_ROCKET, BUFF_WINGS, BUFF_HERMES, BUFF_HEART, BUFF_JK47 };

#define ITEM_COUNT 15
extern const char* ITEM_NAMES[ITEM_COUNT];
extern const char* ITEM_DESCS[ITEM_COUNT];

typedef struct {
    EntKind kind;
    float x, y;
    int   len;        // wall length in tiles (1..4)
    int   sprite;     // SPR_ index
    float frame;
    bool  activate, puffed, stepped;
    int   alarm, countDown, sub, animTimer;
    // coins / particles
    bool  succed;
    float spd, vx, vy, life;
    // enemies / effects
    int   etype;            // enemy 1..8, or ECoin: 0 gold / 1 blue
    int   facing;           // image_xscale
    float hsp, vsp, grv, hrv, movespd;
    bool  dormant;          // spawned early (look-ahead), wakes when it reaches its original spawn point
    float wakeY;
    bool  fired, canCollect, blink;
    int   timer, timer2;    // alarms
    float scale, alpha, dalpha, dscale, animSpd;
    bool  animOnce;
    float dir;              // bullet direction (degrees, GameMaker style: 0 = right, 90 = up)
    float angle, spin;      // image_angle (degrees) for rotating sprites
    // cow-belly box
    int   price, bump;
    bool  pop, prepop, poppable, masked;
} Ent;

typedef enum { P_ALIVE, P_DEAD, P_RESPAWN } PState;

typedef struct {
    PState state;
    float x, y, hsp, vsp, grav;
    float walkspd, jumpHeight;
    int   jumps, jumpSound, runTimer;
    bool  grounded;
    int   facing;          // 1 or -1
    int   sprite; float frame;
    int   timer, flashTimer; bool flash; // respawn ghost
    // enemy interaction (oPlayer): stomp boost, critical jump, freeze
    bool  boosted, landed;
    int   boostEndTimer, dashTimer;     // alarm[1] (boost ends after landing), alarm[0] (dust trail)
    int   criticalMoment, enemyBoostJumpCancel;
    bool  crit; float critAlpha; bool critCancel;   // oCriticalBoost aura
    int   frozen;                        // frames left frozen by an ice flyer (oFreeze)
    bool  horns;                         // horns of santa: hurt enemies while boosted
    // power-ups from chests (frames left; 30 s = 1800, rocket 240 + 60 tail)
    int   shieldT, coinT, wingsT, hermesT, jkT, rocketT, rocketTail;
    float jkAngle, jkRecoil; int jkFire; bool jkFiring;
    // skill: Mega Jump aura (oSkillMegaJump)
    bool  mega; float megaAlpha; bool megaCancel; int megaShake;
    int   potatoTimer, swordTimer;       // alarm[2] popoato / alarm[3] vibe checker
} Player;

typedef struct {
    bool left, right, jump, jumpRelease, skill;
} Controls;

// background (pEntityBG children + oBG): parallax objects move by percentMove of each scroll
typedef struct { bool active; int sprite; float x, y, spd, pm, alpha, frame; int facing; bool fadeIn, sink; float sinkSpd; } BgObj;
typedef struct { bool active; float x, y, life, maxLife; } Star;
// oPet: your active pet floats around you (statePetFollow)
typedef struct { bool active; int type; float x, y, hsp, vsp, heightVar, horizVar, frame; int side, sideTimer, facing, potatoT; } Pet;
#define MAX_STARS 48

typedef enum { GS_TITLE, GS_PLAY, GS_GAMEOVER, GS_INTRO } GameState;
// settings / radio / scores pages drawn over the menu or the paused game (oSettings pages)
// lifetime stats for the Stats page (saved as stat_<name>=value)
#define STATS_FIELDS(X) X(runs) X(heightTotal) X(frames) X(coins) X(cowCoins) X(stomps) X(boxes) \
                        X(chests) X(hearts) X(jumps) X(skills) X(deaths) X(bestCombo)
typedef struct {
#define X(n) int n;
    STATS_FIELDS(X)
#undef X
} Stats;
extern Stats ST;

typedef enum { PG_NONE, PG_TOP, PG_AUDIO, PG_CONTROLS, PG_QUIT, PG_RADIO, PG_SCORES, PG_DISPLAY, PG_WARDROBE, PG_PETS, PG_SHOP, PG_EXCHANGE, PG_TROPHIES, PG_REWARDS, PG_SECRET, PG_CREDITS, PG_COUNT } Page;

typedef struct {
    int musicVol, sfxVol;      // 0..100 (original defaults 30)
    bool jumpRelease;          // "Full Jump Control": release jump to cut the jump short
    bool touchControls;        // on-screen left/right/jump buttons like the mobile version
    int currentMusic; bool loopMusic;
    int gapPreset;             // index into GAP_PRESETS (0 = off)
    int screenGap;             // hidden screen px between the screens (0..160)
    bool topPlay;              // play on the top screen (3D), the touch screen becomes a dashboard
    bool personalRadio;        // PERSONAL RADIO (your SD songs) instead of COWHOP RADIO
    int stationTrack[2];       // last track played on each station (-1 = none yet)
} Settings;

typedef struct {
    GameState gs;
    Page page;
    Settings set;
    char toast[96]; int toastTimer;
    char notify[160]; int notifyGuard;           // oNotifications: full-screen message, tap / A / B to close
    int rewardDay, rewardStreak, rewardClaimed;  // daily rewards: last day played, streak 1-7, days claimed
    Ent ents[MAX_ENTS];
    Player p;
    // oChunk
    float chunkY, yy;
    int currentChunk, chunkName, prevChunk;
    int height, personalBest, coins, runCoins, health;
    int lastRunCoins;
    int runStartBest;                  // personal best when this run began (NEW BEST! check)                  // coins banked at the end of the last run (game over screen)
    float difficulty; int biome;
    unsigned int rngSeed;
    int deathTimer;       // frames until respawn / game over
    int shake; float shakeAmt;
    float bgScroll;       // total scroll, for parallax
    int frameCount;
    int goldbaCounter, skillCounter, cowCoins;
    // items (oItem) - reset every run
    int item[ITEM_COUNT];
    int itemOrder[ITEM_COUNT], itemOrderCount;   // displayItem: icons in pick-up order
    int itemMsg; float itemMsgAlpha;             // name/description popup
    int itemMsgKind;                             // popup shows 0 an item, 1 a power-up, 2 the rare spotiba
    int chestCounter, heartsPicked;
    bool skillBlinkActive, skillBlink; int skillBlinkTimer;
    int nukesPicked, boxOpened, boxCounter;
    int maxJumps;
    float normalWalk, boostedWalk, normalJump, boostedJump;
    // background
    float skyY;                       // oBG: y = 500 + height/5 (gradient's bottom edge)
    BgObj city, mountains, rocket;    // starting scenery (oCity, oMountains, oBG_Rocket)
    BgObj bgObj;                      // oChunk_generateBG: one bird/plane/ship/island/planet at a time
    Star stars[MAX_STARS]; bool starEmit;
    Pet pet;
    bool newBest;
    bool introSeen;                    // intro cutscene watched once
} Game;

extern Game G;

void game_init(void);
void game_start_run(void);
void game_update(const Controls* c);
void game_save(void);
void game_load(void);
void game_toast(const char* msg);
void game_notify(const char* msg);    // scrNotify
// daily rewards (oReward): the streak is counted with the 3DS clock instead of the old server
#define REWARD_DAYS 7
extern const int REWARD_COINS[REWARD_DAYS];
void rewards_check(long today);       // days since 1970, call once at boot
bool rewards_available(void);
int  rewards_claim(void);             // returns the Cowbelly coins given
void game_end_run(void);
void game_bank_run(bool quitting);   // keep coins / best of a run that may not finish
