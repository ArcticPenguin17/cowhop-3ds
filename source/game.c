// Cowhop 3DS - core gameplay, re-implemented from the original GameMaker
// bytecode (oPlayer, oWall, oVanishBox, oSpike, oCoin, oChunk, oPlayerRespawn,
// oEnemy1-8, objectCreator, oCriticalBoost, oFreeze, oBullet, oECoin/oEBCoin).
#include "game.h"
#include "sprites.h"
#include "chunks.h"
#include "audio.h"
#include "skins.h"
#include "trophies.h"
#include "menu.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <sys/stat.h>

Game G;

// oItem: the 15 passive items cow-belly boxes give
const char* ITEM_NAMES[ITEM_COUNT] = { "whoopie cushion", "cow-zys", "ugly spring", "coin succ",
    "blue leafed clover", "mom's sandals", "cowbelly coin", "popoato", "helium tank", "midas gauntlet",
    "horns of santa", "block of soil", "crying nimbus", "vibe checker", "poop sock" };
// oBuffCollect: power-ups from treasure chests
const char* BUFF_NAMES[BUFF_COUNT] = { "Shield", "2x Coin", "Big Jetpack", "Penguin Wings", "Hermes Foot", "Heart", "JK-47" };
const char* BUFF_DESCS[BUFF_COUNT] = { "Invulnerable to enemies.", "Double coins collected.", "brrrrrrrrrrrrrrrrrrrr",
    "Huge jump and speed boost.", "You cannot fall.", "You feel a bit healthier.", "brt brt brt brt brt" };
const char* ITEM_DESCS[ITEM_COUNT] = { "gain an extra jump", "run a bit faster", "jump a bit higher",
    "collect coins from a distance", "increase chance of power ups", "I swear Timmy did it!",
    "the currency of other dimensions", "throw random potatoes", "get longer respawn boosts",
    "turn enemies into gold", "boosted jumps hurt enemies", "place a block of soil under you",
    "get higher boost off enemies", "chance to melee attack enemies", "enemies are slowed by the stench" };

static float frand(float a, float b) { return a + (b - a) * (rand() / (float)RAND_MAX); }
static int   sgn(float v) { return (v > 0) - (v < 0); }
static float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

// ---- original deterministic RNG (utils: rngSetSeed / rngGetNumber / rngGetRange)
static int rng_get_number(int n) {
    if (n == 0) return 0;
    const long long a = 16807, m = 2147483647, q = 127773, r = 2836;
    long long s = G.rngSeed;
    long long hi = s / q, lo = s % q;
    s = a * lo - r * hi;
    if (s <= 0) s += m;
    G.rngSeed = (unsigned int)s;
    return (int)(s % n);
}
static int rng_get_range(int lo, int hi) { return lo + rng_get_number(hi - lo); }

// ---- entities
static Ent* ent_new(EntKind k, float x, float y) {
    for (int i = 0; i < MAX_ENTS; i++) if (G.ents[i].kind == E_NONE) {
        Ent* e = &G.ents[i]; memset(e, 0, sizeof *e);
        e->kind = k; e->x = x; e->y = y; e->alarm = -1;
        return e;
    }
    return NULL;
}

static void spawn_dust(float x, float y, int n) {
    for (int i = 0; i < n; i++) {
        Ent* d = ent_new(E_DUST, x + frand(-2, 2), y);
        if (!d) return;
        d->sprite = SPR_sDust; d->vy = frand(-1.0f, -0.5f);
    }
}

static void spawn_object(int obj, float x, float y) {
    Ent* e = NULL;
    switch (obj) {
    case OBJ_oWall: case OBJ_oWall1: case OBJ_oWall2: case OBJ_oWall3: case OBJ_oWall4: {
        int len = obj == OBJ_oWall4 ? 4 : obj == OBJ_oWall3 ? 3 : obj == OBJ_oWall2 ? 2 : 1;
        // oWall skin = global.biome at creation: 1 sBar, 2 sCloud, 3 sAsteroid
        static const int SKINS[3][4] = {
            { SPR_sBar1, SPR_sBar2, SPR_sBar3, SPR_sBar4 },
            { SPR_sCloud1, SPR_sCloud2, SPR_sCloud3, SPR_sCloud4 },
            { SPR_sAsteroid1, SPR_sAsteroid2, SPR_sAsteroid3, SPR_sAsteroid4 } };
        e = ent_new(E_WALL, x, y); if (!e) return;
        e->len = len;
        int b = G.biome < 1 ? 1 : G.biome > 3 ? 3 : G.biome;
        e->sprite = SKINS[b - 1][len - 1];
        e->sub = rand() % 2; e->animTimer = 60;
        if (obj != OBJ_oWall) {   // oWall1..4 also create an oEWall that enemies walk on
            Ent* w = ent_new(E_EWALL, x, y);
            if (w) w->len = len;
        }
        break; }
    case OBJ_oVanishBox:
        e = ent_new(E_VANISH, x, y); if (!e) return;
        e->len = 1; e->sprite = SPR_sVanishBox;
        e->countDown = G.height < 6000 ? 30 : G.height < 10000 ? 20 : G.height < 15000 ? 10 : 5;
        break;
    case OBJ_oBox:   // cow-belly block: costs coins, bump it twice from below to pop out an item
        if (G.p.rocketT > 0) return;   // oBox Create: no boxes while the jetpack is going
        e = ent_new(E_BOX, x, y); if (!e) return;
        e->len = 1; e->sprite = SPR_sCowBellyBlock;
        e->price = 99 + 80 * G.boxOpened;
        break;
    case OBJ_oSpike:
        e = ent_new(E_SPIKE, x, y); if (!e) return;
        e->sprite = SPR_sSpike;
        break;
    case OBJ_oCoin:
        e = ent_new(E_COIN, x, y); if (!e) return;
        e->sprite = SPR_sCoin; e->frame = rand() % 4; e->spd = 8;
        break;
    default: break;  // enemies etc. come in phase 2
    }
}

// slotsAhead = 1 is where the original spawns (-360..0). We keep LOOKAHEAD chunks
// spawned above that so nothing ever appears out of thin air on the top screen, even
// with the largest screen gap (top view can reach y = -920).
#define LOOKAHEAD 4
static void create_chunk(int idx, int slotsAhead) {
    const ChunkPiece* c = CHUNKS[idx];
    for (int i = 0; i < CHUNK_LEN[idx]; i++)
        spawn_object(c[i].obj, c[i].gx * 32.0f, c[i].gy * 32.0f - ROOM_H * slotsAhead);
}

// pick the chunk for slot n exactly like the original oChunk step would
// (seed = SERVER_VERSION*1234 + n, difficulty window from the height at that point)
static int pick_chunk_for_slot(int slot) {
    static const int TIERS[][3] = {
        {300,0,4},{1000,3,8},{2000,5,10},{3000,7,12},{4000,9,14},{5000,11,16},{6000,13,18},
        {7000,15,20},{8000,17,22},{9000,19,24},{10000,21,26},{11000,23,28},{12000,25,30},
        {13000,27,32},{14000,29,34},{15000,31,36},{16000,33,38},{17000,35,40},{18000,37,42},
        {19000,39,44},{20000,41,46},{22000,43,48},{24000,45,50},{26000,47,52},{28000,49,54},
        {30000,51,56},{0x7fffffff,53,59} };
    G.rngSeed = SERVER_VERSION * 1234 + slot;
    int h = slot * (ROOM_H / 8) - 1;   // height the original would have had at that spawn
    int i = 0;
    for (unsigned t = 0; t < sizeof TIERS / sizeof TIERS[0]; t++)
        if (h < TIERS[t][0]) { i = rng_get_range(TIERS[t][1], TIERS[t][2]); break; }
    return i >= CHUNK_COUNT ? CHUNK_COUNT - 1 : i;
}

// ---- collision helpers (GameMaker bboxes, right/bottom exclusive)
typedef struct { float l, t, r, b; } Rect;
static Rect player_rect(float x, float y) { return (Rect){ x - 11, y - 40, x + 11, y }; }
static bool overlap(Rect a, Rect b) { return a.l < b.r && a.r > b.l && a.t < b.b && a.b > b.t; }
static bool is_solid_kind(EntKind k) { return k == E_WALL || k == E_VANISH || k == E_BOX || k == E_SOIL; }
static Rect wall_rect(const Ent* e) {
    if (e->kind == E_WALL) {   // mask = the skin sprite's bbox (asteroids are shorter/thinner)
        const SpriteDef* s = &SPRITES[e->sprite];
        return (Rect){ e->x + s->bbl, e->y + s->bbt, e->x + s->bbr + 1, e->y + s->bbb + 1 };
    }
    if (e->kind == E_SOIL) return (Rect){ e->x - 16, e->y + 4, e->x + 16, e->y + 32 };   // origin (16,0)
    float top = e->kind == E_VANISH ? 3 : e->kind == E_BOX ? 2 : 4;
    return (Rect){ e->x, e->y + top, e->x + e->len * 32, e->y + 32 };
}
// place_meeting(x, y, oWall) for the player: only "activated" walls are solid
static bool wall_meet(float x, float y) {
    Rect pr = player_rect(x, y);
    for (int i = 0; i < MAX_ENTS; i++) {
        Ent* e = &G.ents[i];
        if (is_solid_kind(e->kind) && e->activate && overlap(pr, wall_rect(e))) return true;
    }
    return false;
}
static bool wall_meet_any(float x, float y) {   // ignores activation (respawn ghost check)
    Rect pr = player_rect(x, y);
    for (int i = 0; i < MAX_ENTS; i++) {
        Ent* e = &G.ents[i];
        if (is_solid_kind(e->kind) && overlap(pr, wall_rect(e))) return true;
    }
    return false;
}

static void screen_shake(float amt, int frames) { G.shakeAmt = amt; G.shake = frames; }

// world scrolls down instead of the camera moving up (pEntity / oChunk y -= vsp)
static void scroll_world(float d) {
    for (int i = 0; i < MAX_ENTS; i++) if (G.ents[i].kind != E_NONE) G.ents[i].y += d;
    G.chunkY += d; G.yy += d; G.bgScroll += d;
    G.pet.y += d / 2;   // with (oPet) y -= vsp / 2
    BgObj* bg[4] = { &G.city, &G.mountains, &G.rocket, &G.bgObj };
    for (int i = 0; i < 4; i++) if (bg[i]->active) bg[i]->y += d * bg[i]->pm;   // with (pEntityBG) y -= vsp * percentMove
}

// ---- background (BG_Generation: oChunk_initBG / oChunk_generateBG)
typedef struct { int sprite; float spd; bool planet; float pm; } BgItem;
static const BgItem BG_ITEMS[13] = {
    { SPR_sBG_birds, 0.2f, false, 0.15f },  { SPR_sBG_Cessna, 0.3f, false, 0.1f },
    { SPR_sBG_Boeing, 0.3f, false, 0.1f },  { SPR_sBG_Airship, 0.1f, false, 0.05f },
    { SPR_sBG_Dutchman, 0.07f, false, 0.035f },
    { SPR_sBG_Planet1, 0, true, 0.025f }, { SPR_sBG_Planet2, 0, true, 0.025f }, { SPR_sBG_Planet3, 0, true, 0.025f },
    { SPR_sBG_Planet4, 0, true, 0.025f }, { SPR_sBG_Planet5, 0, true, 0.025f }, { SPR_sBG_Planet6, 0, true, 0.025f },
    { SPR_sBG_FloatingIsland, 0, true, 0.05f }, { SPR_sBG_FloatingIsland2, 0, true, 0.05f } };

