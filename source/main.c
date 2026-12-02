// Cowhop 3DS - unofficial fan port of Cowhop (Cowbelly Studio) for personal use.
// Main loop, world rendering, in-game HUD and touch controls.
//
// Layout: the game is played on the bottom screen; the top screen continues the
// same world upward so you can see the level coming. World is drawn at 0.5x:
// the 640px-wide room fills the 320px bottom screen; on the 400px top screen it
// is centred with 40px side panels used for the HUD.
#include <3ds.h>
#include <citro2d.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <time.h>
#include "game.h"
#include "sprites.h"
#include "ui.h"
#include "menu.h"
#include "audio.h"
#include "skins.h"
#include "trophies.h"

#define VS 0.5f                      // world -> screen scale
#define PANEL ((TOP_W - BOT_W) / 2)  // 40px HUD panels on the top screen
// World y at the top edge of the bottom screen: the room's bottom (y=360) sits at
// the bottom edge, so 480 world px are visible on the bottom screen.
#define BOT_VIEW_TOP (ROOM_H - BOT_H / VS)
// The top screen shows the world right above the bottom screen, minus the optional
// screen gap (Settings > Display): screen px hidden "behind the hinge".

typedef struct { float x0, wyTop; } View;   // screen x of world x=0, world y at screen top
static const View VIEW_BOT = { 0, BOT_VIEW_TOP };
static View VIEW_TOP = { PANEL, BOT_VIEW_TOP - TOP_H / VS };
static const View VIEW_PLAYTOP = { PANEL, BOT_VIEW_TOP };   // "top screen play": the play area between the panels

static C3D_RenderTarget *top, *topR, *bot;
static bool stereoOn = false;
static float shakeX, shakeY;

// touch-control button rects on the bottom screen (sMobileButtons, original at 20/128/448,260 GUI)
#define TC_SIZE 48
static const int TC_POS[3][2] = { { 6, 186 }, { 62, 186 }, { 266, 186 } };   // left, right, jump

static void wspr(const View* v, int s, float frame, float wx, float wy, int facing, float alpha) {
    spr(s, frame, v->x0 + wx * VS + shakeX, (wy - v->wyTop) * VS + shakeY, VS, facing, alpha);
}

static void wspr_s(const View* v, int s, float frame, float wx, float wy, int facing, float alpha, float scale) {
    spr(s, frame, v->x0 + wx * VS + shakeX, (wy - v->wyTop) * VS + shakeY, VS * scale, facing, alpha);
}
static void wspr_rot(const View* v, int s, float frame, float wx, float wy, float scale, float angle, float alpha) {
    spr_rot(s, frame, v->x0 + wx * VS + shakeX, (wy - v->wyTop) * VS + shakeY, VS * scale, angle, alpha);
}

// oPlayer Draw: the character is 7 skin parts drawn back to front
// (back foot, back hand, body, front hand, front foot, head, head item)
void draw_player_parts(int anim, float frame, float sx, float sy, float k, int facing, float alpha, bool hideHands, bool fullRes) {
    static const int ORDER[7] = { PART_BFOOT, PART_BHAND, PART_BODY, PART_FHAND, PART_FFOOT, PART_HEAD, PART_HAT };
    for (int i = 0; i < 7; i++) {
        int part = ORDER[i];
        if (hideHands && (part == PART_BHAND || part == PART_FHAND)) continue;   // JK-47 replaces the hands
        int idx = part == PART_HEAD ? W.head : part == PART_BODY ? W.body : part == PART_HAT ? W.hat_ :
                  (part == PART_FHAND || part == PART_BHAND) ? W.hands : W.feet;
        int s = fullRes ? PART_UI[part][idx] : PART_SPR[part][anim][idx];
        if (s >= 0) spr(s, frame, sx, sy, k, facing, alpha);
    }
}
static void wparts(const View* v, int anim, float frame, float wx, float wy, int facing, float alpha, bool hideHands) {
    draw_player_parts(anim, frame, v->x0 + wx * VS + shakeX, (wy - v->wyTop) * VS + shakeY, VS, facing, alpha, hideHands, false);
}
static int player_anim(const Player* p) { return p->sprite == SPR_sPlayerRun0 ? 1 : p->sprite == SPR_sPlayerJump0 ? 2 : 0; }

static void draw_bgobj(const View* v, const BgObj* b) {
    if (b->active) wspr(v, b->sprite, b->frame, b->x, b->y, b->facing, b->alpha);
}