static void bg_generate(void) {   // only when no pEntityBG exists (the start scenery counts)
    if (G.city.active || G.mountains.active || G.rocket.active || G.bgObj.active) return;
    int h = G.height, o;
    if (h < 500) o = 0;
    else if (h < 2000) o = rand() % 2 ? 1 : 0;
    else if (h < 5000) o = rand() % 2 ? 2 : 0;
    else if (h < 7000) o = rand() % 2 ? 12 : 11;
    else if (h < 9000) o = 3;
    else if (h < 10000) o = 4;
    else o = 5 + rand() % 6;
    const BgItem* it = &BG_ITEMS[o];
    BgObj* b = &G.bgObj;
    memset(b, 0, sizeof *b);
    b->active = true; b->sprite = it->sprite; b->spd = it->spd; b->pm = it->pm;
    b->facing = rand() % 2 ? 1 : -1; b->alpha = 1; b->y = 0;
    float xbuff = SPRITES[it->sprite].w / 2.0f;
    if (!it->planet) b->x = b->facing == -1 ? ROOM_W + xbuff : -xbuff;   // flies in from the side
    else {
        b->x = frand(128, ROOM_W - 128);
        // the original pops planets/islands in at the room's top edge, which is in plain view
        // on the 3DS top screen, so they fade in instead
        b->alpha = 0; b->fadeIn = true;
    }
}

static void bg_update(void) {
    float hc = (G.currentChunk * ROOM_H + G.chunkY) / 8;   // continuous height
    G.skyY = 500 + hc / 5;
    BgObj* bg[4] = { &G.city, &G.mountains, &G.rocket, &G.bgObj };
    for (int i = 0; i < 4; i++) {
        BgObj* b = bg[i];
        if (!b->active) continue;
        if (b->sink) {   // pEntityBG Step: stop, sink faster and faster, swap to the sinking sprite
            b->spd = 0; b->sinkSpd = fmaxf(0.3f, b->sinkSpd + 0.02f); b->y += b->sinkSpd;
            b->sprite = SPR_sBG_DutchmanSink; T.shipSink = true;
        }
        b->x += b->spd * b->facing;
        b->frame += SPRITES[b->sprite].speed / 60.0f;
        if (b->fadeIn && b->alpha < 1) b->alpha = fminf(1, b->alpha + 1 / 90.0f);
        if (b->y > 500) b->active = false;
    }
    // stars twinkle once you're past 9500 m (oChunk particle stream, ~1 per 13 frames)
    if (G.height > 9500) G.starEmit = true;
    for (int i = 0; i < MAX_STARS; i++) if (G.stars[i].active && --G.stars[i].life <= 0) G.stars[i].active = false;
    if (G.starEmit && rand() % 13 == 0)
        for (int i = 0; i < MAX_STARS; i++) if (!G.stars[i].active) {
            Star* s = &G.stars[i];
            s->active = true; s->x = frand(0, ROOM_W); s->y = frand(-1000, ROOM_H);   // whole tall view
            s->maxLife = s->life = frand(300, 400);
            break;
        }
}

// ---- one-off effects (oEnemySmoke, oCritEffect, oMuzzle, sExplode, ...)
static Ent* fx(int spr, float x, float y, float scale, bool animOnce) {
    Ent* e = ent_new(E_FX, x, y);
    if (!e) return NULL;
    e->sprite = spr; e->scale = scale; e->alpha = 1; e->animOnce = animOnce;
    e->animSpd = SPRITES[spr].speed / 60.0f; e->facing = 1;
    return e;
}
static void enemy_smoke(float x, float y) { fx(SPR_sSmoke, x, y, 1.4f, true); }

// ---- enemies
static const int ENEMY_SPRITE[9] = { 0, SPR_sEnemy1, SPR_sEnemy2, SPR_sEnemy3, SPR_sEnemy4,
                                     SPR_sEnemy5, SPR_sEnemy6, SPR_sEnemy7, SPR_sEnemy8 };
static const int ENEMY_XP[9] = { 0, 2, 3, 6, 5, 10, 10, 5, 2 };

static Ent* spawn_enemy(int t, float x, float y, float diff) {
    Ent* e = ent_new(E_ENEMY, x, y);
    if (!e) return NULL;
    e->etype = t; e->sprite = ENEMY_SPRITE[t];
    e->facing = rand() % 2 ? 1 : -1;
    e->frame = rand() % 2;
    switch (t) {
    case 1: case 4: case 5: case 7:          // walkers
        e->movespd = 0.7f; e->hsp = rand() % 2 ? 1 : -1; break;
    case 2:                                  // homing flyer, half of them the faster purple kind
        e->movespd = 0.75f * diff; e->grv = 0.1f; e->hrv = 0.01f;
        if (rand() % 100 < 50) { e->sprite = SPR_sEnemy2b; e->movespd *= 1.5f; }
        break;
    case 3: e->timer = 90; break;            // turret: aims every 90 frames
    case 6:                                  // ice flyer: 8 s lifetime, sparkles
        e->movespd = 0.7f * diff; e->grv = 0.1f; e->hrv = 0.01f;
        e->timer = 20; e->timer2 = 480; e->blink = true; break;
    case 8:                                  // bird: flies straight, turns at the room edges
        e->movespd = 1.5f * diff; e->facing = x > ROOM_W / 2 ? -1 : 1; break;
    }
    if (t != 3) e->movespd *= 1 - G.item[14] * 0.25f;   // poop sock: enemies slowed by the stench
    return e;
}

// sprite bbox in world space, mirrored when facing left (GameMaker image_xscale = -1)
static Rect spr_rect(int spr, float x, float y, int facing, float scale) {
    const SpriteDef* s = &SPRITES[spr];
    float l = (s->bbl - s->ox) * scale, r = (s->bbr + 1 - s->ox) * scale;
    if (facing < 0) { float t = l; l = -r; r = -t; }
    return (Rect){ x + l, y + (s->bbt - s->oy) * scale, x + r, y + (s->bbb + 1 - s->oy) * scale };
}
static Rect enemy_rect(const Ent* e) { return spr_rect(e->sprite, e->x, e->y, e->facing, 1); }

static bool ewall_meet(Rect r) {
    for (int i = 0; i < MAX_ENTS; i++) {
        Ent* w = &G.ents[i];
        if (w->kind == E_EWALL && overlap(r, (Rect){ w->x, w->y + 4, w->x + 32 * w->len, w->y + 32 })) return true;
    }
    return false;
}

static void ecoin(float x, float y, int blue) {   // oECoin / oEBCoin burst out, then home in
    Ent* c = ent_new(E_ECOIN, x, y);
    if (!c) return;
    c->etype = blue; c->sprite = blue ? SPR_sBlueCoin : SPR_sCoin;
    float sp = frand(4, 8), d = frand(45, 135) * 3.14159265f / 180;
    c->vx = cosf(d) * sp; c->vy = -sinf(d) * sp;
    c->timer = 20; c->spd = 8; c->frame = rand() % 4;
}

// enemy -> oEnemySmoke (instance_change runs the enemy's Destroy event: drops + skill xp)
static void enemy_kill(Ent* e) {
    switch (e->etype) {
    case 4:   // goldba: a fountain of coins
        if (e->canCollect && e->y > 0) { int n = 15 + rand() % 16; for (int i = 0; i < n; i++) ecoin(e->x, e->y, 0); }
        break;
    case 7:   // rare spotiba: blue coins
        if (e->y > 0) {   // 5 blue coins + the item popup: "visited by rare spotiba!"
            for (int i = 0; i < 5; i++) ecoin(e->x, e->y, 1);
            G.itemMsg = 0; G.itemMsgKind = 2; G.itemMsgAlpha = 0.8f;
        }
        break;
    }
    if (e->etype == 5 && e->y > 0) T.kill20Spiked++;          // oEnemy5 Destroy
    if (e->etype == 1 || e->etype == 2 || e->etype == 5) {   // oEnemy1/oEnemy2 Destroy event
        if (e->y < (e->etype == 2 ? 380 : 430)) {
            if (rand() % 100 < 4 + (W.pet_ == PET_CHICKEN ? 2 : 0)) {   // blue item coin (oBCoin), lucky chicken
                Ent* b = ent_new(E_ECOIN, e->x - 18, e->y - 22);
                if (b) { b->etype = 2; b->sprite = SPR_sBlueCoin; b->timer = 30; b->spd = 8; b->scale = 1.5f; }
            }
            for (int i = 0; i < G.item[9] * 4; i++) ecoin(e->x, e->y, 0);   // midas gauntlet
        }
    }
    if (e->etype != 3 && e->etype != 6 && e->etype != 8) G.skillCounter = G.skillCounter + ENEMY_XP[e->etype] > 100 ? 100 : G.skillCounter + ENEMY_XP[e->etype];
    enemy_smoke(e->x, e->y);
    e->kind = E_NONE;
}

// scrEnemyBoostPlayer: stomping an enemy launches you and opens the critical-jump window
static void enemy_boost_player(Ent* e, float vsp) {
    Player* p = &G.p;
    T.monsterCombo++; ST.stomps++;
    if (T.monsterCombo > ST.bestCombo) ST.bestCombo = T.monsterCombo;
    if (e->etype == 1) T.kill40Green++;      // oEnemy1 Collision (stomp)
    if (p->rocketT > 0) T.rocket5++;         // instance_exists(oRocketBuff)
    screen_shake(3, 15);
    enemy_kill(e);
    p->vsp = vsp * (W.pet_ == PET_SPAGHETTI ? 1.5f : 1)                  // flying spaghetti
                 * (1 + G.item[12] * 0.3f) * (p->wingsT > 0 ? 1.4f : 1);   // crying nimbus, wings
    if (G.item[10]) p->horns = true;          // horns of santa: boosted jumps hurt enemies
    p->jumps = G.maxJumps - 1;
    p->jumpSound = 1;
    sfx_play(SND_ENEMY_HIT, false, false);
    p->boosted = true;
    p->dashTimer = 5;
    p->criticalMoment = 5;
    p->enemyBoostJumpCancel = 15;
}

// objectCreator: a 32x32 probe sweeps the band y -180..-32 cell by cell (left to right,
// row by row) and drops the enemy on the first oEWall it touches
static Ent* find_spawn_ewall(float yOff) {
    float x = 0, y = -180;
    for (;;) {
        Rect cell = { x, y + yOff, x + 32, y + yOff + 32 };
        for (int i = 0; i < MAX_ENTS; i++) {
            Ent* w = &G.ents[i];
            if (w->kind == E_EWALL && overlap(cell, (Rect){ w->x, w->y + 4, w->x + 32 * w->len, w->y + 32 })) return w;
        }
        x += 32;
        if (x >= ROOM_W - 32) { x = 0; y += 32; }
        if (y > -32) return NULL;
    }
}