// background exactly like the original room (rCampaign layers, back to front):
//   room colour -> stars (particle depth 199) -> BackGround layer (132) in its instance order:
//   oBG gradient, oMountains, oCity, oBG_Rocket -> generated bg object (depth 100) ->
//   Instances layer (64): oGroundTiles at 2x scale
static void draw_background(const View* v) {
    ui_depth(7);   // sky and stars deepest, then mountains, city, rocket, ground
    rect(v->x0 - 12, 0, ROOM_W * VS + 24, 240, C2D_Color32(14, 8, 51, 255));
    for (int i = 0; i < MAX_STARS; i++) {
        const Star* s = &G.stars[i];
        if (!s->active) continue;
        float t = 1 - s->life / s->maxLife;                       // part_type_alpha3(0, 0.6, 0)
        float a = t < 0.5f ? t * 2 * 0.6f : (1 - t) * 2 * 0.6f;
        wspr(v, SPR_sStar, t * 9, s->x, s->y, 1, a);
    }
    if (G.skyY <= 360 + 2100) {
        // the sky gradient is exactly room-wide; on the top screen it's drawn 8% wider so the
        // 3D slider's sideways shift never shows its edges next to the side panels
        float kx = v->x0 > 0 ? VS * 1.08f : VS;
        spr_xy(SPR_sBG, 0, v->x0 + 320 * VS + shakeX, (G.skyY - v->wyTop) * VS + shakeY, kx, VS, 1);
    }
    ui_depth(5.5f); draw_bgobj(v, &G.mountains);
    ui_depth(4.5f); draw_bgobj(v, &G.city);
    ui_depth(3.5f); draw_bgobj(v, &G.rocket);
    ui_depth(4);    draw_bgobj(v, &G.bgObj);
    ui_depth(1.5f);
    if (320 + G.bgScroll < 430) {
        wspr_s(v, SPR_GroundTiles, 0, -256, 320 + G.bgScroll, 1, 1, 2);
        wspr_s(v, SPR_GroundTiles, 0, 256, 320 + G.bgScroll, 1, 1, 2);
    }
}