// scrCreateFlyingEnemy + scrCreateGroundEnemy for one chunk slot. Uses the chunk's seeded
// RNG right after the chunk pick, exactly like oChunk's step. Enemies are created
// "slotsAhead" chunks early and sleep until they reach their original spawn point.
static void enemies_for_slot(int slot, int slotsAhead) {
    if (G.p.state == P_RESPAWN) return;
    int h = slot * (ROOM_H / 8) - 1;
    float diff = 0.7f + h * 0.0001f;
    float off = -(slotsAhead - 1) * (float)ROOM_H;
    Ent* e = NULL;

    int c = rng_get_number(100);
    if (c <= 30 * diff)                    e = spawn_enemy(8, frand(10, ROOM_W - 10), frand(-200, -100) + off, diff);
    else if (c <= 60 * diff && h > 2500)   e = spawn_enemy(2, frand(20, ROOM_W - 20), -150 + off, diff);
    else if (c <= 70 * diff && h > 5000)   e = spawn_enemy(6, frand(20, ROOM_W - 20), -150 + off, diff);
    if (e) { e->dormant = true; e->wakeY = e->y - off; }

    // scrCreateBox: after enough climbing (boxCounter +1 per 8 px), 50% chance the ground
    // spawn becomes a cow-belly box floating 108 px above a platform instead of an enemy
    int criteria = h > 30000 ? 3000 : h > 10000 ? 2000 : 1000;
    int ahead = (slotsAhead - 1) * (ROOM_H / 8);
    if (G.boxCounter + ahead > criteria && rand() % 101 <= 50) {
        Ent* w = find_spawn_ewall(off);
        if (w) spawn_object(OBJ_oBox, w->x + 16 * w->len - 16, w->y - 108);
        int bc = G.boxCounter + ahead - 500;   // oBox Create: boxCounter = max(boxCounter - 500, 0)
        G.boxCounter = (bc > 0 ? bc : 0) - ahead;
        return;
    }
    // treasure chest: 5% (+5% per clover) once ~1000 counter has built up (+150 per clover)
    {
        bool chestExists = false;
        for (int i = 0; i < MAX_ENTS; i++) if (G.ents[i].kind == E_CHEST) chestExists = true;
        int luck = G.item[4] * 5, counter = G.chestCounter + ahead + G.item[4] * 150;
        if (rand() % 101 < 5 + luck && !chestExists && counter >= 1000) {
            Ent* w = find_spawn_ewall(off);
            if (w) {
                Ent* ch = ent_new(E_CHEST, w->x + 16 * w->len, w->y + 2);
                if (ch) {
                    ch->sprite = SPR_sTreasureChest;
                    if (h > 10000) { ch->sub = 1; Ent* b = ent_new(E_BUFF, ch->x, ch->y - 20); if (b) b->vsp = -4; }
                }
            }
            G.chestCounter = -ahead;
            return;
        }
    }
    c = rng_get_number(100);
    if (c <= 50 * diff) {
        Ent* w = find_spawn_ewall(off);
        if (!w) return;
        float x = w->x + 16 * w->len, y = w->y + 4;
        int t;
        if (w->len == 1) t = 3;                       // single tiles get a turret
        else if (rand() % 100 < 10) {                 // goldba, at most one per ~500 m climbed
            if (G.goldbaCounter + (slotsAhead - 1) * (ROOM_H / 8) < 500) return;
            G.goldbaCounter = -(slotsAhead - 1) * (ROOM_H / 8);
            t = 4;
        } else {
            int ch = rand() % 100;                    // oEnemy1 Create: 1% spotiba, 9% spiked
            t = ch < 1 ? 7 : ch < 10 ? 5 : 1;
        }
        e = spawn_enemy(t, x, y, diff);
        if (e) { e->dormant = true; e->wakeY = y - off; if (t == 4) e->canCollect = true; }
    }
}

// ---- save
#define SAVE_DIR  "sdmc:/3ds/cowhop"
#define SAVE_PATH SAVE_DIR "/save.txt"
#define SAVE_TMP  SAVE_DIR "/save.tmp"
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
// a hand-edited or damaged save must never index past a table
static void save_sanitize(void) {
    G.coins = G.coins < 0 ? 0 : G.coins; G.cowCoins = G.cowCoins < 0 ? 0 : G.cowCoins;
    G.personalBest = G.personalBest < 0 ? 0 : G.personalBest;
    G.set.musicVol = clampi(G.set.musicVol, 0, 100); G.set.sfxVol = clampi(G.set.sfxVol, 0, 100);
    G.set.gapPreset = clampi(G.set.gapPreset, 0, GAP_PRESET_COUNT - 1); G.set.screenGap = clampi(G.set.screenGap, 0, GAP_MAX);
    W.skin[0] = true; W.hat[0] = true;
    if (W.head < 0 || W.head >= SKIN_COUNT || !skin_fits(W.head, SLOT_HEAD)) W.head = 0;
    if (W.body < 0 || W.body >= SKIN_COUNT || !skin_fits(W.body, SLOT_BODY)) W.body = 0;
    if (W.hands < 0 || W.hands >= SKIN_COUNT || !skin_fits(W.hands, SLOT_HANDS)) W.hands = 0;
    if (W.feet < 0 || W.feet >= SKIN_COUNT || !skin_fits(W.feet, SLOT_FEET)) W.feet = 0;
    if (W.hat_ < 0 || W.hat_ >= HEADITEM_COUNT || !W.hat[W.hat_]) W.hat_ = 0;
    if (W.pet_ < -1 || W.pet_ >= PET_COUNT || (W.pet_ >= 0 && !W.pet[W.pet_])) W.pet_ = -1;
    G.rewardStreak = clampi(G.rewardStreak, 0, REWARD_DAYS); G.rewardClaimed = clampi(G.rewardClaimed, 0, REWARD_DAYS);
}
void game_load(void) {
    G.set = (Settings){ 30, 30, false, false, 0, false, 0, 0 };
    G.set.stationTrack[0] = G.set.stationTrack[1] = -1;
    wardrobe_defaults();
    FILE* f = fopen(SAVE_PATH, "r");
    if (!f) f = fopen(SAVE_TMP, "r");   // the game was switched off right in the middle of saving
    if (!f) return;
    char key[32]; int v; unsigned trophyMask = 0;
    while (fscanf(f, " %31[^=]=%d", key, &v) == 2) {
        if (!strcmp(key, "best")) G.personalBest = v;
        else if (!strcmp(key, "coins")) G.coins = v;
        else if (!strcmp(key, "cowcoins")) G.cowCoins = v;
        else if (!strcmp(key, "musicvol")) G.set.musicVol = v;
        else if (!strcmp(key, "sfxvol")) G.set.sfxVol = v;
        else if (!strcmp(key, "jumprelease")) G.set.jumpRelease = v;
        else if (!strcmp(key, "touchcontrols")) G.set.touchControls = v;
        else if (!strcmp(key, "music")) G.set.currentMusic = v;
        else if (!strcmp(key, "loopmusic")) G.set.loopMusic = v;
        else if (!strcmp(key, "personalradio")) G.set.personalRadio = v;
        else if (!strcmp(key, "topplay")) G.set.topPlay = v;
        else if (!strcmp(key, "track0")) G.set.stationTrack[0] = v;
        else if (!strcmp(key, "track1")) G.set.stationTrack[1] = v;
        else if (!strcmp(key, "gappreset")) G.set.gapPreset = v;
        else if (!strcmp(key, "gap")) G.set.screenGap = v;
        else if (!strcmp(key, "skins"))  { for (int i = 0; i < SKIN_COUNT; i++) W.skin[i] = (v >> i) & 1; }
        else if (!strcmp(key, "hats"))   { for (int i = 0; i < HEADITEM_COUNT; i++) W.hat[i] = (v >> i) & 1; }
        else if (!strcmp(key, "pets"))   { for (int i = 0; i < PET_COUNT; i++) W.pet[i] = (v >> i) & 1; }
        else if (!strcmp(key, "wearhead")) W.head = v;
        else if (!strcmp(key, "wearbody")) W.body = v;
        else if (!strcmp(key, "wearhands")) W.hands = v;
        else if (!strcmp(key, "wearfeet")) W.feet = v;
        else if (!strcmp(key, "wearhat")) W.hat_ = v;
        else if (!strcmp(key, "pet")) W.pet_ = v;
        else if (!strcmp(key, "trophies")) trophyMask = (unsigned)v;
        else if (!strcmp(key, "introseen")) G.introSeen = v;
        else if (!strcmp(key, "rewardday")) G.rewardDay = v;
#define X(n) else if (!strcmp(key, "stat_" #n)) ST.n = v < 0 ? 0 : v;
        STATS_FIELDS(X)
#undef X
        else if (!strcmp(key, "streak")) G.rewardStreak = v;
        else if (!strcmp(key, "rewardclaimed")) G.rewardClaimed = v;
    }
    fclose(f);
    trophies_set_mask(trophyMask);
    save_sanitize();
}
Stats ST;

void game_save(void) {
    mkdir("sdmc:/3ds", 0777); mkdir(SAVE_DIR, 0777);
    // write a new file first and swap it in, so switching off mid-save can't wipe your progress
    FILE* f = fopen(SAVE_TMP, "w");
    if (!f) return;
    fprintf(f, "rewardday=%d\nstreak=%d\nrewardclaimed=%d\ntopplay=%d\n", G.rewardDay, G.rewardStreak, G.rewardClaimed, G.set.topPlay);
#define X(n) fprintf(f, "stat_" #n "=%d\n", ST.n);
    STATS_FIELDS(X)
#undef X
    fprintf(f, "cowcoins=%d\ntrophies=%u\nintroseen=%d\npersonalradio=%d\ntrack0=%d\ntrack1=%d\n", G.cowCoins, trophies_mask(),
        G.introSeen, G.set.personalRadio, G.set.stationTrack[0], G.set.stationTrack[1]);
    int sk = 0, ht = 0, pt = 0;
    for (int i = 0; i < SKIN_COUNT; i++) sk |= W.skin[i] << i;
    for (int i = 0; i < HEADITEM_COUNT; i++) ht |= W.hat[i] << i;
    for (int i = 0; i < PET_COUNT; i++) pt |= W.pet[i] << i;
    fprintf(f, "skins=%d\nhats=%d\npets=%d\nwearhead=%d\nwearbody=%d\nwearhands=%d\nwearfeet=%d\nwearhat=%d\npet=%d\n",
        sk, ht, pt, W.head, W.body, W.hands, W.feet, W.hat_, W.pet_);
    fprintf(f, "best=%d\ncoins=%d\nmusicvol=%d\nsfxvol=%d\njumprelease=%d\ntouchcontrols=%d\nmusic=%d\nloopmusic=%d\ngappreset=%d\ngap=%d\n",
        G.personalBest, G.coins, G.set.musicVol, G.set.sfxVol, G.set.jumpRelease, G.set.touchControls,
        G.set.currentMusic, G.set.loopMusic, G.set.gapPreset, G.set.screenGap);
    bool ok = fflush(f) == 0 && !ferror(f);
    fclose(f);
    if (!ok) return;   // keep the old save
    remove(SAVE_PATH);
    rename(SAVE_TMP, SAVE_PATH);
}
void game_notify(const char* msg) {
    snprintf(G.notify, sizeof G.notify, "%s", msg);
    G.notifyGuard = 10;   // oNotifications alarm: ignore the press that opened it
}