static void draw_world(const View* v) {
    float yMin = v->wyTop - 160, yMax = v->wyTop + 240 / VS + 40;
    for (int i = 0; i < MAX_ENTS; i++) {
        Ent* e = &G.ents[i];
        if (e->kind == E_NONE || e->y < yMin || e->y > yMax) continue;
        switch (e->kind) {
        case E_WALL:   // oWall Draw: 2-frame flicker, fades out near the bottom of the room
            wspr(v, e->sprite, e->sub, e->x, e->y, 1, e->y > 300 ? fmaxf(0, 1 - (e->y - 300) / 60) : 1);
            break;
        case E_SPIKE: case E_SOIL: wspr(v, e->sprite, 0, e->x, e->y, 1, 1); break;
        case E_BOX: {   // oBox Draw: faded while you can't afford it, price tag until it's opened
            bool afford = G.coins + G.runCoins >= e->price;
            float a = afford || e->pop ? 1 : 0.6f;
            wspr(v, SPR_sCowBellyBlock, e->sub, e->x, e->y - e->bump, 1, a);
            if (!e->pop) {
                char buf[16]; snprintf(buf, sizeof buf, "%d", e->price);
                wspr(v, SPR_sCoin, 0, e->x - 16, e->y - 24, 1, a);
                float sx = v->x0 + (e->x + 16) * VS + shakeX, sy = (e->y - v->wyTop) * VS + shakeY;
                text(buf, sx, sy, false, AL_LEFT, AL_BOTTOM, afford ? COL_WHITE : C2D_Color32(200, 200, 200, 255), COL_OUTLINE);
            }
            break; }
        case E_VANISH: wspr(v, e->sprite, e->sub, e->x, e->y, 1, 1); break;
        case E_COIN:   wspr(v, e->sprite, e->frame, e->x, e->y, 1, 1); break;
        default: break;
        }
    }
    Player* p = &G.p;
    for (int i = 0; i < MAX_ENTS; i++) {
        Ent* e = &G.ents[i];
        if (e->y < yMin || e->y > yMax) continue;
        if (e->kind == E_ENEMY) {
            if (e->etype == 6 && !e->blink) continue;
            wspr(v, e->sprite, e->frame, e->x, e->y, e->facing, 1);
            if (e->etype == 1 || e->etype == 4 || e->etype == 5) {   // sEnemy1Eye follows you
                float ex = e->x, ey = e->y - ((int)e->frame > 0 ? 21 : 18), mx = 0, my = 0;
                if (p->state == P_ALIVE) {
                    float d = atan2f(p->y - ey, p->x - ex);
                    mx = cosf(d) * 4; my = sinf(d) * 2;
                }
                wspr(v, SPR_sEnemy1Eye, e->etype == 4 ? 1 : 0, ex + mx, ey + my, 1, 1);
            }
        } else if (e->kind == E_ECOIN) wspr_s(v, e->sprite, e->frame, e->x, e->y, 1, 1, e->scale > 0 ? e->scale : 1);
        else if (e->kind == E_BULLET) wspr_rot(v, SPR_sBullet, e->frame, e->x, e->y, 2, atan2f(-e->vy, e->vx) * 180 / 3.14159265f, 1);
        else if (e->kind == E_ITEM && !e->pop) {   // oItemCollect: glow + bobbing item icon
            float yy = e->y + sinf(e->life * 0.1f) * 3;
            wspr_s(v, SPR_sGlow, 0, e->x, yy, 1, 0.35f, e->scale);
            wspr_s(v, SPR_sItem, e->etype, e->x, yy, 1, 1, e->scale);
        }
        else if (e->kind == E_CHEST) wspr(v, SPR_sTreasureChest, e->sub, e->x, e->y, 1, 1);
        else if (e->kind == E_BUFF && !e->pop) {   // oBuffCollect: glow + bobbing power-up icon
            float yy = e->y + sinf(e->life * 0.1f) * 3;
            wspr_s(v, SPR_sGlow, 0, e->x, yy, 1, 0.35f, e->scale);
            wspr_s(v, SPR_sBuff, e->etype, e->x, yy, 1, 1, e->scale);
        }
        else if (e->kind == E_PBULLET) wspr_rot(v, SPR_sBullet, G.frameCount / 4.0f, e->x, e->y, 2, atan2f(-e->vy, e->vx) * 180 / 3.14159265f, 1);
        else if (e->kind == E_POTATO) wspr_rot(v, SPR_sPotato, 0, e->x, e->y, 2, e->angle, 1);
        else if (e->kind == E_SWORD)  wspr_rot(v, SPR_sSword, 0, e->x, e->y, 1.5f, e->angle, e->alpha);
    }
    #define BUFF_VISIBLE(t, warn) ((t) > (warn) || (((t) / 2) % 2))   // blink before running out
    if (p->state == P_ALIVE) {
        if (p->wingsT > 0 && BUFF_VISIBLE(p->wingsT, 100)) wspr(v, SPR_sWings, 0, p->x, p->y - 20, p->facing, 1);
        if (p->hermesT > 0 && BUFF_VISIBLE(p->hermesT, 100)) wspr(v, SPR_sHermes, 0, p->x, p->y, p->facing, 1);
        if (p->rocketT > 0 && BUFF_VISIBLE(p->rocketT, 40)) wspr(v, SPR_sRocketBuff, G.frameCount / 4.0f, p->x, p->y - 20, p->facing, 1);
        if (p->coinT > 0 && BUFF_VISIBLE(p->coinT, 100)) wspr(v, SPR_sBuff, 1, p->x, p->y - 20 + 36, 1, (G.frameCount / 10) % 2 ? 0.8f : 0.55f);
        wparts(v, player_anim(p), p->frame, p->x, p->y, p->facing, 1, p->jkT > 0);
        if (p->shieldT > 0 && BUFF_VISIBLE(p->shieldT, 100)) wspr(v, SPR_sShield, G.frameCount / 6.0f, p->x, p->y - 20, 1, 0.5f);
        if (p->jkT > 0 && BUFF_VISIBLE(p->jkT, 100)) {
            float a = p->jkAngle * 3.14159265f / 180;
            float gx = p->x - cosf(a) * p->jkRecoil, gy = p->y - 17 + sinf(a) * p->jkRecoil;
            bool left = p->jkAngle > 90 || p->jkAngle < -90;
            spr_rot2(SPR_sJK47, 0, v->x0 + gx * VS + shakeX, (gy - v->wyTop) * VS + shakeY, VS, left ? -VS : VS, p->jkAngle, 1);
        }
        if (p->mega) wspr_s(v, SPR_sSkillMegaJump, G.frameCount / 4.0f, p->x, p->y - 20, 1, p->megaAlpha, 1.2f);
    }
    if (p->state == P_ALIVE && p->horns) wspr(v, SPR_sHorns, G.frameCount / 6.0f, p->x, p->y, p->facing, 1);
    if (p->state == P_ALIVE && p->crit)
        wspr_s(v, SPR_sCriticalBoost, G.frameCount / 4.0f, p->x, p->y - 20, 1, p->critAlpha, 1.2f);
    if (p->state == P_ALIVE && p->frozen > 0 && (p->frozen > 30 || (p->frozen / 2) % 2))
        wspr(v, SPR_sFreeze, 0, p->x, p->y - 20, 1, 0.8f);
    else if (p->state == P_RESPAWN) wparts(v, 2, 0, p->x, p->y, p->facing, p->flash ? 0.35f : 0.75f, false);
    if (G.pet.active)   // oPet
        wspr(v, PET_SPRITE[G.pet.type], G.pet.frame, G.pet.x, G.pet.y, G.pet.facing, 1);
    for (int i = 0; i < MAX_ENTS; i++) {
        Ent* e = &G.ents[i];
        if ((e->kind == E_DUST || e->kind == E_SMOKE) && e->y >= yMin && e->y <= yMax)
            wspr(v, e->sprite, e->frame, e->x, e->y, 1, 1);
        else if (e->kind == E_NUKE) {   // oNuke Draw: growing blast + giant faded sandals
            wspr_s(v, SPR_sNuke, 0, e->x, e->y, 1, e->alpha, e->scale);
            wspr_s(v, SPR_sItem, 5, e->x, e->y, 1, e->alpha / 2, 6);
        }
        else if (e->kind == E_FX && e->etype >= 100 && e->y >= yMin && e->y <= yMax)   // dash afterimage
            wparts(v, e->etype - 100, e->frame, e->x, e->y, e->facing, e->alpha > 1 ? 1 : e->alpha, false);
        else if (e->kind == E_FX && e->y >= yMin && e->y <= yMax)
            wspr_s(v, e->sprite, e->frame, e->x, e->y, e->facing, e->alpha > 1 ? 1 : e->alpha, e->scale);
    }
}