// ---- daily rewards (oReward): 2, 4, 4, 6, 6, 6, 10 Cowbelly coins for days 1-7 in a row
const int REWARD_COINS[REWARD_DAYS] = { 2, 4, 4, 6, 6, 6, 10 };
void rewards_check(long today) {
    if (today <= 0) return;
    if (G.rewardDay == today) { if (G.rewardStreak < 1) G.rewardStreak = 1; return; }
    if (G.rewardDay == today - 1 && G.rewardStreak < REWARD_DAYS) G.rewardStreak++;   // came back the next day
    else { G.rewardStreak = 1; G.rewardClaimed = 0; }                                // missed a day, or a new week
    G.rewardDay = (int)today;
    game_save();
}
bool rewards_available(void) { return G.rewardClaimed < G.rewardStreak; }
int rewards_claim(void) {   // every unclaimed day of the streak so far
    int got = 0;
    for (int d = G.rewardClaimed; d < G.rewardStreak; d++) got += REWARD_COINS[d];
    G.rewardClaimed = G.rewardStreak;
    G.cowCoins += got;
    game_save();
    return got;
}
void game_toast(const char* msg) {
    snprintf(G.toast, sizeof G.toast, "%s", msg);
    G.toastTimer = 150;
}

// ---- player
static void player_reset(Player* p, float x, float y) {
    memset(p, 0, sizeof *p);
    p->state = P_ALIVE; p->x = x; p->y = y; p->grav = 0.2f;
    p->walkspd = G.normalWalk; p->jumpHeight = G.normalJump;
    p->jumps = G.maxJumps; p->facing = 1; p->sprite = SPR_sPlayerIdle0;
    p->potatoTimer = 60; p->swordTimer = 20;
}

static void player_death(void) {   // scrPlayerDeath
    Player* p = &G.p;
    G.health--;
    T.death50++; ST.deaths++;
    screen_shake(2, 20);
    for (int i = 0; i < 24; i++) {
        Ent* d = ent_new(E_SMOKE, p->x, p->y - 12);
        if (!d) break;
        float a = frand(0, 6.2832f), s = frand(1, 5);
        d->sprite = SPR_sDust; d->vx = cosf(a) * s; d->vy = sinf(a) * s; d->life = frand(30, 45);
    }
    sfx_play(SND_PLAYER_HIT, false, false);
    p->state = P_DEAD;
    for (int i = 0; i < MAX_ENTS; i++) {   // every enemy turns to smoke, every spike explodes
        Ent* e = &G.ents[i];
        if (e->kind == E_ENEMY && !e->dormant) enemy_kill(e);
        else if (e->kind == E_SPIKE && e->y > -40) { fx(SPR_sExplode, e->x, e->y, 1, true); e->kind = E_NONE; }
    }
    if (G.health <= 0) {
        ST.heightTotal += G.height;
        if (G.height > G.runStartBest) G.newBest = true;
        if (G.height > G.personalBest) G.personalBest = G.height;
        G.coins += G.runCoins; G.lastRunCoins += G.runCoins; G.runCoins = 0;
        game_save();
    }
    G.deathTimer = 60;
}

static void respawn_ghost(void) {    // oPlayerRespawn
    Player* p = &G.p;
    player_reset(p, ROOM_W / 2, 400);
    p->state = P_RESPAWN; p->walkspd = G.boostedWalk; p->vsp = -6; p->grav = 0;
    p->timer = 100 + 100 * G.item[8]; p->flashTimer = 5;   // helium tank: longer respawn boost
}

// scrNuke: mom's sandals save you once - a huge blast instead of losing a heart
static void scr_nuke(void) {
    Player* p = &G.p;
    if (p->state != P_ALIVE) return;
    G.item[5]--;
    screen_shake(2, 20);
    sfx_play(SND_NUKE, false, false);
    Ent* n = ent_new(E_NUKE, p->x, p->y - 6);
    if (n) { n->sprite = SPR_sNuke; n->scale = 1; n->alpha = 1; }
}
static bool hurt_player(void) {   // true if the sandals saved you
    if (G.item[5] > 0) { scr_nuke(); return true; }
    player_death();
    return false;
}

// getItem: apply a passive item
static void get_item(int t) {
    Player* p = &G.p;
    switch (t) {
    case 0: G.maxJumps++; p->jumps++; break;                                     // whoopie cushion
    case 1: G.normalWalk += 0.6f; G.boostedWalk = G.normalWalk * 1.3f; break;     // cow-zys
    case 2: G.normalJump += 1;    G.boostedJump = G.normalJump * 1.3f; break;     // ugly spring
    case 5: G.nukesPicked++; break;
    case 6: G.cowCoins++; ST.cowCoins++; break;                                                  // cowbelly coin
    }
    if (t != 6) {
        G.item[t]++;
        bool listed = false;
        for (int i = 0; i < G.itemOrderCount; i++) if (G.itemOrder[i] == t) listed = true;
        if (!listed && G.itemOrderCount < ITEM_COUNT) G.itemOrder[G.itemOrderCount++] = t;
    }
    G.itemMsg = t; G.itemMsgKind = 0; G.itemMsgAlpha = 0.8f;
}
// getBuff: power-ups last 30 s (rocket 4 s) and blink before they run out
static void get_buff(int t) {
    Player* p = &G.p;
    float pb = W.pet_ == PET_SMOTH ? 1.5f : 1;   // smoth: longer buffs
    switch (t) {
    case BUFF_SHIELD: p->shieldT = 1800 * pb; break;
    case BUFF_2XCOIN: p->coinT = 1800 * pb; break;
    case BUFF_ROCKET: p->rocketT = 240 * pb; p->rocketTail = 60; p->crit = false; break;
    case BUFF_WINGS:  p->wingsT = 1800 * pb; break;
    case BUFF_HERMES: p->hermesT = 1800 * pb; break;
    case BUFF_HEART:  G.health++; G.heartsPicked++; T.hearts6++; ST.hearts++; break;
    case BUFF_JK47:   p->jkT = 1800 * pb; p->jkFire = 10; p->jkRecoil = 0; break;
    }
    G.itemMsg = t; G.itemMsgKind = 1; G.itemMsgAlpha = 0.8f;
}

// oItemCollect re-rolls items you already have enough of
static bool item_capped(int t) {
    switch (t) {
    case 0: case 8: case 10: case 12: return G.item[t] >= 1;
    case 4: return G.item[t] >= 3;
    case 5: return G.nukesPicked >= 3;
    case 6: return true;
    case 11: return false;
    default: return G.item[t] >= 2;
    }
}
static float item_mult(int n) { return n <= 0 ? 0 : n == 1 ? 1 : n == 2 ? 1.75f : n == 3 ? 2 : n == 4 ? 2.25f : 2.5f; }

static Ent* nearest_enemy(float x, float y) {
    Ent* best = NULL; float bd = 1e9f;
    for (int i = 0; i < MAX_ENTS; i++) {
        Ent* e = &G.ents[i];
        if (e->kind != E_ENEMY || e->dormant) continue;
        float d = (e->x - x) * (e->x - x) + (e->y - y) * (e->y - y);
        if (d < bd) { bd = d; best = e; }
    }
    return best;
}
static void throw_potato(float x, float y) {   // popoato: lobbed at the nearest enemy
    Ent* t = nearest_enemy(x, y);
    if (!t || t->y <= 0) return;
    Ent* p = ent_new(E_POTATO, x, y);
    if (!p) return;
    float dx = t->x - x, dy = t->y - y, d = sqrtf(dx * dx + dy * dy); if (d < 1) d = 1;
    p->sprite = SPR_sPotato; p->vx = dx / d * 7; p->vy = dy / d * 7;
    p->spin = frand(-10, 10); p->angle = rand() % 360;
}
static void swing_sword(float x, float y) {     // vibe checker: a quick slash toward an enemy
    Ent* t = nearest_enemy(x, y);
    if (!t || !(t->y < y + 16)) return;
    Ent* s = ent_new(E_SWORD, x, y);
    if (!s) return;
    Rect r = enemy_rect(t);
    float dx = t->x - x, dy = (r.t + r.b) / 2 - y, d = sqrtf(dx * dx + dy * dy); if (d < 1) d = 1;
    s->sprite = SPR_sSword; s->spd = 10; s->vx = dx / d; s->vy = dy / d;
    s->angle = atan2f(-dy, dx) * 180 / 3.14159265f; s->alpha = 1;
}

static void player_update(const Controls* c) {
    Player* p = &G.p;
    if (p->state == P_RESPAWN) {
        if (--p->flashTimer <= 0) { p->flashTimer = 5; p->flash = !p->flash; spawn_dust(p->x, p->y + 4, 1); }
        if (p->timer < 90) p->grav = 0.04f;
        p->hsp = (float)c->right - (float)c->left;
        if (p->hsp != 0) p->facing = sgn(p->hsp);
        p->x = clampf(p->x + p->hsp * p->walkspd, 7, ROOM_W - 7);
        p->vsp = fminf(4, p->vsp + p->grav);
        p->y += p->vsp;
        if (p->y < ROOM_H / 2) { p->y = ROOM_H / 2; scroll_world(-p->vsp); }
        bool done = false;
        if (c->jump && !wall_meet_any(p->x, p->y)) done = true;
        if (--p->timer <= 0) { if (!wall_meet_any(p->x, p->y)) done = true; else p->timer = 10; }
        if (done) {
            float x = p->x, y = p->y; int f = p->facing;
            player_reset(p, x, y); p->facing = f;
            sfx_play(SND_PLAYER_HIT, false, false);
        }
        p->frame += 5.0f / 60.0f;
        return;
    }
    if (p->state != P_ALIVE) return;

    Controls none = {0};
    if (p->frozen > 0) { p->frozen--; c = &none; }   // oFreeze: no input for 2 seconds

    // horizontal
    p->hsp = (float)c->right - (float)c->left;
    if (wall_meet(p->x + p->hsp * p->walkspd, p->y)) {
        for (int n = 0; n < 64 && !wall_meet(p->x + sgn(p->hsp), p->y); n++) p->x += sgn(p->hsp);
        p->hsp = 0;
    }
    p->x += p->hsp * p->walkspd;
    p->x = clampf(p->x, 7, ROOM_W - 7);

    // vertical
    p->vsp += p->grav;
    if (wall_meet(p->x, p->y + p->vsp)) {
        for (int n = 0; n < 64 && !wall_meet(p->x, p->y + sgn(p->vsp)); n++) p->y += sgn(p->vsp);
        p->vsp = 0;
    }
    p->y += p->vsp;

    // keep the player at mid-screen and scroll the world instead
    if (p->y < ROOM_H / 2 && !wall_meet(p->x, p->y - 12)) {
        p->y = ROOM_H / 2;
        scroll_world(-p->vsp);
    }

    if (wall_meet(p->x, p->y + 1)) {
        p->grounded = true; p->jumps = G.maxJumps; p->jumpSound = 0;
    } else { p->grounded = false; p->landed = false; p->boostEndTimer = 0; }

    if (p->jumps > 0 && c->jump) {
        p->vsp = -p->jumpHeight;
        if (p->boosted) T.jumpBoostCombo++;
        spawn_dust(p->x, p->y, 5);
        if (p->jumpSound == 0)      sfx_play(SND_JUMP, true, false);
        else if (p->jumpSound == 1) sfx_play(SND_JUMP, false, true);
        else                        sfx_play(SND_FART, true, false);
        p->jumps--; p->jumpSound++; ST.jumps++;
    }
    if (c->jumpRelease && G.set.jumpRelease && p->enemyBoostJumpCancel == 0 && p->vsp < -1) p->vsp = -1;

    // critical jump: jump within 5 frames of a stomp = x1.3 height + an aura that smashes enemies
    if (p->criticalMoment > 0) {
        p->criticalMoment--;
        if (c->jump) {
            screen_shake(5, 20);
            p->vsp *= 1.3f;
            p->criticalMoment = 0;
            p->crit = true; p->critAlpha = 0.5f; p->critCancel = false;
            Ent* f = fx(SPR_sCritEffect, p->x, p->y - 20, 1.5f, true);
            if (f) f->facing = rand() % 2 ? 1 : -1;
            G.skillCounter = G.skillCounter + 2 > 100 ? 100 : G.skillCounter + 2;
        }
    }
    // skill: Mega Jump when the skill bar is full (X / Y / L / R)
    if (c->skill && G.skillCounter >= 100) {
        p->vsp = -(30 * (W.pet_ == PET_SPAGHETTI ? 1.5f : 1) * (1 + G.item[12] * 0.3f) * (p->wingsT > 0 ? 1.4f : 1));
        p->mega = true; p->megaAlpha = 0.8f; p->megaCancel = false; p->megaShake = 20;
        screen_shake(5, 20);
        sfx_play_pitch(SND_ENEMY_HIT, 0.5f);
        sfx_play_pitch(SND_ROCKET, 0.7f);
        p->jumps = G.maxJumps;
        p->boosted = true; p->dashTimer = 5;
        G.skillCounter = 0; ST.skills++;
    }
    if (p->enemyBoostJumpCancel > 0) p->enemyBoostJumpCancel--;
    if (p->crit) {                     // oCriticalBoost fades out once you start falling
        if (p->vsp > 0) p->critCancel = true;
        if (p->critCancel) p->critAlpha -= 0.1f;
        if (p->critAlpha <= 0) p->crit = false;
    }

    // boosted (after a stomp): faster + higher jumps until shortly after landing
    float buffspd = p->wingsT > 0 ? 1.6f : 1, buffjump = p->wingsT > 0 ? 1.4f : 1;   // penguin wings
    float petSpd = W.pet_ == PET_HEDGEBIRD ? 0.3f : 0, petJump = W.pet_ == PET_JUMPER ? 0.6f : 0;
    p->walkspd = ((p->boosted ? G.boostedWalk : G.normalWalk) + petSpd) * buffspd;
    p->jumpHeight = ((p->boosted ? G.boostedJump : G.normalJump) + petJump) * buffjump;
    if (p->frozen > 0) p->boosted = false;
    if (p->grounded && !p->landed) {
        spawn_dust(p->x, p->y, 5);
        p->landed = true;
        sfx_play(SND_LAND, true, false);
        T.monsterCombo = 0;
        if (p->boosted) p->boostEndTimer = 7;
    }
    if (p->boostEndTimer > 0 && --p->boostEndTimer == 0) { p->boosted = false; T.jumpBoostCombo = 0; }
    if (!p->boosted) p->horns = false;
    if (--p->potatoTimer <= 0) {   // alarm[2]: popoato
        p->potatoTimer = 60;
        if (rand() % 100 < 10 * item_mult(G.item[7])) throw_potato(p->x, p->y - 12);
    }
    if (--p->swordTimer <= 0) {    // alarm[3]: vibe checker
        p->swordTimer = 20;
        if (rand() % 100 < 10 * item_mult(G.item[13])) swing_sword(p->x, p->y - 12);
    }
    // scrSoilBlock: falling toward the bottom with nothing under you -> drop a soil platform
    if (G.item[11] > 0 && p->y > ROOM_H - 60 && p->vsp > 0 && !wall_meet(p->x, p->y + 60)) {
        bool soil = false, enemyBelow = false;
        Rect below = player_rect(p->x, p->y + 60);
        for (int i = 0; i < MAX_ENTS; i++) {
            if (G.ents[i].kind == E_SOIL) soil = true;
            if (G.ents[i].kind == E_ENEMY && !G.ents[i].dormant && overlap(below, enemy_rect(&G.ents[i]))) enemyBelow = true;
        }
        if (!soil && !enemyBelow) {
            for (int k = -1; k <= 1; k++) {
                Ent* s = ent_new(E_SOIL, p->x + 32 * k, p->y + 20);
                if (s) { s->sprite = SPR_sSoilBlock; s->len = 1; enemy_smoke(s->x, s->y + 24); }
            }
            G.item[11]--;
            sfx_play(SND_POP, false, false);
        }
    }
    if (p->dashTimer > 0 && --p->dashTimer == 0) {   // alarm[0]: dust trail (+ afterimages in crit)
        if (p->boosted) p->dashTimer = 5;
        if (p->crit) {
            Ent* a = fx(p->sprite, p->x, p->y, 1, false);   // o_dasheffect: a fading copy of your skin
            if (a) { a->frame = p->frame; a->animSpd = 0; a->facing = p->facing; a->alpha = 0.8f; a->dalpha = 0.02f;
                     a->etype = 100 + (p->sprite == SPR_sPlayerRun0 ? 1 : p->sprite == SPR_sPlayerJump0 ? 2 : 0); }
        }
        Ent* d = fx(SPR_sDust, p->x, p->y + 3, 1, true);
        (void)d;
    }

    // animation
    if (p->hsp != 0) p->facing = sgn(p->hsp);
    if (!p->grounded) { p->sprite = SPR_sPlayerJump0; p->frame = p->vsp < 0 ? 0 : 1; }
    else if (p->hsp != 0) {
        if (p->sprite != SPR_sPlayerRun0) { p->sprite = SPR_sPlayerRun0; p->frame = 0; }
        p->frame += SPRITES[SPR_sPlayerRun0].speed / 60.0f;
        if (++p->runTimer >= 20) { p->runTimer = 0; spawn_dust(p->x, p->y, 1); }
    } else {
        if (p->sprite != SPR_sPlayerIdle0) { p->sprite = SPR_sPlayerIdle0; p->frame = 0; }
        p->frame += SPRITES[SPR_sPlayerIdle0].speed / 60.0f;
    }

    if (p->y > 380) {
        if (p->hermesT > 0) {   // hermes foot: bounce back up instead of falling out
            p->vsp = -p->jumpHeight; sfx_play(SND_JUMP, false, false);
            p->jumps = G.maxJumps; p->jumpSound = 0;
        } else { player_death(); return; }
    }

    // ---- power-ups following the player
    if (p->shieldT > 0) p->shieldT--;
    if (p->coinT > 0) p->coinT--;
    if (p->wingsT > 0) {
        p->wingsT--;
        if (G.frameCount % 5 == 0) { Ent* f = fx(SPR_sWingSparks, p->x + frand(-8, 8), p->y - 20 + frand(-16, 16), 1, true); (void)f; }
    }
    if (p->hermesT > 0) {
        p->hermesT--;
        if (p->wingsT == 0 && G.frameCount % 5 == 0) fx(SPR_sWingSparks, p->x + frand(-8, 8), p->y - 20 + frand(-16, 16), 1, true);
    }
    if (p->rocketT > 0) {   // big jetpack: straight up at 10 px/frame
        p->rocketT--;
        p->vsp = -10;
        for (int i = 0; i < MAX_ENTS; i++) if (G.ents[i].kind == E_BUFF) G.ents[i].y -= 10;   // orbs keep up with you
        if (G.frameCount % 5 == 0) { Ent* d = ent_new(E_DUST, p->x - p->facing * 8, p->y + 1); if (d) d->sprite = SPR_sDust; }
        if (p->rocketT == 0) { p->jumps = G.maxJumps; p->jumpSound = 0; T.rocket5 = 0; }   // oRocketBuff Destroy
    } else if (p->rocketTail > 0) p->rocketTail--;
    if (p->jkT > 0) {       // JK-47: aims at the nearest enemy above you, 6 shots a second
        p->jkT--;
        float gx = p->x, gy = p->y - 20 + 3;
        Ent* t = nearest_enemy(gx, gy);
        if (t && t->y > 0 && t->y < gy + 10) {
            p->jkAngle = atan2f(-(t->y - gy), t->x - gx) * 180 / 3.14159265f;
            p->jkFiring = true;
        } else { p->jkAngle = p->facing == 1 ? 0 : 180; p->jkFiring = false; }
        if (p->jkRecoil > 0) p->jkRecoil -= 0.5f;
        if (--p->jkFire <= 0) {
            p->jkFire = 10;
            if (p->jkFiring) {
                float a = p->jkAngle * 3.14159265f / 180, bx = gx + cosf(a) * 28, by = gy - sinf(a) * 28;
                Ent* b = ent_new(E_PBULLET, bx, by);
                if (b) { b->sprite = SPR_sBullet; b->vx = cosf(a) * 10; b->vy = -sinf(a) * 10; }
                Ent* m = fx(SPR_sMuzzle, bx, by, 1.5f, false); if (m) m->life = 4;
                sfx_play(SND_JK47, true, false);
                p->jkRecoil = 3;
            }
        }
    }
    if (p->mega) {          // oSkillMegaJump aura fades once you start falling
        if (p->vsp > 0) p->megaCancel = true;
        if (p->megaCancel) p->megaAlpha -= 0.1f;
        if (--p->megaShake <= 0) { p->megaShake = 10; if (!p->megaCancel) screen_shake(2, 20); }
        if (p->megaAlpha <= 0) p->mega = false;
    }
}