static void draw_side_panels(void) {
    char buf[32];
    u32 panel = C2D_Color32(0x2a, 0x22, 0x3a, 0xff);
    rect(-12, 0, PANEL + 12, TOP_H, panel);            // reach past the edges for the 3D shift
    rect(TOP_W - PANEL, 0, PANEL + 12, TOP_H, panel);
    rect(PANEL - 2, 0, 2, TOP_H, COL_OUTLINE);
    rect(TOP_W - PANEL, 0, 2, TOP_H, COL_OUTLINE);
    // hearts: 3 slots (faded when lost), growing with heart power-ups. Heart orbs stop
    // appearing at 5, but grabbing two at once can still give more, so the column never
    // overflows: past 5 the last slot shows the extra count (+N).
    int hearts = G.health > 3 ? G.health : 3, shown = hearts > 5 ? 5 : hearts;
    for (int i = 0; i < shown; i++)
        spr(SPR_UI_s_hearts, 0, 13, 4 + i * 22, 1, 1, i < G.health ? 1.0f : 0.25f);   // right of the bar, like oChunk's GUI
    if (hearts > 5) {
        snprintf(buf, sizeof buf, "+%d", G.health - 4);
        text(buf, 25, 4 + 4 * 22 + 12, false, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
    }
    // skill bar (oChunk Draw GUI): fills as you defeat enemies; full = Mega Jump on X/Y/L/R
    float sx = 4, sy = 6;   // skill bar on the far left (oChunk Draw GUI: bar x 5, hearts x 15)
    spr(SPR_UI_sSkillBar, 0, sx, sy, 1, 1, 0.7f);
    if (G.skillCounter > 0) spr_xy(SPR_UI_sSkillBarFill, 0, sx, sy + 2, 1, G.skillCounter * 0.96f, 0.7f);
    spr(SPR_UI_sSkillBarRails, 0, sx, sy, 1, 1, 0.7f);
    if (G.skillBlink) spr(SPR_UI_sSkillBarBlink, 0, sx, sy, 1, 1, 0.7f);
    spr(SPR_UI_sCoin, 0, 8, 122, 1, 1, 1);   // oChunk Draw GUI: your whole wallet (global.coin)
    snprintf(buf, sizeof buf, "%d", G.coins + G.runCoins);
    text(buf, PANEL / 2, 148, false, AL_CENTER, AL_TOP, COL_WHITE, COL_OUTLINE);
    if (G.skillCounter >= 100) {
        spr(SPR_UI_sSkillButton, 0, 4, 172, 1, 1, 0.7f + 0.3f * G.skillBlink);
        text("X", PANEL / 2, 206, false, AL_CENTER, AL_TOP, COL_WHITE, COL_OUTLINE);
    }
    float rx = TOP_W - PANEL / 2 + 1;
    text("HEIGHT", rx, 6, false, AL_CENTER, AL_TOP, COL_LILAC, COL_OUTLINE);
    snprintf(buf, sizeof buf, "%d", G.height);
    text(buf, rx, 20, false, AL_CENTER, AL_TOP, COL_WHITE, COL_OUTLINE);
    text("m", rx, 32, false, AL_CENTER, AL_TOP, COL_WHITE, COL_OUTLINE);
    text("BEST", rx, 60, false, AL_CENTER, AL_TOP, COL_LILAC, COL_OUTLINE);
    bool beating = G.height > G.runStartBest && G.runStartBest > 0;   // a new best, live
    snprintf(buf, sizeof buf, "%d", beating ? G.height : G.personalBest);
    text(buf, rx, 74, false, AL_CENTER, AL_TOP, beating ? COL_YELLOW : COL_WHITE, COL_OUTLINE);
    // oItem: collected items, two columns of 16px icons with stack counts
    for (int i = 0; i < G.itemOrderCount; i++) {
        int t = G.itemOrder[i];
        float ix = TOP_W - PANEL + 3 + (i % 2) * 19, iy = 100 + (i / 2) * 19;
        spr(SPR_sItem, t, ix + 8, iy + 8, VS, 1, G.item[t] > 0 ? 0.85f : 0.3f);
        if (G.item[t] != 1) { snprintf(buf, sizeof buf, "%d", G.item[t]); text(buf, ix + 17, iy + 17, false, AL_RIGHT, AL_BOTTOM, COL_WHITE, COL_OUTLINE); }
    }
}

// oItem Draw GUI: "<item name> / <description>" popup when you pick something up
static void draw_item_popup(void) {
    if (G.itemMsgAlpha <= 0) return;
    float a = G.itemMsgAlpha > 0.8f ? 1 : G.itemMsgAlpha / 0.8f;
    u8 al = (u8)(255 * a);
    float x = PANEL + 6, y = TOP_H - 34;
    rect(PANEL, y - 4, BOT_W, 34, C2D_Color32(0, 0, 0, (u8)(110 * a)));
    const char *name, *desc;
    if (G.itemMsgKind == 2) {   // oEnemy7 Destroy
        spr(SPR_UI_sSpotiba, 0, x + 8, y + 20, 0.4f, 1, a);
        name = "visited by rare spotiba!"; desc = "follow cowbelly on spotify.";
    } else if (G.itemMsgKind == 1) {
        spr(SPR_UI_sBuff, G.itemMsg, x + 8, y + 12, 0.5f, 1, a);
        name = BUFF_NAMES[G.itemMsg]; desc = BUFF_DESCS[G.itemMsg];
    } else {
        spr(SPR_sItem, G.itemMsg, x + 8, y + 12, VS, 1, a);
        name = ITEM_NAMES[G.itemMsg]; desc = ITEM_DESCS[G.itemMsg];
    }
    text(name, x + 22, y, false, AL_LEFT, AL_TOP, C2D_Color32(255, 255, 255, al), C2D_Color32(102, 77, 125, al));
    text(desc, x + 22, y + 13, false, AL_LEFT, AL_TOP, C2D_Color32(0xcf, 0xb8, 0xff, al), C2D_Color32(102, 77, 125, al));
}

static void draw_touch_controls(const Controls* c) {
    // sMobileButtons frames: 0 left, 1 right, 2 jump; brighter while pressed
    bool held[3] = { c->left, c->right, UI.touchHeld && UI.tx >= TC_POS[2][0] - 20 && UI.ty >= TC_POS[2][1] - 40 };
    for (int i = 0; i < 3; i++)
        spr(SPR_UI_sMobileButtons, i, TC_POS[i][0], TC_POS[i][1], TC_SIZE / 64.0f, 1, held[i] ? 0.8f : 0.4f);
}

static void draw_toast(void) {
    if (G.toastTimer <= 0) return;
    G.toastTimer--;
    float a = G.toastTimer < 20 ? G.toastTimer / 20.0f : 1;
    rect(0, 0, BOT_W, 22, C2D_Color32(0, 0, 0, (u8)(200 * a)));
    text(G.toast, BOT_W / 2, 11, false, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
}

// oNotifications: black full-screen message; any tap / A / B closes it, input waits until then
static bool notify_input(void) {
    if (!G.notify[0]) return false;
    if (G.notifyGuard > 0) G.notifyGuard--;
    else if (UI.down & (KEY_A | KEY_B | KEY_TOUCH)) { G.notify[0] = 0; sfx_play(SND_POP, false, true); }
    UI.down = UI.held = UI.up = 0; UI.touchDown = UI.touchHeld = UI.touchUp = false;
    return true;
}
static void draw_notify(bool topScreen) {
    if (!G.notify[0]) return;
    float w = topScreen ? TOP_W : BOT_W;
    rect(0, 0, w, 240, C2D_Color32(0, 0, 0, 250));
    if (!topScreen) text(G.notify, w / 2, 120, true, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
}

static Controls read_controls(void) {
    Controls c = {0};
    u32 held = UI.held, down = UI.down, up = UI.up;
    c.left  = held & (KEY_DLEFT | KEY_CPAD_LEFT);
    c.right = held & (KEY_DRIGHT | KEY_CPAD_RIGHT);
    c.jump  = down & (KEY_A | KEY_B | KEY_DUP);
    c.jumpRelease = up & (KEY_A | KEY_B | KEY_DUP);
    c.skill = down & (KEY_X | KEY_Y | KEY_R | KEY_L);
    bool onGear = (UI.tx >= 278 && UI.ty < 40) || (UI.tx < 46 && UI.ty < 32);   // pause gear / radio icon
    if (G.set.touchControls) {
        // the 3DS touch screen reads one point at a time: hold a direction with the
        // stylus/thumb and jump with A, or tap the jump button
        if (UI.touchHeld && UI.ty >= 150) {
            if (UI.tx < TC_POS[1][0]) c.left = true;
            else if (UI.tx < TC_POS[1][0] + TC_SIZE + 8) c.right = true;
        }
        if (UI.touchDown && UI.tx >= TC_POS[2][0] - 20 && UI.ty >= TC_POS[2][1] - 40) c.jump = true;
        if (UI.touchUp && UI.lastTx >= TC_POS[2][0] - 20) c.jumpRelease = true;
    } else {
        if (UI.touchDown && !onGear) c.jump = true;   // tap anywhere to jump
        if (UI.touchUp) c.jumpRelease = true;
    }
    return c;
}

// HOME menu / closing the lid mid-run: come back to the pause menu, not to a fall
static volatile bool suspended;
static aptHookCookie aptCookie;
static void apt_hook(APT_HookType hook, void* param) {
    (void)param;
    if (hook == APTHOOK_ONSUSPEND || hook == APTHOOK_ONSLEEP) suspended = true;
}

// "Top screen play": the touch screen shows your run at a glance, big, plus the usual
// gear / radio icons and (if on) the touch controls.
static void draw_dashboard(void) {
    char buf[32];
    rect(0, 0, BOT_W, BOT_H, C2D_Color32(0x23, 0x16, 0x65, 0xff));
    float cx = BOT_W / 2;
    text("HEIGHT", cx, 24, false, AL_CENTER, AL_MIDDLE, COL_LILAC, COL_OUTLINE);
    snprintf(buf, sizeof buf, "%d m", G.height);
    bool beating = G.height > G.runStartBest && G.runStartBest > 0;
    text(buf, cx, 46, true, AL_CENTER, AL_MIDDLE, beating ? COL_YELLOW : COL_WHITE, COL_OUTLINE);
    snprintf(buf, sizeof buf, "best %d m", beating ? G.height : G.personalBest);
    text(buf, cx, 70, false, AL_CENTER, AL_MIDDLE, COL_LILAC, COL_OUTLINE);
    if (G.gs == GS_GAMEOVER) return;   // Retry / Menu go where the rest would be
    int hearts = G.health > 3 ? G.health : 3; if (hearts > 8) hearts = 8;   // a row has room for 8
    for (int i = 0; i < hearts; i++)
        spr(SPR_UI_s_hearts, 0, cx - hearts * 13 + i * 26, 88, 1, 1, i < G.health ? 1.0f : 0.25f);
    spr(SPR_UI_sCoin, 0, cx - 44, 122, 1, 1, 1);
    snprintf(buf, sizeof buf, "%d", G.coins + G.runCoins);
    text(buf, cx - 16, 134, true, AL_LEFT, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
    // skill charge: the side panel's bar (same sprites), laid on its side at 1.5x
    const float K = 1.5f;
    float bx = cx - 50 * K, by = 172;   // bar centred; its left end, bottom edge
    spr_rot2(SPR_UI_sSkillBar, 0, bx, by, K, K, 90, 1);
    if (G.skillCounter > 0) spr_rot2(SPR_UI_sSkillBarFill, 0, bx + 2 * K, by, K, K * G.skillCounter * 0.96f, 90, 1);
    spr_rot2(SPR_UI_sSkillBarRails, 0, bx, by, K, K, 90, 1);
    if (G.skillBlink) spr_rot2(SPR_UI_sSkillBarBlink, 0, bx, by, K, K, 90, 1);
    if (G.skillCounter >= 100) {   // the panel's skill button + X, beside the bar
        spr(SPR_UI_sSkillButton, 0, bx + 100 * K + 8, by - 9 * K / 2 - 16, 1, 1, 0.7f + 0.3f * G.skillBlink);
        text("X", bx + 100 * K + 24, by + 14, false, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
    }
    text("skill", bx + 50 * K, by + 12, false, AL_CENTER, AL_MIDDLE, COL_LILAC, COL_OUTLINE);
}

static void draw_top_screen(GameState gsBefore) {
    if (G.page == PG_DISPLAY) {
        rect(-12, 0, TOP_W + 24, TOP_H, C2D_Color32(0, 0, 0, 255));
        gap_pattern(true);
        rect(0, 96, TOP_W, 48, C2D_Color32(0, 0, 0, 200));
        text("Adjust until the stripes run straight\nfrom this screen to the touch screen", TOP_W / 2, TOP_H / 2, false, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
    } else if (gsBefore == GS_INTRO) {
        intro_draw_top();
    } else if (gsBefore == GS_TITLE) {
        menu_draw_top();
    } else if (G.page == PG_RADIO || G.page == PG_CREDITS) {
        menu_draw_top();
    } else {
        const View* v = G.set.topPlay ? &VIEW_PLAYTOP : &VIEW_TOP;
        draw_background(v);           // sets its own depths, far to near
        ui_depth(0);                  // platforms, enemies and you: on the screen
        draw_world(v);
        ui_depth(-2);                 // the side panels float a little in front
        draw_side_panels();
        ui_depth(-3);
        draw_item_popup();
        if (G.page != PG_NONE) {
            rect(-12, 0, TOP_W + 24, TOP_H, C2D_Color32(0, 0, 0, 140));
            text("Paused", TOP_W / 2, TOP_H / 2, true, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
        } else if (G.gs == GS_GAMEOVER) {
            char buf[64];
            rect(-12, 0, TOP_W + 24, TOP_H, C2D_Color32(0, 0, 0, 150));
            text("Game Over", TOP_W / 2, 70, true, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
            snprintf(buf, sizeof buf, "Height: %d m", G.height);
            text(buf, TOP_W / 2, 110, true, AL_CENTER, AL_MIDDLE, COL_YELLOW, COL_OUTLINE);
            if (G.newBest) text("NEW BEST!", TOP_W / 2, 140, true, AL_CENTER, AL_MIDDLE, COL_LILAC, COL_OUTLINE);
            snprintf(buf, sizeof buf, "+%d coins", G.lastRunCoins);
            text(buf, TOP_W / 2, 170, false, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
        }
    }

    ui_depth(-4);   // pop-ups closest to you
    trophies_draw_popup();
    draw_notify(true);
}

int main(void) {
    osSetSpeedupEnable(true);   // New 3DS: 804 MHz + L2 cache (music decoding gets headroom)
    romfsInit();
    gfxInitDefault();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS * 4);
    C2D_Prepare();
    top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    topR = C2D_CreateScreenTarget(GFX_TOP, GFX_RIGHT);   // right eye for the 3D slider
    bot = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    ui_init();

    srand(osGetTime());
    game_init();
    rewards_check((long)(time(NULL) / 86400));   // 3DS clock, local time
    if (!audio_init()) game_toast("No sound: dump DSP firmware with the DSP1 app");
    int musicStartTimer = 60;   // oMusic alarm[2]: start the radio a second after boot
    int lastMusicVol = -1, lastSfxVol = -1;
    aptHook(&aptCookie, apt_hook, NULL);

    while (aptMainLoop()) {
        hidScanInput();
        ui_input();
        G.frameCount++;
        if (suspended) {
            suspended = false;
            if (G.gs == GS_PLAY && G.page == PG_NONE) { G.page = PG_TOP; ui_reset_focus(); }
            game_bank_run(false);
            game_save();
        }
        if (G.gs == GS_TITLE && G.frameCount % 1800 == 0)   // left on overnight: a new day's reward
            rewards_check((long)(time(NULL) / 86400));
        notify_input();
        trophies_update();
        if (UI.clickSound) { sfx_play(SND_POP, false, true); UI.clickSound = false; }   // makeButton click

        // ---- COWHOP RADIO (oMusic): tracks play once, then a random other track
        // (or the same one with loop on); the radio page changes G.set.currentMusic
        if (G.set.musicVol != lastMusicVol) { music_set_volume(G.set.musicVol); lastMusicVol = G.set.musicVol; }
        if (G.set.sfxVol != lastSfxVol) { sfx_set_volume(G.set.sfxVol); lastSfxVol = G.set.sfxVol; }
        if (musicStartTimer > 0) {
            if (--musicStartTimer == 0) { radio_fix(); if (G.set.currentMusic >= 0) music_play(G.set.currentMusic); }
        } else if (music_finished()) {
            int next = radio_next(G.set.currentMusic);
            if (next >= 0) { G.set.currentMusic = next; music_play(next); }
        } else if (G.set.currentMusic != music_current()) {
            if (G.set.currentMusic >= 0) music_play(G.set.currentMusic); else music_stop();
        }

        Controls c = {0};
        if (G.gs == GS_PLAY && G.page == PG_NONE) {
            c = read_controls();
            bool gear = UI.touchDown && UI.tx >= 278 && UI.ty < 40;
            bool radio = UI.touchDown && UI.tx < 46 && UI.ty < 32;
            if ((UI.down & KEY_START) || gear) { G.page = PG_TOP; ui_reset_focus(); sfx_play(SND_POP, false, true); }
            else if (radio) { G.page = PG_RADIO; ui_reset_focus(); sfx_play(SND_POP, false, false); }
            else game_update(&c);
        } else if (G.gs == GS_PLAY && (UI.down & KEY_START)) {
            G.page = PG_NONE; game_save();
        } else if (G.gs == GS_TITLE && G.page == PG_NONE && (UI.down & KEY_SELECT)) {
            break;
        } else if (G.gs == GS_TITLE && G.page == PG_NONE && !G.notify[0] && (UI.down & KEY_START)) {
            if (G.introSeen) game_start_run(); else intro_start();   // START = Play
        }
        GameState gsBefore = G.gs;

        shakeX = shakeY = 0;
        if (G.shake > 0 && G.page == PG_NONE) {
            shakeX = (rand() % 100 / 50.0f - 1) * G.shakeAmt;
            shakeY = (rand() % 100 / 50.0f - 1) * G.shakeAmt;
        }

        VIEW_TOP.wyTop = BOT_VIEW_TOP - TOP_H / VS - G.set.screenGap / VS;
        menu_before_frame();
        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);

        // ---- top screen, once per eye when the 3D slider is up
        float slider = osGet3DSliderState();
        bool stereo = slider > 0.01f;
        if (stereo != stereoOn) { gfxSet3D(stereo); stereoOn = stereo; }
        for (int eye = 0; eye < (stereo ? 2 : 1); eye++) {
            C3D_RenderTarget* t = eye ? topR : top;
            C2D_TargetClear(t, C2D_Color32(14, 8, 51, 0xff));
            ui_scene(t);
            ui_stereo(stereo ? (eye ? 1 : -1) * slider : 0, eye == 1);
            draw_top_screen(gsBefore);
        }
        ui_stereo(0, false);

        // ---- bottom screen (all touch UI lives here)
        C2D_TargetClear(bot, C2D_Color32(14, 8, 51, 0xff));
        ui_scene(bot);
        UI.selCount = 0;
        if (gsBefore == GS_INTRO) {
            intro_draw_bottom();
        } else if (gsBefore == GS_TITLE) {
            menu_draw_bottom();
        } else {
            if (G.set.topPlay) draw_dashboard();   // the run is on the top screen
            else { draw_background(&VIEW_BOT); draw_world(&VIEW_BOT); }
            if (G.gs == GS_PLAY && G.page == PG_NONE) {
                if (G.set.touchControls) draw_touch_controls(&c);
                spr(SPR_UI_sSettings, 0, 316, 3, 2, 1, 0.8f);   // pause gear, 2x (oSettings GUI icon)
                spr(SPR_UI_sRadio, 0, 22, 24, 1, 1, 0.8f);      // radio icon, full size (oMusic GUI icon)
            } else if (G.page != PG_NONE) {
                pages_draw_bottom(true);
            } else if (G.gs == GS_GAMEOVER) {
                rect(0, 0, BOT_W, BOT_H, C2D_Color32(0, 0, 0, 140));
                if (button(SPR_UI_sMenuButton, BOT_W / 2, 100, 1, "Retry")) game_start_run();
                else if (button(SPR_UI_sMenuButton, BOT_W / 2, 146, 1, "Menu") || (UI.down & KEY_B)) { G.gs = GS_TITLE; ui_reset_focus(); }
            }
        }
        draw_toast();
        draw_notify(false);
        ui_end_focus();

        C3D_FrameEnd(0);
    }

    game_bank_run(true);
    game_save();
    aptUnhook(&aptCookie);
    audio_exit();
    ui_exit();
    C2D_Fini(); C3D_Fini(); gfxExit(); romfsExit();
    return 0;
}