// ---- entity step
static void walls_update(void) {
    Player* p = &G.p;
    bool alive = p->state == P_ALIVE;
    for (int i = 0; i < MAX_ENTS; i++) {
        Ent* e = &G.ents[i];
        if (!is_solid_kind(e->kind)) continue;
        if (e->kind == E_BOX && !e->masked) {
            // oBox: solid only while you can afford it; bump it from below twice to buy an item
            int wallet = G.coins + G.runCoins;
            e->activate = wallet >= e->price;
            if (e->bump > 0) e->bump--;
            if (e->alarm > 0 && --e->alarm == 0) e->poppable = true;   // alarm[1]
            if (e->timer > 0 && --e->timer == 0) e->masked = true;     // alarm[0]: now a normal platform
            Rect under = wall_rect(e); under.t += 2; under.b += 2;     // place_meeting(x, y + 2, oPlayer)
            bool hit = alive && e->activate && overlap(under, player_rect(p->x, p->y));
            if (hit && !e->prepop) {
                e->sub = 1; e->bump = 5; e->prepop = true; e->alarm = 20;
                sfx_play(SND_PLAYER_HIT, false, true); screen_shake(2, 10);
                for (int k = 0; k < 10; k++) { Ent* d = ent_new(E_DUST, e->x + frand(0, 32), e->y + frand(0, 32)); if (d) { d->sprite = SPR_sDust; } }
            } else if (hit && !e->pop && e->prepop && e->poppable) {
                // pay: run coins first, then the banked wallet
                int pay = e->price;
                int fromRun = pay < G.runCoins ? pay : G.runCoins;
                G.runCoins -= fromRun; G.coins -= pay - fromRun;
                e->sub = 2; e->bump = 5; e->pop = true; e->timer = 2;
                Ent* it = ent_new(E_ITEM, e->x + 16, e->y - 26);
                if (it) { it->sprite = SPR_sItem; it->etype = rand() % ITEM_COUNT; it->scale = 1; it->timer = 20; it->y = e->y - 26; it->wakeY = e->y - 26; }
                enemy_smoke(e->x + 16, e->y - 20);
                sfx_play(SND_PLAYER_HIT, false, true); screen_shake(2, 10);
                G.boxCounter = 0; G.boxOpened++; T.open10box++; ST.boxes++;
                for (int k = 0; k < 10; k++) { Ent* d = ent_new(E_DUST, e->x + frand(0, 32), e->y + frand(0, 32)); if (d) { d->sprite = SPR_sDust; } }
            }
            if (e->y > 430) e->kind = E_NONE;
            continue;
        }
        if (alive) {
            if (p->y < e->y - 1) {
                e->activate = true;
                if (!e->puffed && p->x >= e->x && p->x <= e->x + e->len * 32 && p->y >= e->y - 10 && p->y <= e->y - 1) {
                    spawn_dust(p->x, e->y + 4, 3);
                    e->puffed = true;
                    if (e->kind == E_WALL) sfx_play(SND_CLOUD_ACTIVATE, true, false);
                }
            }
            if (p->y > e->y + 5) { e->activate = false; e->puffed = false; }
        } else e->activate = false;

        if (e->kind == E_WALL && --e->animTimer <= 0) { e->animTimer = 60; e->sub ^= 1; }
        if (e->kind == E_VANISH) {
            if (alive && e->activate) {
                Rect r = wall_rect(e); r.t -= 1.5f; r.b -= 1.5f;
                if (overlap(r, player_rect(p->x, p->y))) e->stepped = true;
            }
            if (e->stepped) {
                e->sub = 1;
                if (e->alarm == -1) e->alarm = e->countDown;
            }
            if (e->alarm > 0 && --e->alarm == 0) {
                Ent* s = ent_new(E_SMOKE, e->x + 16, e->y + 16);
                if (s) { s->sprite = SPR_sVanishSmoke; s->life = 30; }
                sfx_play(SND_POP, true, false);
                e->kind = E_NONE; continue;
            }
            if (e->y > 359) e->kind = E_NONE;
        } else if (e->y > (e->kind == E_BOX ? 430 : e->kind == E_SOIL ? 360 : 358)) e->kind = E_NONE;
    }
}

static Rect crit_rect(const Player* p) {   // oCriticalBoost follows the player's middle, 1.2x
    return spr_rect(SPR_sCriticalBoost, p->x, p->y - 20, 1, 1.2f);
}

static Rect shield_rect(const Player* p) { return (Rect){ p->x - 32, p->y - 52, p->x + 32, p->y + 12 }; }
static Rect rocket_rect(const Player* p) { return spr_rect(SPR_sRocketBuff, p->x, p->y - 20, p->facing, 1); }
static Rect mega_rect(const Player* p)   { return spr_rect(SPR_sSkillMegaJump, p->x, p->y - 20, 1, 1.2f); }
static bool rocket_on(const Player* p)   { return p->rocketT > 0 || p->rocketTail > 0; }

// crit / mega jump / shield auras: smash enemies you hit from the side, bounce off ones below
static void aura_hit(Ent* e, Rect er) {
    Player* p = &G.p;
    if (p->y > er.t + 14) { enemy_kill(e); sfx_play(SND_ENEMY_HIT, true, false); }
    else enemy_boost_player(e, -G.normalJump * 1.3f - G.item[12] * 0.3f);
}

static void enemy_update(Ent* e) {
    Player* p = &G.p;
    const SpriteDef* s = &SPRITES[e->sprite];
    e->frame += s->speed / 60.0f;
    if (e->dormant) {   // spawned early (look-ahead): wakes when it reaches its original spawn point
        if (e->y >= e->wakeY) e->dormant = false;
        else if (e->etype == 2 || e->etype == 6 || e->etype == 3) {
            // homing flyers / turret wait (they react to the player); walkers and birds
            // already go about their business as they scroll into view on the top screen
            if (e->frame >= s->frames) e->frame -= s->frames;
            return;
        }
    }
    bool alive = p->state == P_ALIVE;
    switch (e->etype) {
    case 1: case 4: case 5: case 7: {       // walk, turn where the platform (oEWall) ends
        if (e->y > 430) { e->kind = E_NONE; return; }
        e->x += e->movespd * e->hsp;
        Rect r = enemy_rect(e);
        r.l += e->hsp * 32; r.r += e->hsp * 32; r.t += 10; r.b += 10;
        if (!ewall_meet(r)) e->hsp = -e->hsp;
        if (e->etype == 4 && (G.frameCount % 20) == 0) {   // goldba sparkles
            Ent* f = fx(SPR_s_data_sparkle, e->x + frand(-10, 10), e->y - frand(0, 16), 1, false);
            if (f) { f->vy = -frand(0.3f, 0.7f); f->dalpha = 0.05f; }
        }
        break; }
    case 2: case 6: {                       // drift toward the player
        if (e->y > (e->etype == 2 ? 400 : 431)) { e->kind = E_NONE; return; }
        e->vsp = clampf(e->vsp + e->grv, -e->movespd, e->movespd);
        e->hsp = clampf(e->hsp + e->hrv, -e->movespd * 3 / 5, e->movespd * 3 / 5);
        e->y += e->vsp; e->x += e->hsp;
        if (alive) {
            e->grv = (p->y - 16 > e->y) ? 0.05f : -0.05f;
            e->hrv = (p->x > e->x) ? 0.02f : -0.02f;
            if (e->etype == 6) e->facing = p->x > e->x ? 1 : -1;
        }
        if (e->etype == 6) {
            if (--e->timer <= 0) {          // ice sparkles
                e->timer = 20;
                Ent* f = fx(SPR_sIceSparks, e->x + frand(-10, 10), e->y, 1, true);
                if (f) f->vy = 0.5f;
            }
            if (--e->timer2 <= 0) { e->kind = E_NONE; return; }   // melts after 8 s
            e->blink = e->timer2 > 60 || ((e->timer2 / 2) % 2);
        }
        break; }
    case 3: {                               // turret: aim, then shoot on frame 5 of the attack
        if (e->y > 430) { e->kind = E_NONE; return; }
        if (--e->timer <= 0) {
            e->timer = 90;
            if (e->y > 0 && e->y < 300 && alive) {
                e->sprite = SPR_sEnemy3Atk; e->frame = 0;
                float ax = e->x + e->facing * 4, ay = e->y - 6;
                e->dir = atan2f(-((p->y - 20) - ay), p->x - ax) * 180 / 3.14159265f;
                e->facing = p->x > e->x ? 1 : -1;
            }
        }
        if (e->sprite == SPR_sEnemy3Atk) {
            if (e->frame > 5 && !e->fired) {
                e->fired = true;
                float bx = e->x + e->facing * 4, by = e->y - 6, d = e->dir * 3.14159265f / 180;
                Ent* b = ent_new(E_BULLET, bx, by);
                if (b) { b->sprite = SPR_sBullet; b->vx = cosf(d) * 5; b->vy = -sinf(d) * 5; }
                Ent* m = fx(SPR_sMuzzle, bx, by, 3.2f, false);
                if (m) m->life = 4;
                sfx_play(SND_BULLET, true, false);
            }
            if (e->frame >= SPRITES[SPR_sEnemy3Atk].frames) { e->sprite = SPR_sEnemy3; e->frame = 0; e->fired = false; }
        }
        break; }
    case 8:                                 // bird
        e->x += e->facing * e->movespd;
        if (e->y > 430) { e->kind = E_NONE; return; }
        if (e->facing == 1 && e->x >= ROOM_W) e->facing = -1;
        else if (e->facing == -1 && e->x <= 0) e->facing = 1;
        break;
    }
    if (e->frame >= SPRITES[e->sprite].frames && e->sprite != SPR_sEnemy3Atk) e->frame -= SPRITES[e->sprite].frames;
    if (!alive || e->dormant) return;

    // ---- touching the player
    Rect er = enemy_rect(e);
    if (rocket_on(p) && overlap(rocket_rect(p), er)) {   // the jetpack plows through enemies
        enemy_kill(e); sfx_play(SND_ENEMY_HIT, true, false); return;
    }
    if (p->mega && overlap(mega_rect(p), er)) { aura_hit(e, er); return; }
    if (p->crit) {                          // oCriticalBoost hits enemies instead of the player
        if (overlap(crit_rect(p), er)) aura_hit(e, er);
        return;
    }
    if (p->shieldT > 0) {                   // shield: invulnerable to enemies
        if (overlap(shield_rect(p), er)) aura_hit(e, er);
        return;
    }
    if (p->horns) {   // oHorns sit on your head while boosted and gore enemies
        Rect hr = { p->x - 13, p->y - 64, p->x + 13, p->y - 48 };
        if (overlap(hr, er)) { enemy_kill(e); sfx_play(SND_ENEMY_HIT, true, false); return; }
    }
    if (!overlap(player_rect(p->x, p->y), er)) return;
    switch (e->etype) {
    case 5: if (hurt_player()) enemy_kill(e); break;   // spiked: never stompable
    case 6:                                 // ice: freezes instead of hurting
        if (p->frozen > 0) return;
        p->frozen = 120;
        T.frozen10++;
        { Ent* ring = fx(SPR_sNuke, e->x, e->y, 4.5f, false);
          if (ring) { ring->alpha = 0.8f; ring->dalpha = 0.03f; ring->dscale = 0.03f; } }
        for (int k = 0; k < 12; k++) {
            Ent* f = fx(SPR_sIceSparks, e->x + frand(-60, 60), e->y + frand(-60, 60), 1.2f, false);
            if (f) { f->vx = frand(-0.4f, 0.4f); f->vy = frand(-0.4f, 0.1f); f->dalpha = 0.01f; }
        }
        sfx_play(SND_ENEMY_HIT, false, false);
        enemy_smoke(e->x, e->y + 6);
        e->kind = E_NONE;
        break;
    default: {
        float limit = (e->etype == 2 || e->etype == 8) ? 16 : 14;
        if (p->y > er.t + limit) { if (hurt_player()) enemy_kill(e); }   // hit from the side / below
        else enemy_boost_player(e, -G.normalJump * 1.3f);  // stomp!
        break; }
    }
}

static void others_update(void) {
    Player* p = &G.p;
    Rect pr = player_rect(p->x, p->y);
    for (int i = 0; i < MAX_ENTS; i++) {
        Ent* e = &G.ents[i];
        switch (e->kind) {
        case E_SPIKE: {
            Rect sr = { e->x + 4, e->y + 4, e->x + 27, e->y + 27 };
            if (p->state == P_ALIVE && ((p->crit && overlap(crit_rect(p), sr)) ||
                (p->shieldT > 0 && overlap(shield_rect(p), sr)) || (rocket_on(p) && overlap(rocket_rect(p), sr)))) {
                sfx_play(SND_NUKE, true, false);
                fx(SPR_sExplode, e->x, e->y, 2, true);
                e->kind = E_NONE; break;
            }
            if (p->state == P_ALIVE && !p->crit && p->shieldT == 0 && overlap(pr, sr)) {
                hurt_player();
                if (e->kind == E_SPIKE) { fx(SPR_sExplode, e->x, e->y, 2, true); e->kind = E_NONE; break; }
            }
            if (e->y > 400) e->kind = E_NONE;
            break; }
        case E_EWALL:
            if (e->y > 430) e->kind = E_NONE;
            break;
        case E_ENEMY: enemy_update(e); break;
        case E_BULLET:
            e->x += e->vx; e->y += e->vy;
            e->frame += SPRITES[SPR_sBullet].speed / 60.0f;
            if (p->state == P_ALIVE && overlap(pr, spr_rect(SPR_sBullet, e->x, e->y, 1, 2))) {
                hurt_player();
                enemy_smoke(e->x, e->y); e->kind = E_NONE; break;
            }
            if (e->x < -16 || e->x > ROOM_W + 16 || e->y < -16 || e->y > ROOM_H + 16) e->kind = E_NONE;
            break;
        case E_ECOIN: {
            e->frame += 6 / 60.0f;
            if (e->timer > 0 && --e->timer == 0) e->canCollect = true;
            if (e->canCollect && p->state == P_ALIVE) {
                if (e->etype == 0) e->spd += 0.05f;
                float tx = p->x - e->x, ty = (p->y - 12) - e->y, d = sqrtf(tx * tx + ty * ty);
                float s = fminf(e->spd, d);
                e->vx = d > 0.01f ? tx / d * s : 0; e->vy = d > 0.01f ? ty / d * s : 0;
            } else if (p->state != P_ALIVE) {
                float sp = sqrtf(e->vx * e->vx + e->vy * e->vy);
                if (sp > 0.3f) { e->vx *= (sp - 0.3f) / sp; e->vy *= (sp - 0.3f) / sp; } else e->vx = e->vy = 0;
            }
            e->x += e->vx; e->y += e->vy;
            if (e->canCollect && p->state == P_ALIVE && overlap(pr, (Rect){ e->x, e->y, e->x + 24, e->y + 24 })) {
                if (e->etype == 0) { G.runCoins++; ST.coins++; sfx_stop(SND_COIN); sfx_play(SND_COIN, false, true); }
                else if (e->etype == 2) { get_item(6); sfx_play(SND_BCOIN, false, false); }
                else { G.cowCoins++; ST.cowCoins++; sfx_stop(SND_BCOIN); sfx_play(SND_BCOIN, true, false); }
                e->kind = E_NONE; break;
            }
            if (e->y > 460) e->kind = E_NONE;
            break; }
        case E_ITEM: {   // oItemCollect: bobbing item, re-rolls if you're capped, touch to take it
            if (e->y > 400) { e->kind = E_NONE; break; }
            for (int n = 0; n < 64 && item_capped(e->etype); n++) e->etype = rand() % ITEM_COUNT;
            e->life++;
            if (e->timer > 0 && --e->timer == 0) { e->timer = 20; e->scale = e->scale == 1 ? 1.1f : 1; }
            if (e->pop) { if (--e->timer2 <= 0) e->kind = E_NONE; break; }   // taken: gone after 60 frames
            if (p->state == P_ALIVE && overlap(pr, spr_rect(SPR_sItem, e->x, e->y, 1, 1))) {
                get_item(e->etype);
                for (int k = 0; k < 12; k++) {
                    Ent* f = fx(SPR_s_data_sparkle, e->x, e->y, 1, false);
                    if (f) { float a = frand(0, 6.2832f), s = frand(0.5f, 4); f->vx = cosf(a) * s; f->vy = sinf(a) * s; f->dalpha = 1 / 55.0f; }
                }
                sfx_play(SND_ACTIVATE_SECRET, false, false);
                e->pop = true; e->timer2 = 60;
            }
            break; }
        case E_NUKE: {   // grows 2x per frame, smashes every enemy and spike it touches
            e->scale += 2; e->alpha -= 0.05f;
            if (e->alpha <= 0) { e->kind = E_NONE; break; }
            float r = 16 * e->scale;
            Rect nr = { e->x - r, e->y - r, e->x + r, e->y + r };
            BgObj* ship = &G.bgObj;   // pEntityBG Collision oNuke: a nuke sinks the Flying Dutchman
            if (ship->active && ship->sprite == SPR_sBG_Dutchman && !ship->sink &&
                overlap(nr, (Rect){ ship->x - 62, ship->y - 82, ship->x + 62, ship->y - 3 })) ship->sink = true;
            for (int k = 0; k < MAX_ENTS; k++) {
                Ent* o = &G.ents[k];
                if (o->kind == E_ENEMY && !o->dormant && o->y > -200 && overlap(nr, enemy_rect(o))) enemy_kill(o);
                else if (o->kind == E_SPIKE && o->y > -200 && overlap(nr, (Rect){ o->x, o->y, o->x + 32, o->y + 32 })) {
                    fx(SPR_sExplode, o->x, o->y, 2, true); o->kind = E_NONE;
                }
            }
            break; }
        case E_POTATO: {
            e->angle += e->spin;
            if (e->succed) { e->vy += 0.2f; }   // knocked away after a hit
            e->x += e->vx; e->y += e->vy;
            if (e->x < -16 || e->x > ROOM_W + 16 || e->y < -16 || e->y > ROOM_H + 16) { e->kind = E_NONE; break; }
            Rect r = spr_rect(SPR_sPotato, e->x, e->y, 1, 2);
            for (int k = 0; k < MAX_ENTS; k++) {
                Ent* o = &G.ents[k];
                if (o->kind == E_ENEMY && !o->dormant && overlap(r, enemy_rect(o))) {
                    enemy_kill(o); sfx_play(SND_ENEMY_HIT, true, false);
                    e->succed = true; e->vy = frand(-4, -2); e->vx = frand(-4, 4);
                    break;
                }
            }
            break; }
        case E_SWORD: {
            e->spd = fmaxf(0, e->spd - 0.75f);
            if (e->spd == 0) e->alpha -= 0.05f;
            if (e->alpha <= 0) { e->kind = E_NONE; break; }
            e->x += e->vx * e->spd; e->y += e->vy * e->spd;
            // blade sits along the slash direction ~35px out from the hilt
            float cx = e->x + e->vx * 35, cy = e->y + e->vy * 35;
            Rect r = { cx - 22, cy - 22, cx + 22, cy + 22 };
            for (int k = 0; k < MAX_ENTS; k++) {
                Ent* o = &G.ents[k];
                if (o->kind == E_ENEMY && !o->dormant && overlap(r, enemy_rect(o))) { enemy_kill(o); sfx_play(SND_ENEMY_HIT, true, false); }
            }
            break; }
        case E_CHEST: {  // land on it to pop out a power-up
            if (e->y > 450) { e->kind = E_NONE; break; }
            Rect cr = spr_rect(SPR_sTreasureChest, e->x, e->y, 1, 1);
            if (e->sub == 0 && p->state == P_ALIVE && p->y < cr.t + 8 && p->vsp > 0 && overlap(pr, cr)) {
                e->sub = 1; ST.chests++;
                p->vsp = -3;
                Ent* b = ent_new(E_BUFF, e->x, e->y - 20); if (b) b->vsp = -4;
                for (int k = 0; k < 20; k++) {
                    Ent* d = fx(SPR_sDust, e->x + frand(-20, 20), e->y - frand(10, 20), frand(0.7f, 1.2f), false);
                    if (d) { d->vy = -frand(1, 4); d->life = 35; d->dalpha = 0.025f; }
                }
                sfx_play(SND_PLAYER_HIT, false, true); screen_shake(2, 10);
            }
            break; }
        case E_BUFF: {   // rises, then bobs; touch it to get the power-up
            if (e->y > 400) { e->kind = E_NONE; break; }
            e->y += e->vsp; e->vsp = fminf(0, e->vsp + 0.1f);
            if (e->vsp == 0) e->canCollect = true;
            if (!e->scale) { e->scale = 1; e->timer = 20; e->etype = rand() % BUFF_COUNT; }
            // no more hearts once you've had 6 this run (or are already at 5)
            for (int n = 0; n < 32 && e->etype == BUFF_HEART && (G.heartsPicked >= 6 || G.health > 4); n++) e->etype = rand() % BUFF_COUNT;
            e->life++;
            if (e->timer > 0 && --e->timer == 0) { e->timer = 20; e->scale = e->scale == 1 ? 1.1f : 1; }
            if (e->pop) { if (--e->timer2 <= 0) e->kind = E_NONE; break; }
            if (e->canCollect && p->state == P_ALIVE && overlap(pr, spr_rect(SPR_sBuff, e->x, e->y, 1, 1))) {
                get_buff(e->etype);
                for (int k = 0; k < 12; k++) {
                    Ent* f = fx(SPR_s_data_sparkle, e->x, e->y, 1, false);
                    if (f) { float a = frand(0, 6.2832f), s = frand(0.5f, 4); f->vx = cosf(a) * s; f->vy = sinf(a) * s; f->dalpha = 1 / 55.0f; }
                }
                sfx_play(e->etype == BUFF_ROCKET ? SND_ROCKET : SND_ACTIVATE_SECRET, false, false);
                e->pop = true; e->timer2 = 60;
            }
            break; }
        case E_PBULLET: {
            e->x += e->vx; e->y += e->vy;
            if (e->x < -16 || e->x > ROOM_W + 16 || e->y < -16 || e->y > ROOM_H + 16) { e->kind = E_NONE; break; }
            Rect br = { e->x - 10, e->y - 6, e->x + 10, e->y + 6 };
            for (int k = 0; k < MAX_ENTS; k++) {
                Ent* o = &G.ents[k];
                if (o->kind == E_ENEMY && !o->dormant && overlap(br, enemy_rect(o))) {
                    enemy_kill(o); sfx_play(SND_ENEMY_HIT, false, false); e->kind = E_NONE; break;
                }
            }
            break; }
        case E_FX: {
            const SpriteDef* s = &SPRITES[e->sprite];
            e->x += e->vx; e->y += e->vy;
            e->frame += e->animSpd;
            e->alpha -= e->dalpha; e->scale += e->dscale;
            if ((e->animOnce && e->frame >= s->frames) || e->alpha <= 0 || (e->life > 0 && --e->life <= 0) || e->y > 460)
                e->kind = E_NONE;
            break; }
        case E_COIN: {
            e->frame += SPRITES[SPR_sCoin].speed / 60.0f;
            if (p->state == P_ALIVE) {
                float dx = p->x - e->x, dy = (p->y - 16) - e->y;
                if (sqrtf(dx * dx + dy * dy) < 70 + 60 * G.item[3]) e->succed = true;   // coin succ
                if (e->succed) {
                    e->spd += 0.05f;
                    float tx = p->x - e->x, ty = (p->y - 12) - e->y, d = sqrtf(tx * tx + ty * ty);
                    if (d > 0.01f) { float s = fminf(e->spd, d); e->x += tx / d * s; e->y += ty / d * s; }
                }
                if (overlap(pr, (Rect){ e->x, e->y, e->x + 24, e->y + 24 })) {
                    G.runCoins += 1 + (p->coinT > 0);   // 2x coin power-up
                    ST.coins += 1 + (p->coinT > 0);
                    sfx_stop(SND_COIN);
                    sfx_play(SND_COIN, false, true);
                    for (int k = 0; k < 6; k++) {
                        Ent* d = ent_new(E_SMOKE, e->x + 12, e->y + 12);
                        if (!d) break;
                        float a = frand(0, 6.2832f), s = frand(0.3f, 0.7f) * 3;
                        d->sprite = SPR_s_data_sparkle; d->vx = cosf(a) * s; d->vy = sinf(a) * s; d->life = frand(15, 30);
                    }
                    e->kind = E_NONE; break;
                }
            }
            if (e->y > 400) e->kind = E_NONE;
            break; }
        case E_DUST: {
            e->y += e->vy;
            e->frame += SPRITES[SPR_sDust].speed / 60.0f;
            if (e->frame >= SPRITES[SPR_sDust].frames) e->kind = E_NONE;
            break; }
        case E_SMOKE:
            e->x += e->vx; e->y += e->vy; e->vx *= 0.95f; e->vy *= 0.95f;
            e->frame += SPRITES[e->sprite].speed / 60.0f;
            if (--e->life <= 0) e->kind = E_NONE;
            break;
        default: break;
        }
    }
}

// oChunk step: every 360px of climb a new chunk spawns (one slot further ahead than
// the original so the top screen can show it; slot order and picks are unchanged)
static void chunk_update(void) {
    if (G.chunkY >= ROOM_H) {
        G.chunkY -= ROOM_H;
        G.currentChunk++;
        int i = pick_chunk_for_slot(G.currentChunk + LOOKAHEAD - 1);
        create_chunk(i, LOOKAHEAD);
        enemies_for_slot(G.currentChunk + LOOKAHEAD - 1, LOOKAHEAD);
        G.prevChunk = G.chunkName; G.chunkName = i;
        bg_generate();
    }
    if (G.yy >= 8) { G.yy -= 8; G.goldbaCounter++; G.boxCounter++; G.chestCounter++; }
    G.height = (int)floorf((G.currentChunk * ROOM_H + G.chunkY) / 8);
    G.difficulty = 0.7f + G.height * 0.0001f;
    G.biome = G.height < 1000 ? 1 : G.height < 10000 ? 2 : 3;
}

// End Run from the pause menu: bank the run like a game over, back to the menu
// Mid-run safety net (HOME menu, closing the lid, quitting the app): put the coins picked up so
// far in your wallet and keep a new best, so nothing is lost if the run never gets to finish.
void game_bank_run(bool quitting) {
    if (G.gs != GS_PLAY) return;
    if (G.height > G.personalBest) G.personalBest = G.height;
    G.coins += G.runCoins; G.lastRunCoins += G.runCoins; G.runCoins = 0;
    if (quitting) ST.heightTotal += G.height;
}

void game_end_run(void) {
    ST.heightTotal += G.height;
    if (G.height > G.personalBest) G.personalBest = G.height;
    G.coins += G.runCoins; G.lastRunCoins += G.runCoins; G.runCoins = 0;
    game_save();
    G.page = PG_NONE; G.gs = GS_TITLE;
}

void game_init(void) {
    memset(&G, 0, sizeof G);
    G.gs = GS_TITLE;
    game_load();
}

void game_start_run(void) {
    int best = G.personalBest, coins = G.coins, cow = G.cowCoins;
    G.page = PG_NONE; ST.runs++;
    memset(G.ents, 0, sizeof G.ents);
    memset(&G.p, 0, sizeof G.p);
    G.chunkY = 0; G.yy = 0; G.currentChunk = 0; G.chunkName = 0; G.prevChunk = -1;
    G.height = 0; G.health = 3 + (W.pet_ == PET_SNEKOSAUR); G.runCoins = 0; G.lastRunCoins = 0; G.deathTimer = 0; G.shake = 0;
    G.bgScroll = 0; G.newBest = false; G.difficulty = 0.7f; G.biome = 1;
    G.goldbaCounter = 500; G.skillCounter = 0;
    // oItem: items and their stat changes only last for one run
    memset(G.item, 0, sizeof G.item); G.itemOrderCount = 0; G.itemMsgAlpha = 0;
    G.nukesPicked = 0; G.boxOpened = 0; G.boxCounter = 0; G.chestCounter = 0; G.heartsPicked = 0;
    G.skillBlinkActive = false; G.skillBlink = false;
    trophies_run_start();
    G.maxJumps = 2;
    G.normalWalk = 2.2f; G.boostedWalk = G.normalWalk * 1.3f;
    G.normalJump = 6;    G.boostedJump = G.normalJump * 1.2f;
    // rCampaign background: oCity, oMountains, oBG_Rocket (oBG = the sky gradient)
    G.city      = (BgObj){ true, SPR_sCity, 320, 64, 0, 0.07f, 1, 0, 1, false };
    G.mountains = (BgObj){ true, SPR_sMountains, 320, 96, 0, 0.04f, 1, 0, 1, false };
    G.rocket    = (BgObj){ true, SPR_sBG_Rocket, 97, -29, 0, 0.2f, 1, 0, 1, false };
    memset(&G.bgObj, 0, sizeof G.bgObj);
    memset(G.stars, 0, sizeof G.stars); G.starEmit = false; G.skyY = 500;
    G.personalBest = best; G.coins = coins; G.cowCoins = cow; G.runStartBest = best;
    // rCampaign starting layout
    static const int START[][3] = {
        {256,288,52},{256,192,52},{384,192,53},{128,128,53},{384,288,52},{512,288,52},
        {128,288,52},{0,288,52},{128,64,53},{128,0,53},{320,96,63},{384,96,63},
        {640,288,52},{-128,288,52},{768,288,52},{-256,288,52} };
    for (unsigned i = 0; i < sizeof START / sizeof START[0]; i++) spawn_object(START[i][2], START[i][0], START[i][1]);
    create_chunk(0, 1);
    player_reset(&G.p, 320, 256);
    memset(&G.pet, 0, sizeof G.pet);
    if (W.pet_ >= 0 && W.pet_ < PET_COUNT && W.pet[W.pet_]) {   // oPet starts at (320,192) in rCampaign
        G.pet = (Pet){ true, W.pet_, 320, 192, 0, 0, frand(-32, 32), frand(30, 90), 0, 1, 180, 1, 60 };
    }
    for (int s = 1; s < LOOKAHEAD; s++) {
        int i = pick_chunk_for_slot(s); create_chunk(i, s + 1); G.chunkName = i;
        enemies_for_slot(s, s + 1);
    }
    G.gs = GS_PLAY;
}

static void pet_update(void) {
    Pet* pt = &G.pet;
    if (!pt->active) return;
    Player* p = &G.p;
    pt->frame += SPRITES[PET_SPRITE[pt->type]].speed / 60.0f;
    if (--pt->sideTimer <= 0) {
        pt->sideTimer = 180; pt->side = rand() % 2 ? 1 : -1;
        pt->heightVar = frand(-32, 32); pt->horizVar = frand(30, 90);
    }
    if (p->state != P_DEAD) {   // ease toward a spot next to you
        float tx = p->x + pt->side * pt->horizVar, ty = p->y + pt->heightVar;
        pt->vsp = ((ty - 64) - pt->y) / 100; pt->hsp = (tx - pt->x) / 100;
        pt->y += pt->vsp; pt->x += pt->hsp;
        pt->y = clampf(pt->y, 0, 400);
    } else {                     // drift to a stop
        pt->vsp = pt->vsp > 0 ? fmaxf(0, pt->vsp - 0.02f) : fminf(0, pt->vsp + 0.02f);
        pt->hsp = pt->hsp > 0 ? fmaxf(0, pt->hsp - 0.02f) : fminf(0, pt->hsp + 0.02f);
        pt->y += pt->vsp; pt->x += pt->hsp;
    }
    pt->facing = pt->hsp > 0 ? 1 : -1;
    if (pt->type == PET_PUPTATO && --pt->potatoT <= 0) {   // puptato throws potatoes too
        pt->potatoT = 60;
        if (rand() % 100 < 10) throw_potato(pt->x, pt->y);
    }
}

void game_update(const Controls* c) {
    ST.frames++;   // time played (only while a run is running, not paused)
    pet_update();
    if (G.itemMsgAlpha > 0) G.itemMsgAlpha -= 0.003f;
    if (G.skillCounter > 100) G.skillCounter = 100;
    if (!G.skillBlinkActive && G.skillCounter == 100) {   // bar full: chime + blink
        G.skillBlinkActive = true; G.skillBlink = true; G.skillBlinkTimer = 5;
        sfx_play(SND_SKILL, false, false);
    }
    if (G.skillBlinkTimer > 0 && --G.skillBlinkTimer == 0) {
        if (G.skillCounter == 100) { G.skillBlink = !G.skillBlink; G.skillBlinkTimer = 10; }
        else { G.skillBlink = false; G.skillBlinkActive = false; }
    }
    if (G.skillCounter < 100 && G.skillBlinkActive && G.skillBlinkTimer == 0) { G.skillBlink = false; G.skillBlinkActive = false; }
    if (G.shake > 0) G.shake--;
    walls_update();
    player_update(c);
    others_update();
    chunk_update();
    bg_update();
    if (G.p.state == P_DEAD && G.deathTimer > 0 && --G.deathTimer == 0) {
        if (G.health <= 0) G.gs = GS_GAMEOVER;
        else respawn_ghost();
    }
}
