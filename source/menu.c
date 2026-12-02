// Cowhop 3DS - every menu screen, rebuilt from the original rooms and GUI objects:
// title (menu: oMenu / oSkinSelector / oPet / oShopEnter / oRadio), intro (oCutscene),
// oSettings' pages (top / audio / controls / quit / radio) + Display, scores (oHighScoreManager),
// wardrobe (oSkinSelector), pet room (oPetRoom), shop + coin exchange (oShop / oCoinExchange)
// and trophies (oAchievement). Top screen = the room, touch screen = its buttons.
#include "menu.h"
#include "ui.h"
#include "game.h"
#include "sprites.h"
#include "audio.h"
#include "skins.h"
#include "trophies.h"

void draw_player_parts(int anim, float frame, float sx, float sy, float k, int facing, float alpha, bool hideHands, bool fullRes);
static void shop_draw_top(void);
static void rewards_draw_top(void);
static bool menu_coins(float goldX, float blueX, float y);
static void secret_reset(void);
static void secret_draw_top(void);
static void secret_page(void);
static void credits_draw_top(void);
static void stats_draw_top(void);
static void rewards_page(void);
static void shop_enter(void);
static void trophy_draw_top(void);
static void pets_draw_top(void);
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define BG_HANGAR C2D_Color32(0x23, 0x16, 0x65, 0xff)   // menu room background colour

// ---------------------------------------------------------------- radio stations
// COWHOP RADIO plays the game's 14 tracks, PERSONAL RADIO your songs from sdmc:/3ds/cowhop/music.
// Each station remembers its last track; shuffle never leaves the station you're on.
#define RADIO_NAME() (G.set.personalRadio ? "PERSONAL RADIO" : "COWHOP RADIO")
#define RADIO_HINT "(add Mp3s to 3ds/cowhop/music to listen to your own music)"
#define RADIO_HINT_2LINES "(add Mp3s to 3ds/cowhop/music\nto listen to your own music)"
static bool in_station(int t, int st) {
    int f = music_station_first(st);
    return t >= f && t < f + music_station_count(st);
}
void radio_fix(void) {
    int st = G.set.personalRadio;
    if (in_station(G.set.currentMusic, st)) return;
    int f = music_station_first(st), n = music_station_count(st);
    G.set.currentMusic = in_station(G.set.stationTrack[st], st) ? G.set.stationTrack[st] : n > 0 ? f : -1;
}
int radio_next(int cur) {
    int st = G.set.personalRadio, f = music_station_first(st), n = music_station_count(st), cand[256], k = 0;
    if (G.set.loopMusic && in_station(cur, st) && music_track_ok(cur)) return cur;
    for (int i = f; i < f + n && k < 256; i++) if (i != cur && music_track_ok(i)) cand[k++] = i;
    if (k == 0) return in_station(cur, st) && music_track_ok(cur) ? cur : -1;
    return cand[rand() % k];
}
void radio_switch(void) {
    int st = G.set.personalRadio;
    if (in_station(G.set.currentMusic, st)) G.set.stationTrack[st] = G.set.currentMusic;
    G.set.personalRadio = !st;
    G.set.currentMusic = -1;
    radio_fix();
    sfx_play(SND_POP, false, true);
}
static void radio_empty_text(float x, float y, bool narrow) {
    if (G.set.personalRadio)
        text(narrow ? "No songs yet!\n" RADIO_HINT_2LINES : "No songs yet!\n" RADIO_HINT, x, y, false, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
    else text("no music found", x, y, true, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
}

// frames since the radio's current track last changed (restarts the name scrolling)
static int track_shown_frames(void) {
    static int last = -1, since = 0;
    if (G.set.currentMusic != last) { last = G.set.currentMusic; since = G.frameCount; }
    return G.frameCount - since;
}

// Every page remembers where its cursor was, so backing out of Pets! lands you on Pets! again.
static float frand(float a, float b) { return a + (b - a) * (rand() / (float)RAND_MAX); }
static int pageFocus[PG_COUNT];
static float creditsY = 0;   // credits scroll position in px
static bool petRoomFresh = true;
static void set_page(Page p) {
    pageFocus[G.page] = UI.sel;
    G.page = p;
    UI.sel = pageFocus[p];
    UI.keepFocus = true;
    if (p == PG_NONE) game_save();   // leaving any page keeps what you changed (radio, settings, wardrobe...)
    if (p == PG_PETS) petRoomFresh = true;   // pets pop into fresh spots each visit, like oPetRoom
    if (p == PG_SHOP) shop_enter();   // the cursor starts on the button row
    if (p == PG_SECRET) secret_reset();
    if (p == PG_CREDITS) creditsY = 0;
}

// Hidden px between the screens, estimated from each model's pixel pitch (0.192 mm on
// 3DS/2DS, ~0.211 mm New 3DS, ~0.266 mm XL models) and its bezel + hinge size.
// They're approximations: use Custom + the stripe pattern to match your console exactly.
const GapPreset GAP_PRESETS[GAP_PRESET_COUNT] = {
    { "Off", 0 }, { "3DS", 125 }, { "3DS XL", 95 }, { "2DS", 75 },
    { "New 3DS", 128 }, { "New 3DS XL", 95 }, { "New 2DS XL", 60 }, { "Custom", -1 } };

// Diagonal stripes drawn as if both screens were one tall surface with `screenGap` px
// hidden between them: with the right gap the stripes look straight across the hinge.
void gap_pattern(bool topScreen) {
    float gap = G.set.screenGap;
    for (int k = -400; k < 1400; k += 40) {
        u32 col = (k / 40) % 2 ? C2D_Color32(0xcf, 0xb8, 0xff, 255) : C2D_Color32(255, 230, 120, 255);
        if (topScreen)   // virtual X = x - 40, Y = y   ->  line X + Y = k
            line(0, k + 40, TOP_W, k + 40 - TOP_W, 3, col);
        else             // virtual X = x, Y = y + 240 + gap
            line(0, k - TOP_H - gap, BOT_W, k - TOP_H - gap - BOT_W, 3, col);
    }
}

// ---------------------------------------------------------------- intro (rIntro / oCutscene)
// Four sCutscene panels with the original captions, Next / Skip. Plays before your first climb.
static const char* INTRO_TEXT[4] = {
    "The year is 21XX.. The world is in danger of a huge falling object from space that threatens to delete all memes on Earth.",
    "The only one who can save us is our hero - Cowbelly!",
    "But Sir! The rocket is not ready yet!",
    "There is no time! I will have to go by foot." };
static int introPage = 0;
static bool introReplay;   // watched again from Settings: back to the menu afterwards
void intro_start(void) { G.gs = GS_INTRO; introPage = 0; ui_reset_focus(); }
static void intro_end(void) {
    G.introSeen = true; game_save();
    if (introReplay) { introReplay = false; G.gs = GS_TITLE; G.page = PG_NONE; ui_reset_focus(); }
    else game_start_run();
}
void intro_draw_top(void) {
    ui_depth(2);   // the picture sits a little behind the screen
    rect(-12, 0, TOP_W + 24, TOP_H, C2D_Color32(7, 7, 12, 255));
    spr(SPR_UI_sCutscene, introPage, 8, 12, 4, 1, 1);
}
static void wrap_text(const char* s, float maxW, bool big, char* out, int outSize) {   // draw_text_ext word wrap
    int o = 0, lineStart = 0;
    while (*s && o < outSize - 1) {
        int n = (int)strcspn(s, " ");
        if (o + n + 1 >= outSize) break;
        int save = o;
        if (o > lineStart) out[o++] = ' ';
        memcpy(out + o, s, n); o += n; out[o] = 0;
        if (text_width(out + lineStart, big) > maxW && save > lineStart) {   // move the word to a new line
            o = save; out[o++] = '\n'; lineStart = o;
            memcpy(out + o, s, n); o += n; out[o] = 0;
        }
        s += n; while (*s == ' ') s++;
    }
    out[o] = 0;
}
void intro_draw_bottom(void) {
    char buf[256];
    rect(0, 0, BOT_W, BOT_H, C2D_Color32(7, 7, 12, 255));
    wrap_text(INTRO_TEXT[introPage], BOT_W - 24, true, buf, sizeof buf);
    text(buf, BOT_W / 2, 95, true, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
    ui_pair_lr(UI.selCount, UI.selCount + 1);
    bool next = button(SPR_UI_sMenuButton, BOT_W / 2 - 74, 206, 1, "next");
    bool skip = button(SPR_UI_sMenuButton, BOT_W / 2 + 74, 206, 1, "skip");
    if (UI.down & (KEY_START | KEY_B)) skip = true;
    if (skip) { intro_end(); return; }
    if (next) { if (introPage < 3) introPage++; else intro_end(); }
}

// Stats, top screen: your best plus the big lifetime numbers
static void stats_tile(float cx, float y, const char* label, const char* value) {
    text(label, cx, y, false, AL_CENTER, AL_MIDDLE, COL_LILAC, COL_OUTLINE);
    text(value, cx, y + 20, true, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
}
static void stats_draw_top(void) {
    char buf[32];
    text("personal best", TOP_W / 2, 34, false, AL_CENTER, AL_MIDDLE, COL_LILAC, COL_OUTLINE);
    snprintf(buf, sizeof buf, "%d m", G.personalBest);
    text(buf, TOP_W / 2, 60, true, AL_CENTER, AL_MIDDLE, COL_YELLOW, COL_OUTLINE);
    snprintf(buf, sizeof buf, "%d", ST.runs);                       stats_tile(110, 106, "runs", buf);
    snprintf(buf, sizeof buf, "%d m", ST.runs ? ST.heightTotal / ST.runs : 0); stats_tile(290, 106, "average height", buf);
    snprintf(buf, sizeof buf, "%d m", ST.heightTotal);              stats_tile(110, 160, "total climbed", buf);
    int mins = ST.frames / 3600;
    snprintf(buf, sizeof buf, "%dh %02dm", mins / 60, mins % 60);   stats_tile(290, 160, "time played", buf);
    text("(the weekly online high scores are gone, so these are just yours)", TOP_W / 2, 222, false, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
}

// rAchievements / rScores / rCoinExchange background: sMenuBG stretched over the screen
static void menu_bg(float w) {   // drawn a bit wider than the screen so the 3D shift never shows an edge
    rect(-12, 0, w + 24, 240, C2D_Color32(0x05, 0x02, 0x0d, 255));
    spr_xy(SPR_UI_sMenuBG, 0, -12, 0, (w + 24) / 192.0f, 240 / 108.0f, 1);
}

// ---------------------------------------------------------------- menu pet (oPet statePetFollow, follow = oSkinSelector)
// The menu room is shown at 0.6x, the pet at image_yscale 2.
static struct { bool init; float x, y, sideTimer, heightVar, horizVar, frame; int side, facing; } MP;
static void menu_pet_draw(float cowX, float cowY) {
    if (W.pet_ < 0) { MP.init = false; return; }
    const float K = 0.6f, S = 2;
    if (!MP.init) {
        MP.init = true; MP.x = cowX + 40; MP.y = cowY - 64 * S * K; MP.sideTimer = 180; MP.side = 1;
        MP.heightVar = frand(-32, 32); MP.horizVar = frand(30, 90);
    }
    if (!ui_eye2) {   // move once per frame, not once per eye
        if (--MP.sideTimer <= 0) {
            MP.sideTimer = 180; MP.side = rand() % 2 ? 1 : -1;
            MP.heightVar = frand(-32, 32); MP.horizVar = frand(30, 90);
        }
        float tarX = cowX + MP.side * MP.horizVar * S * K, tarY = cowY + MP.heightVar * K - 64 * S * K;
        float hsp = (tarX - MP.x) / 100;
        MP.x += hsp; MP.y += (tarY - MP.y) / 100;
        if (hsp > 0.01f) MP.facing = 1; else if (hsp < -0.01f) MP.facing = -1;
        MP.frame += SPRITES[PET_UI[W.pet_]].speed / 60.0f;
    }
    spr(PET_UI[W.pet_], MP.frame, MP.x, MP.y, S * K, MP.facing ? MP.facing : 1, 1);
}

// ---------------------------------------------------------------- top screen: the hangar
void menu_draw_top(void) {
    ui_depth(4);   // 3D: rooms sit behind the screen, people on it, logos and text in front
    rect(-12, 0, TOP_W + 24, TOP_H, BG_HANGAR);
    if (G.page == PG_SHOP || G.page == PG_EXCHANGE) { shop_draw_top(); return; }
    if (G.page == PG_REWARDS) { rewards_draw_top(); return; }
    if (G.page == PG_SECRET) { secret_draw_top(); return; }
    if (G.page == PG_CREDITS) { credits_draw_top(); return; }
    if (G.page == PG_PETS) { pets_draw_top(); return; }
    if (G.page == PG_RADIO) {   // radio page shows the big radio face like the original
        spr(SPR_UI_sRadioFace, 0, TOP_W / 2, TOP_H / 2, 2, 1, 1);
        rect(-12, 0, TOP_W + 24, TOP_H, C2D_Color32(10, 10, 60, 204));
        ui_depth(-1);
        text(RADIO_NAME(), TOP_W / 2, 40, true, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
        if (music_sd_count() == 0 && !G.set.personalRadio)   // no songs on the SD card yet: say where they go
            text(RADIO_HINT, TOP_W / 2, 214, false, AL_CENTER, AL_MIDDLE, COL_LILAC, COL_OUTLINE);
        if (G.set.currentMusic < 0) { radio_empty_text(TOP_W / 2, 120, false); return; }
        text_scroll(music_track_name(G.set.currentMusic), TOP_W / 2, 120, TOP_W - 40, true, track_shown_frames(),
                    COL_WHITE, C2D_Color32(50, 100, 150, 255));
        return;
    }
    if (G.page == PG_SCORES || G.page == PG_TROPHIES) {   // rScores / rAchievements: sMenuBG stretched
        menu_bg(TOP_W);
        ui_depth(-1);
        if (G.page == PG_TROPHIES) trophy_draw_top(); else stats_draw_top();
        return;
    }
    // menu room scaled so the 832px-wide hangar is 500px (0.6x of the phone layout)
    spr(SPR_UI_sHangar, 0, 200, 24, 2, 1, 1);
    ui_depth(0);
    float t = G.frameCount;
    // oSkinSelector Draw: a soft shadow under the character (black ellipse, alpha 0.2)
    for (int r = -12; r <= 12; r++) {
        float w = 32 * sqrtf(1 - (r / 12.5f) * (r / 12.5f));
        rect(180 - w, 200 + r, 2 * w, 1, C2D_Color32(0, 0, 0, 51));
    }
    menu_pet_draw(180, 200);
    draw_player_parts(0, t * 5 / 60.0f, 180, 200, 2, 1, 1, false, true);
    ui_depth(-2.5f);
    spr(SPR_UI_sTitle, 0, 100, 2, 2, 1, 1);
    ui_depth(-1);
    if (G.page == PG_NONE) text("START: play   SELECT: exit", TOP_W - 4, TOP_H - 3, false, AL_RIGHT, AL_BOTTOM, COL_LILAC, COL_OUTLINE);
    if (G.page != PG_NONE && G.page != PG_WARDROBE) rect(-12, 0, TOP_W + 24, TOP_H, C2D_Color32(0, 0, 0, 160));
}

// ---------------------------------------------------------------- bottom screen: menu
// Title touch screen: the five big buttons down the left, your wallet across the top right and
// four picture tiles under it (Shop, Daily Gift, Style, Radio).
#define TILE_W 78
#define TILE_H 88
static bool menu_tile(float cx, float cy, const char* label) {   // panel + label; the icon is drawn on top
    int id = UI.selCount++;
    float l = cx - TILE_W / 2, t = cy - TILE_H / 2;
    bool inside = UI.tx >= l && UI.tx < l + TILE_W && UI.ty >= t && UI.ty < t + TILE_H;
    if (UI.touchDown && inside) UI.sel = id;
    bool focus = UI.sel == id, held = UI.touchHeld && inside;
    rect(l, t, TILE_W, TILE_H, focus || held ? C2D_Color32(0x3b, 0x2a, 0x8c, 0xff) : C2D_Color32(0x1c, 0x11, 0x52, 0xff));
    if (focus) {
        rect(l, t, TILE_W, 1, COL_WHITE); rect(l, t + TILE_H - 1, TILE_W, 1, COL_WHITE);
        rect(l, t, 1, TILE_H, COL_WHITE); rect(l + TILE_W - 1, t, 1, TILE_H, COL_WHITE);
    }
    text(label, cx, t + TILE_H - 12, false, AL_CENTER, AL_MIDDLE, focus ? COL_YELLOW : COL_WHITE, COL_OUTLINE);
    bool pressed = (UI.touchDown && inside) || (focus && (UI.down & KEY_A));
    if (pressed) UI.clickSound = true;
    return pressed;
}
void menu_draw_bottom(void) {
    char buf[32];
    rect(0, 0, BOT_W, BOT_H, BG_HANGAR);
    if (G.page != PG_NONE) { pages_draw_bottom(false); return; }

    // d-pad map (up, down, left, right): 0-4 the buttons, 5 shop, 6 gift, 7 style, 8 radio
    static const signed char NAV[9][4] = {
        { -1, 1, -1, 5 }, { 0, 2, -1, 5 }, { 1, 3, -1, 5 }, { 2, 4, -1, 7 }, { 3, -1, -1, 7 },
        { -1, 7, 0, 6 }, { -1, 8, 5, -1 }, { 5, -1, 3, 8 }, { 6, -1, 7, -1 } };
    ui_nav(NAV, 9);
    static const char* LABELS[5] = { "Play", "Pets!", "Settings", "Stats", "Trophies" };
    for (int i = 0; i < 5; i++) {
        if (button(SPR_UI_sMenuButton, 72, 26 + 46 * i, 1, LABELS[i])) {
            switch (i) {
            case 0: if (G.introSeen) game_start_run(); else intro_start(); return;
            case 1: set_page(PG_PETS); return;
            case 2: set_page(PG_TOP); return;
            case 3: set_page(PG_SCORES); return;
            default: set_page(PG_TROPHIES); return;
            }
        }
    }
    const float C1 = 190, C2 = 272, R1 = 92, R2 = 186;
    // wallet: normie coins and Cowbelly coins (the coins themselves are tappable, see menu_coins)
    rect(C1 - TILE_W / 2, 6, C2 - C1 + TILE_W, 34, C2D_Color32(0x1c, 0x11, 0x52, 0xff));
    for (int c = 0; c < 2; c++) {   // big digits while they fit beside the coin, small ones for huge wallets
        snprintf(buf, sizeof buf, "%d", c ? G.cowCoins : G.coins);
        bool big = text_width(buf, true) <= 50;
        text(buf, (c ? C2 : C1) + 12, 24, big, AL_RIGHT, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
    }
    if (menu_coins(C1 + 16, C2 + 16, 11)) return;

    if (menu_tile(C1, R1, "Shop")) { set_page(PG_SHOP); return; }
    spr(SPR_UI_sShop, 0, C1, R1 - 10, 1.25f, 1, 1);
    // oRewardsEntrance: the gift squishes while today's reward is waiting
    bool gift = menu_tile(C2, R1, rewards_available() ? "Gift ready!" : "Daily Gift");
    float squish = rewards_available() ? sinf(G.frameCount * 0.2f) / 15 : 0;
    spr(SPR_UI_sRewards, 0, C2, R1 - 10, 1.25f + squish, 1, 1);
    if (gift) { set_page(PG_REWARDS); return; }
    // wardrobe: the phone had arrows around the character; here it's a tile with your cow
    if (menu_tile(C1, R2, "Style")) { set_page(PG_WARDROBE); return; }
    draw_player_parts(0, G.frameCount * 5 / 60.0f, C1, R2 + 22, 0.9f, 1, 1, false, true);
    if (menu_tile(C2, R2, "Radio")) { set_page(PG_RADIO); return; }
    spr(SPR_UI_sRadio, 0, C2, R2 + 4, 1.3f, 1, 1);
}

// ---------------------------------------------------------------- credits (port-only page in Settings)
// Rolls up the top screen; hold up / down to scroll it yourself. Edit PORT_BY to change the name.
#define PORT_BY "Arctic"
#ifndef APP_VERSION
#define APP_VERSION "dev"   // the Makefile sets the real one
#endif
static const struct { char kind; const char* s; } CREDITS[] = {   // T title, H heading, L line, _ gap
    { 'T', "COWHOP" }, { 'L', "for Nintendo 3DS" }, { 'L', "version " APP_VERSION }, { '_', 0 },
    { 'H', "Original game" }, { 'L', "Cowhop by Cowbelly Studio" }, { 'L', "game design, art, music and code" }, { '_', 0 },
    { 'H', "3DS port" }, { 'L', PORT_BY }, { 'L', "with help from Claude (Anthropic)" }, { '_', 0 },
    { 'H', "Built with" }, { 'L', "devkitPro / devkitARM, libctru" }, { 'L', "citro2d + citro3d, tex3ds" },
    { 'L', "Tremor (Ogg Vorbis), mpg123" }, { '_', 0 },
    { 'H', "Font" }, { 'L', "m5x7 by Daniel Linssen" }, { '_', 0 },
    { 'H', "Thanks" }, { 'L', "to everyone who played the original" }, { 'L', "and kept the cow hopping" }, { '_', 0 },
    { 'L', "Unofficial fan port, not affiliated" }, { 'L', "with Cowbelly Studio. Cowhop and its" },
    { 'L', "characters, art and music belong" }, { 'L', "to their creators." }, { '_', 0 }, { '_', 0 },
    { 'H', "Thanks for playing!" },
};
#define CREDITS_N ((int)(sizeof CREDITS / sizeof CREDITS[0]))
static void credits_draw_top(void) {
    menu_bg(TOP_W);
    rect(-12, 0, TOP_W + 24, TOP_H, C2D_Color32(0, 0, 0, 110));
    ui_depth(-1);
    float total = 0;
    for (int i = 0; i < CREDITS_N; i++) total += CREDITS[i].kind == 'T' ? 44 : CREDITS[i].kind == '_' ? 14 : 20;
    float speed = 0.5f;
    if (UI.held & (KEY_DDOWN | KEY_CPAD_DOWN)) speed = 3;
    if (UI.held & (KEY_DUP | KEY_CPAD_UP)) speed = -3;
    if (!ui_eye2) creditsY += speed;
    float loop = total + TOP_H;   // starts below the screen, scrolls up and off, then again
    if (creditsY > loop) creditsY -= loop;
    if (creditsY < 0) creditsY += loop;
    float y = TOP_H - creditsY;
    for (int i = 0; i < CREDITS_N; i++) {
        float h = CREDITS[i].kind == 'T' ? 44 : CREDITS[i].kind == '_' ? 14 : 20;
        if (CREDITS[i].s && y + h > 0 && y < TOP_H) {
            if (CREDITS[i].kind == 'T') spr(SPR_UI_sTitle, 0, TOP_W / 2 - 101, y - 30, 2, 1, 1);   // logo pixels are rows 15-32
            else text(CREDITS[i].s, TOP_W / 2, y + h / 2, CREDITS[i].kind == 'H', AL_CENTER, AL_MIDDLE,
                      CREDITS[i].kind == 'H' ? COL_LILAC : COL_WHITE, COL_OUTLINE);
        }
        y += h;
    }
}

// ---------------------------------------------------------------- tappable menu coins + the secret code room
// Tapping a coin on the title screen spins it with its pick-up sound. Tapping them in the right
// order opens rSecretMenu (oSecretMenu), the original's hidden code screen, which the phone
// version had no way to reach any more.
static const int SECRET_ORDER[] = { 0, 0, 1, 0, 1, 1 };   // 0 = gold coin, 1 = blue coin
#define SECRET_LEN ((int)(sizeof SECRET_ORDER / sizeof SECRET_ORDER[0]))
static int coinSpin[2], secretPos, secretLastTap;
static bool menu_coins(float goldX, float blueX, float y) {   // true when the secret room opened
    static const int SPR[2] = { SPR_UI_sCoin, SPR_UI_sBlueCoin };
    const float X[2] = { goldX, blueX };
    bool open = false;
    for (int c = 0; c < 2; c++) {
        bool hit = UI.touchDown && UI.tx >= X[c] - 3 && UI.tx < X[c] + 27 && UI.ty >= y - 4 && UI.ty < y + 28;
        if (hit) {
            coinSpin[c] = 40;   // two quick turns of the coin's own spin animation
            if (c == 0) { sfx_stop(SND_COIN); sfx_play(SND_COIN, false, true); }
            else sfx_play(SND_BCOIN, false, false);
            if (G.frameCount - secretLastTap > 120) secretPos = 0;   // too slow: start over
            secretLastTap = G.frameCount;
            if (SECRET_ORDER[secretPos] == c) secretPos++;
            else secretPos = SECRET_ORDER[0] == c ? 1 : 0;
            if (secretPos == SECRET_LEN) { secretPos = 0; open = true; }
        }
        float frame = 0, hop = 0;
        if (coinSpin[c] > 0) {
            int t = 40 - coinSpin[c]--;
            frame = t / 5.0f;                              // 4 frames, 2 turns
            hop = sinf(t / 40.0f * 3.14159f) * 5;          // and a little hop
        }
        spr(SPR[c], frame, X[c], y - hop, 1, 1, 1);
    }
    if (open) { sfx_play(SND_ACTIVATE_SECRET, false, false); set_page(PG_SECRET); }
    return open;
}

static char secretName[16], secretText[96];
static int secretDone;   // frames left before going back to the menu (alarm[0] = 180)
static bool secretKeyboard;
static void secret_reset(void) {
    secretName[0] = 0; secretDone = 0; secretKeyboard = false;
    snprintf(secretText, sizeof secretText, "This area holds the secrets\nof the universe.\nEnter the secret code.");
}
static void secret_enter(void) {   // oSecretMenu event_user(0)
    if (!secretName[0]) return;
    secretDone = 180;
    if (!strcasecmp(secretName, "cursedcup")) {          // the contest prize: the Trophy Helmet
        if (trophies_count() == TROPHY_COUNT)   // they earned it for real first
            snprintf(secretText, sizeof secretText, "You already earned this one\nthe hard way. Respect.\nWear the cup with pride.");
        else
            snprintf(secretText, sizeof secretText, "Congrats on your... win?\nYou typed your way to a trophy.\nWear the cup with shame.");
        W.hat[2] = true; W.hat_ = 2;
        sfx_play(SND_ACTIVATE_SECRET, false, false);
    } else if (!strcasecmp(secretName, "sawsaw123")) {   // every hat and skin
        for (int i = 0; i < HAT_ARCTIC; i++) W.hat[i] = true;   // the original hats (not Arctic's Hat)
        for (int i = 0; i < SKIN_COUNT; i++) W.skin[i] = true;
        snprintf(secretText, sizeof secretText, "Aljon Skins code.");
        sfx_play(SND_ACTIVATE_SECRET, false, false);
    } else if (!strcasecmp(secretName, "thepenguin")) {   // port-only: Arctic's Hat
        W.hat[HAT_ARCTIC] = true; W.hat_ = HAT_ARCTIC;
        snprintf(secretText, sizeof secretText, "A special hat from a cool penguin.\nHope you enjoy the 3ds port :)");
        sfx_play(SND_ACTIVATE_SECRET, false, false);
    } else {
        static const char* NOPE[4] = { "Incorrect code!", "Better luck next time!", "Nope!", "Stop guessing, dude." };
        snprintf(secretText, sizeof secretText, "%s", NOPE[rand() % 4]);
        sfx_play(SND_ERROR, false, false);
    }
    game_save();
}
// the 3DS keyboard is a system applet, so it runs between frames (main calls this first)
void menu_before_frame(void) {
    if (!secretKeyboard) return;
    secretKeyboard = false;
    char buf[16] = "";
    SwkbdState kb;
    swkbdInit(&kb, SWKBD_TYPE_WESTERN, 2, 15);   // limit = 15, like the original
    swkbdSetHintText(&kb, "secret code");
    swkbdSetValidation(&kb, SWKBD_NOTEMPTY_NOTBLANK, 0, 0);
    if (swkbdInputText(&kb, buf, sizeof buf) == SWKBD_BUTTON_CONFIRM) {
        snprintf(secretName, sizeof secretName, "%s", buf);
        secret_enter();
    }
}
static void secret_draw_top(void) {   // rSecretMenu: black room, the text above the code
    rect(-12, 0, TOP_W + 24, TOP_H, C2D_Color32(0, 0, 0, 255));
    ui_depth(-1);
    text(secretText, TOP_W / 2, 70, true, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
    if (secretName[0]) text(secretName, TOP_W / 2, 150, true, AL_CENTER, AL_MIDDLE, COL_WHITE, C2D_Color32(102, 150, 200, 255));
}
static void secret_page(void) {
    rect(0, 0, BOT_W, BOT_H, C2D_Color32(0, 0, 0, 255));
    if (secretDone > 0) {   // show the answer for 3 seconds, then back to the menu
        if (--secretDone == 0) set_page(PG_NONE);
        return;
    }
    if (button(SPR_UI_sMenuButton, BOT_W / 2, 100, 1, "Enter code")) secretKeyboard = true;
    if (button(SPR_UI_sMenuButton, BOT_W / 2, 200, 1, "Back") || (UI.down & KEY_B)) set_page(PG_NONE);
}

// ---------------------------------------------------------------- daily rewards (rReward / oReward)
static void reward_room(float w) {   // sRewardRoom stretched over the screen
    rect(-12, 0, w + 24, 240, C2D_Color32(0x0c, 0x05, 0x27, 255));
    spr_xy(SPR_UI_sRewardRoom, 0, w / 2, 0, (w + 24) / 256.0f, 240 / 144.0f, 1);
}
static void rewards_draw_top(void) {
    reward_room(TOP_W);
    ui_depth(-1);
    text("DAILY REWARDS!!", TOP_W / 2, 30, true, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
    for (int i = 0; i < REWARD_DAYS; i++) {   // makeRewardButton cards, 0.6x of the phone layout
        float x = TOP_W / 2 + (i - 3) * 52, y = 120;
        bool reached = i + 1 <= G.rewardStreak;
        float a = reached ? 1 : 0.5f, sh = reached ? 1 : 0.5f;   // c_gray + half alpha for days ahead
        u32 col = reached ? COL_WHITE : 0xFF808080;
        spr_shade(SPR_UI_sRewardsButton, 0, x, y, 0.55f, 0.55f, sh);
        spr_shade(SPR_UI_sRewardItem, 0, x, y, 0.8f, 0.8f, sh);
        char buf[24];
        snprintf(buf, sizeof buf, "DAY %d", i + 1);
        text(buf, x, y - 40, false, AL_CENTER, AL_MIDDLE, col, COL_OUTLINE);
        snprintf(buf, sizeof buf, "%d Cow\nCoins", REWARD_COINS[i]);
        text(buf, x, y + 44, false, AL_CENTER, AL_MIDDLE, col, COL_OUTLINE);
        if (G.rewardClaimed > i) spr(SPR_UI_sCheckMark, 0, x, y, 1, 1, 0.7f * a);
    }
}
static void rewards_page(void) {
    reward_room(BOT_W);
    rect(0, 0, BOT_W, BOT_H, C2D_Color32(0, 0, 0, 90));
    float xx = BOT_W / 2, yy = 120;
    if (rewards_available()) {   // the claim chest bobs on a glow
        float t = G.frameCount * 0.2f, k = 2 + sinf(t) / 30, kg = 2 + cosf(t) / 30;
        spr(SPR_UI_sGlow, 0, xx, yy - 30, kg * 0.8f, 1, 0.5f);
        spr(SPR_UI_sTreasureChest, 0, xx, yy, k, 1, 1);
        if (button(SPR_UI_sMenuButton, xx, yy + 40, 1, "CLAIM")) {
            int from = G.rewardClaimed, to = G.rewardStreak;
            char msg[160] = "YOU GOT:\n", line[32];
            rewards_claim();
            for (int d = from; d < to; d++) { snprintf(line, sizeof line, "\n%d Cow Coins", REWARD_COINS[d]); strncat(msg, line, sizeof msg - strlen(msg) - 1); }
            sfx_play(SND_ACTIVATE_SECRET, false, false);
            game_notify(msg);
        }
    } else {
        char buf[64];
        snprintf(buf, sizeof buf, "Come back tomorrow\nfor day %d!", G.rewardStreak >= REWARD_DAYS ? 1 : G.rewardStreak + 1);
        text(buf, xx, yy, true, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
    }
    if (button(SPR_UI_sMenuButton, BOT_W - 70, 214, 1, "Back") || (UI.down & KEY_B)) set_page(PG_NONE);
}

// ---------------------------------------------------------------- oSettings pages
static bool arrow(float x, float y, bool up) {   // makeArrow: 20x20 hit box
    int id = UI.selCount++;
    bool focus = UI.sel == id;
    bool inside = UI.tx >= x - 12 && UI.tx < x + 12 && UI.ty >= y - 12 && UI.ty < y + 12;
    bool pressed = (UI.touchDown && inside) || (focus && (UI.down & KEY_A));
    if (UI.touchDown && inside) UI.sel = id;
    rect(x - 10, y - 10, 20, 20, focus ? COL_YELLOW : COL_WHITE);
    rect(x - 8, y - 8, 16, 16, COL_OUTLINE);
    text(up ? "^" : "v", x, y + (up ? 3 : 0), true, AL_CENTER, AL_MIDDLE, COL_WHITE, 0);
    if (pressed) UI.clickSound = true;
    return pressed;
}

// ---------------------------------------------------------------- shared little widgets
// makeArrow (sArrowButton, 20x20): dir -1 left / +1 right
static bool arrow_lr(float x, float y, int dir, bool focusRow) {
    bool inside = UI.tx >= x - 14 && UI.tx < x + 14 && UI.ty >= y - 14 && UI.ty < y + 14;
    bool held = UI.touchHeld && inside;
    spr(SPR_UI_sArrowButton, held ? 1 : 0, x, y, 1, dir, 1);
    bool hit = (UI.touchDown && inside) ||
               (focusRow && (UI.down & (dir < 0 ? (KEY_DLEFT | KEY_CPAD_LEFT) : (KEY_DRIGHT | KEY_CPAD_RIGHT))));
    if (hit) UI.clickSound = true;
    return hit;
}
// sMenuButton at half size with a small label; `down` keeps it pressed (the open tab)
static bool half_button(float x, float y, const char* label, bool down, int icon) {
    int id = UI.selCount++;
    bool focus = UI.sel == id;
    float l = x - 32, t = y - 10, r = x + 32, b = y + 10;
    bool inside = UI.tx >= l && UI.tx < r && UI.ty >= t && UI.ty < b;
    bool pressed = (UI.touchDown && inside) || (focus && (UI.down & KEY_A));
    bool held = down || (UI.touchHeld && inside) || (focus && (UI.held & KEY_A));
    if (UI.touchDown && inside) UI.sel = id;
    spr(SPR_UI_sMenuButton, held ? 1 : 0, x, y, 0.5f, 1, 1);
    if (focus) {   // d-pad cursor: a white frame around the button
        rect(l - 1, t - 2, 66, 1, COL_WHITE); rect(l - 1, b + 1, 66, 1, COL_WHITE);
        rect(l - 2, t - 1, 1, 22, COL_WHITE); rect(r + 1, t - 1, 1, 22, COL_WHITE);
    }
    if (icon >= 0) spr(icon, 0, x, y + (held ? 1 : 0), 0.5f, 1, 1);
    else text(label, x, y + (held ? 1 : 0), false, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
    if (pressed) UI.clickSound = true;
    return pressed;
}

// ---------------------------------------------------------------- wardrobe (oSkinSelector)
static void wardrobe_page(void) {
    char buf[48];
    text("Wardrobe", BOT_W / 2, 4, true, AL_CENTER, AL_TOP, COL_WHITE, COL_OUTLINE);
    for (int s = 0; s < SLOT_COUNT; s++) {
        float y = 50 + 33 * s;   // oSkinSelector: hat / head / body / arms / feet rows, 35 px apart
        int id = UI.selCount++;
        bool focus = UI.sel == id;
        if (UI.touchDown && UI.ty >= y - 16 && UI.ty < y + 16) UI.sel = id;
        if (focus) rect(36, y - 15, BOT_W - 72, 30, C2D_Color32(255, 255, 255, 30));
        text(wardrobe_label(s, buf, sizeof buf), BOT_W / 2, y, true, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
        if (arrow_lr(22, y, -1, focus)) wardrobe_cycle(s, -1);
        if (arrow_lr(BOT_W - 22, y, 1, focus)) wardrobe_cycle(s, 1);
    }
    if (button(SPR_UI_sMenuButton, BOT_W / 2, 218, 1, "Back") || (UI.down & KEY_B)) { game_save(); set_page(PG_NONE); }
}

// ---------------------------------------------------------------- pet room (oPetRoom)
// rPetRoom: solid (19,5,42) room, the oPetRoom sPetRoom backdrop at x 320 (x3.333), every owned
// pet wandering (oPet statePetRoom, x2, c_gray unless active) and the GUI sofa (x3.333, flips
// frames every 60 steps) drawn over them. Room is 640x360; the top screen shows it at 2/3.
#define PR_K (2.0f / 3.0f)
#define PR_X(x) (((x) - 320) * PR_K + TOP_W / 2)
typedef struct { float x, y, destX, destY, hsp, sideTimer, spd, frame; int facing; } RoomPet;
static RoomPet roomPets[PET_COUNT];
static void pet_room_init(void) {
    for (int i = 0; i < PET_COUNT; i++) {
        RoomPet* p = &roomPets[i];
        p->x = 80 + frand(0, 480); p->y = 40 + frand(0, 110);
        p->destX = p->x + frand(-32, 32); p->destY = p->y + frand(-32, 32);
        p->sideTimer = 180; p->hsp = 0; p->facing = 1; p->frame = 0;
        p->spd = frand(0.9f, 1.1f);
    }
    petRoomFresh = false;
}
static void pets_draw_top(void) {
    if (petRoomFresh) pet_room_init();
    rect(-12, 0, TOP_W + 24, TOP_H, C2D_Color32(19, 5, 42, 255));
    spr(SPR_UI_sPetRoom, 0, PR_X(320), 0, 3.3333f * PR_K, 1, 1);
    ui_depth(1.5f);
    for (int i = 0; i < PET_COUNT; i++) {
        if (!W.pet[i]) continue;
        RoomPet* p = &roomPets[i];
        if (!ui_eye2 && --p->sideTimer <= 0) {   // move once per frame, not once per eye
            p->sideTimer = 180 * frand(2, 2.5f);
            p->destX = fminf(fmaxf(p->destX + frand(-50, 50), 80), 560);
            p->destY += frand(-50, 50);                // the original never clamps Y (roomDesty typo)
        }
        if (!ui_eye2) {
            p->hsp = (p->destX - p->x) / 100;
            p->y += (p->destY - p->y) / 100;
            p->x += p->hsp;
            p->facing = p->hsp > 0 ? 1 : -1;
            p->frame += SPRITES[PET_UI[i]].speed / 60.0f * p->spd;
        }
        float k = 2 * PR_K;
        spr_shade(PET_UI[i], p->frame, PR_X(p->x), p->y * PR_K, k * p->facing, k, i == W.pet_ ? 1 : 0.5f);
    }
    ui_depth(-1.5f);   // the sofa sits in front of the pets
    spr(SPR_UI_sPetRoomSofa, (G.frameCount / 60) % 2, PR_X(0), 0, 3.3333f * PR_K, 1, 1);
}
static void pets_page(void) {
    const u32 out = C2D_Color32(40, 20, 80, 255);
    bool any = false;
    for (int i = 0; i < PET_COUNT; i++) any |= W.pet[i];
    if (!any) {
        text("You don't have any pets yet :(\nGo buy an egg from the shop.", BOT_W / 2, 90, true, AL_CENTER, AL_MIDDLE, COL_WHITE, out);
    } else {
        text("Active Pet:", BOT_W / 2, 14, true, AL_CENTER, AL_TOP, COL_WHITE, out);
        int id = UI.selCount++;
        bool focus = UI.sel == id;
        text(W.pet_ >= 0 ? PET_NAMES[W.pet_] : "none", BOT_W / 2, 58, true, AL_CENTER, AL_MIDDLE, C2D_Color32(124, 156, 237, 255), COL_WHITE);
        if (arrow_lr(30, 58, -1, focus)) pet_cycle(-1);
        if (arrow_lr(BOT_W - 30, 58, 1, focus)) pet_cycle(1);
        if (W.pet_ >= 0) text(PET_DESCS[W.pet_], BOT_W / 2, 82, false, AL_CENTER, AL_TOP, COL_WHITE, out);
        ui_pair_lr(UI.selCount, UI.selCount + 1);   // Disable <-> Back
        if (button(SPR_UI_sMenuButton, 74, 214, 1, "Disable")) W.pet_ = -1;
    }
    if (button(SPR_UI_sMenuButton, BOT_W - 74, 214, 1, "Back") || (UI.down & KEY_B)) { game_save(); set_page(PG_NONE); }
}

// ---------------------------------------------------------------- shop (oShop, rShop) + coin exchange (oCoinExchange)
// Everything in the original shop is paid with blue Cowbelly coins; normie coins are swapped for
// them in the exchange (100 : 1). The phone's left button column (Pets / Skin Set / Accessory /
// exchange / Back) becomes a row of half-size buttons, and the 3x3 grid a 2x3 grid per page with the
// same cell layout: icon on the left, price over the name, then the Buy / Owned button.
#define SHOP_BG C2D_Color32(0x2b, 0x0a, 0x58, 0xff)   // rShop background colour
#define SHOP_K (2.0f / 3.0f)                          // 640x360 room -> 400x240 top screen
static int shopTab = MERCH_PET, shopPage = 0, shopSel = -1, shopConfirm = -1, exchangeNum = 0;
static int shop_list(int* out) {
    int n = 0;
    for (int i = 0; i < MERCH_COUNT; i++) if ((int)MERCH[MERCH_ORDER[i]].tab == shopTab) out[n++] = MERCH_ORDER[i];
    return n;
}
static void price_tag(int mi, float x, float y, bool big) {   // [coin] price, centred on x
    char buf[16]; snprintf(buf, sizeof buf, "%d", MERCH[mi].price);
    float k = big ? 1 : 0.75f, w = text_width(buf, big), cw = 24 * k + 2;
    float l = x - (w + cw) / 2;
    spr(MERCH[mi].blueCoins ? SPR_UI_sBlueCoin : SPR_UI_sCoin, 0, l, y - 12 * k, k, 1, 1);
    text(buf, l + cw, y, big, AL_LEFT, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
}
static void buy(int mi) {   // makePurchase
    int* wallet = MERCH[mi].blueCoins ? &G.cowCoins : &G.coins;
    if (MERCH[mi].price > *wallet) { game_notify("Not enough monies!"); sfx_play(SND_ERROR, false, false); return; }
    *wallet -= MERCH[mi].price;
    merch_unlock(mi);
    sfx_play(SND_ACTIVATE_SECRET, false, false);
    game_save();
}
static void wallet(float x, float y) {   // top-right coin counters (oShop / oCoinExchange / oMenu)
    char buf[16];
    snprintf(buf, sizeof buf, "%d", G.coins);    text(buf, x, y, true, AL_RIGHT, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
    spr(SPR_UI_sCoin, 0, x + 5, y - 12, 1, 1, 1);
    snprintf(buf, sizeof buf, "%d", G.cowCoins); text(buf, x, y + 30, true, AL_RIGHT, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
    spr(SPR_UI_sBlueCoin, 0, x + 5, y + 18, 1, 1, 1);
}
static void shop_room(void) {   // oShopDisplay: sShopRoom at (320, 0) x3.5 x3.37 on the rShop colour
    rect(-12, 0, TOP_W + 24, TOP_H, SHOP_BG);
    spr_xy(SPR_UI_sShopRoom, 0, TOP_W / 2, 0, 3.5f * SHOP_K, 3.37f * SHOP_K, 1);
    ui_depth(-1);   // sign, wallet and the item preview in front of the room
}
static void shop_draw_top(void) {
    shop_room();
    spr(SPR_UI_sShop, 0, (74 - 320) * SHOP_K + TOP_W / 2 + 20, 70 * SHOP_K, 3 * SHOP_K, 1, 1);
    wallet(TOP_W - 34, 20);
    if (G.page == PG_EXCHANGE) {
        char buf[48];
        rect(-12, 92, TOP_W + 24, 148, C2D_Color32(0, 0, 0, 120));
        snprintf(buf, sizeof buf, "%d normie coins", exchangeNum * 100);
        text(buf, TOP_W / 2, 130, true, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
        text("become", TOP_W / 2, 158, false, AL_CENTER, AL_MIDDLE, COL_LILAC, COL_OUTLINE);
        snprintf(buf, sizeof buf, "%d Cowbelly coins", exchangeNum);
        text(buf, TOP_W / 2, 186, true, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
        return;
    }
    int mi = shopConfirm >= 0 ? shopConfirm : shopSel;
    if (mi < 0) return;
    // the focused item, drawn like the purchase dialog (x3, sets x2)
    bool set = MERCH[mi].tab == MERCH_SET;
    rect(-12, 92, TOP_W + 24, 148, C2D_Color32(0, 0, 0, 120));
    spr(SPR_UI_sMerchItems, mi, 70, 200, set ? 2 : 3, 1, 1);
    text(MERCH[mi].name, 250, 112, true, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
    if (merch_owned(mi)) text("Owned", 250, 140, true, AL_CENTER, AL_MIDDLE, COL_LILAC, COL_OUTLINE);
    else price_tag(mi, 250, 140, true);
    if (MERCH[mi].kind == UNLOCK_PET)   // the (i) button's notification: the pet's description
        text(PET_DESCS[MERCH[mi].target], 250, 192, false, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
}
static void shop_bottom_bg(void) {
    rect(0, 0, BOT_W, BOT_H, SHOP_BG);
    spr_xy(SPR_UI_sShopRoom, 0, BOT_W / 2, 0, 2.5f, 2.22f, 0.45f);
}
// D-pad: the cursor starts on the row of 5 buttons (left / right between them, A opens one);
// inside a tab it moves around the 2x3 grid (up from the top row or B goes back to the buttons).
// Touch works anywhere at any time. Widget ids: buttons 0-4, then the cards / exchange controls.
enum { ZONE_TABS, ZONE_ITEMS };
static int shopZone = ZONE_TABS, tabFocus = 0, cellFocus = 0, exchFocus = 0;
static bool dpad(u32 keys) { return (UI.down & keys) != 0; }
#define K_LEFT  (KEY_DLEFT | KEY_CPAD_LEFT)
#define K_RIGHT (KEY_DRIGHT | KEY_CPAD_RIGHT)
#define K_UP    (KEY_DUP | KEY_CPAD_UP)
#define K_DOWN  (KEY_DDOWN | KEY_CPAD_DOWN)
static void shop_enter(void) { shopZone = ZONE_TABS; tabFocus = G.page == PG_EXCHANGE ? 3 : shopTab; shopSel = -1; }
// Moving along the button row shows that tab right away (Pets / Skin Set / Accessory / exchange);
// A steps into it. Returns true when it switched between the shop and the exchange.
static bool shop_hover(void) {
    if (shopZone != ZONE_TABS || !(UI.down & (K_LEFT | K_RIGHT))) return false;
    tabFocus = (tabFocus + (dpad(K_RIGHT) ? 1 : 4)) % 5;
    UI.down &= ~(K_LEFT | K_RIGHT);   // used up: the page drawn next mustn't move again
    Page was = G.page;
    if (tabFocus < 3) {
        if (G.page != PG_SHOP || shopTab != tabFocus) { shopTab = tabFocus; shopPage = 0; cellFocus = 0; }
        G.page = PG_SHOP;
    } else if (tabFocus == 3) {
        if (G.page != PG_EXCHANGE) exchangeNum = 0;
        G.page = PG_EXCHANGE;
    }   // Back (4): keep showing whatever is open
    shopSel = -1;
    return G.page != was;
}
static void exchange_page(void);
static bool shop_tabs(void) {   // the button row; returns true when the screen changed
    static const char* TABS[3] = { "Pets", "Skin Set", "Accessory" };
    UI.sel = shopZone == ZONE_TABS ? tabFocus : -1;
    for (int t = 0; t < 3; t++)
        if (half_button(32 + 64 * t, 12, TABS[t], G.page == PG_SHOP && shopTab == t, -1)) {
            if (G.page != PG_SHOP || shopTab != t) { shopTab = t; shopPage = 0; }
            G.page = PG_SHOP; tabFocus = t; shopZone = ZONE_ITEMS; cellFocus = 0; shopSel = -1;
            return true;
        }
    if (half_button(224, 12, "", G.page == PG_EXCHANGE, SPR_UI_sExchange)) {
        if (G.page != PG_EXCHANGE) exchangeNum = 0;
        G.page = PG_EXCHANGE; tabFocus = 3; shopZone = ZONE_ITEMS; exchFocus = 0;
        return true;
    }
    bool leave = half_button(288, 12, "Back", false, -1) || (shopZone == ZONE_TABS && (UI.down & KEY_B));
    if (leave) { shopSel = -1; shopZone = ZONE_TABS; G.page = PG_SHOP; set_page(PG_NONE); return true; }
    if (shopZone == ZONE_ITEMS && (UI.down & KEY_B)) { shopZone = ZONE_TABS; tabFocus = G.page == PG_EXCHANGE ? 3 : shopTab; shopSel = -1; }
    return false;
}
static void shop_page(void) {
    if (shopConfirm < 0 && shop_hover() && G.page == PG_EXCHANGE) { exchange_page(); return; }
    int list[MERCH_COUNT], n = shop_list(list);
    int pages = (n + 5) / 6; if (pages < 1) pages = 1;
    if (shopPage >= pages) shopPage = pages - 1;
    int onPage = n - shopPage * 6; if (onPage > 6) onPage = 6;
    shop_bottom_bg();

    if (shopConfirm >= 0) {   // oShop showConfirmPurchase (the item itself is shown on the top screen)
        if (dpad(K_LEFT)) UI.sel = 0;
        if (dpad(K_RIGHT)) UI.sel = 1;
        text("Are you sure you wanna\nbuy this item?", BOT_W / 2, 80, true, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
        if (button(SPR_UI_sMenuButton, BOT_W / 2 - 80, 190, 1, "Nope!") || (UI.down & KEY_B)) shopConfirm = -1;
        else if (button(SPR_UI_sMenuButton, BOT_W / 2 + 80, 190, 1, "Yes")) { buy(shopConfirm); shopConfirm = -1; }
        return;
    }
    if (shopZone == ZONE_ITEMS && onPage > 0) {   // move around the 2 x 3 grid
        int col = cellFocus % 2, row = cellFocus / 2;
        if (dpad(K_LEFT) && col == 1) cellFocus--;
        if (dpad(K_RIGHT) && col == 0 && cellFocus + 1 < onPage) cellFocus++;
        if (dpad(K_DOWN) && cellFocus + 2 < onPage) cellFocus += 2;
        else if (dpad(K_DOWN) && row < (onPage - 1) / 2) cellFocus = onPage - 1;   // short last row
        if (dpad(K_UP)) { if (row == 0) { shopZone = ZONE_TABS; tabFocus = shopTab; } else cellFocus -= 2; }
    }
    if (cellFocus >= onPage) cellFocus = onPage > 0 ? onPage - 1 : 0;
    if (shop_tabs()) return;
    if (shopZone == ZONE_ITEMS) UI.sel = 5 + cellFocus;
    for (int k = 0; k < 6; k++) {
        int i = shopPage * 6 + k;
        if (i >= n) break;
        int mi = list[i];
        float cx = (k % 2) * 160, cy = 26 + (k / 2) * 62, xx = cx + 104;
        int id = UI.selCount++;   // 5 + k
        bool inside = UI.tx >= cx && UI.tx < cx + 160 && UI.ty >= cy && UI.ty < cy + 60;
        if (UI.touchDown && inside) { shopZone = ZONE_ITEMS; cellFocus = k; UI.sel = id; }
        bool focus = UI.sel == id;
        if (focus) { shopSel = mi; rect(cx + 2, cy, 156, 60, C2D_Color32(255, 255, 255, 28)); }
        spr(SPR_UI_sMerchItems, mi, cx + 36, cy + 60, MERCH[mi].tab == MERCH_SET ? 0.9f : 1.2f, 1, 1);
        bool owned = merch_owned(mi);
        price_tag(mi, xx, cy + 9, false);
        text(MERCH[mi].name, xx, cy + 23, false, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
        // makeBuyButton: c_gray once owned
        float by = cy + 44;
        bool onBuy = UI.tx >= xx - 32 && UI.tx < xx + 32 && UI.ty >= by - 10 && UI.ty < by + 10;
        spr_shade(SPR_UI_sBuyButton, UI.touchHeld && onBuy ? 1 : 0, xx, by, 1, 1, owned ? 0.5f : 1);
        text(owned ? "Owned" : "Buy", xx, by, false, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
        if (!owned && ((UI.touchDown && onBuy) || (focus && (UI.down & KEY_A)))) {
            UI.clickSound = true; shopConfirm = mi; ui_reset_focus(); return;
        }
    }
    if (shopZone == ZONE_TABS) shopSel = -1;
    char buf[32]; snprintf(buf, sizeof buf, "page %d of %d", shopPage + 1, pages);
    text(buf, BOT_W / 2, 226, true, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
    if (arrow_lr(BOT_W / 2 - 80, 226, -1, false) || (UI.down & KEY_L)) { shopPage = (shopPage + pages - 1) % pages; shopSel = -1; }
    if (arrow_lr(BOT_W / 2 + 80, 226, 1, false) || (UI.down & KEY_R)) { shopPage = (shopPage + 1) % pages; shopSel = -1; }
}
static void exchange_page(void) {   // oCoinExchange
    if (shop_hover() && G.page == PG_SHOP) { shop_page(); return; }
    int maxCoin = G.coins / 100;
    shop_bottom_bg();
    if (shopZone == ZONE_ITEMS) {   // amount row <-> Confirm
        if (dpad(K_DOWN)) exchFocus = 1;
        if (dpad(K_UP)) { if (exchFocus == 0) { shopZone = ZONE_TABS; tabFocus = 3; } else exchFocus = 0; }
    }
    if (shop_tabs()) return;
    if (shopZone == ZONE_ITEMS) UI.sel = 5 + exchFocus;
    text("Exchange normie coins for Cowbelly coins.\n100 normie coins is 1 Cowbelly coin.", BOT_W / 2, 56, false, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
    float xx = BOT_W / 2, yy = 112;
    int id = UI.selCount++;   // 5
    bool focus = UI.sel == id;
    if (focus) rect(xx - 70, yy - 18, 140, 36, C2D_Color32(255, 255, 255, 28));
    spr(SPR_UI_sBlueCoin, 0, xx - 30, yy - 12, 1, 1, 1);
    char buf[16]; snprintf(buf, sizeof buf, "%d", exchangeNum);
    text(buf, xx, yy, true, AL_LEFT, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
    if (arrow_lr(xx - 50, yy, -1, focus) && exchangeNum > 0) exchangeNum--;
    if (arrow_lr(xx + 50, yy, 1, focus) && exchangeNum < maxCoin) exchangeNum++;
    if (UI.down & KEY_L) exchangeNum = exchangeNum > 10 ? exchangeNum - 10 : 0;
    if (UI.down & KEY_R) exchangeNum = exchangeNum + 10 < maxCoin ? exchangeNum + 10 : maxCoin;
    if (button(SPR_UI_sMenuButton, xx, yy + 70, 1, "Confirm") && exchangeNum > 0) {   // id 6
        G.coins -= 100 * exchangeNum; G.cowCoins += exchangeNum; exchangeNum = 0;
        sfx_play(SND_BCOIN, false, false);
        game_save();
    }
    if (UI.sel == 6 && shopZone == ZONE_ITEMS) exchFocus = 1;   // tapped Confirm
}

// ---------------------------------------------------------------- trophies (oAchievement, room 3)
// The phone listed 10 per page across a 640px screen; the touch screen fits 6 per page,
// and the top screen shows the highlighted one in full with its reward.
#define TROPHY_ROWS 6
static int trophyPage = 0, trophyFocus = 0;
static const u32 TROPHY_GREY = 0xFF323232;   // make_color_rgb(50, 50, 50) for locked ones
static void trophy_draw_top(void) {
    int id = TROPHY_ORDER[trophyFocus];
    const TrophyDef* d = &TROPHIES[id];
    bool got = T.got[id];
    rect(20, 40, TOP_W - 40, 160, C2D_Color32(20, 10, 50, 230));
    spr_shade(SPR_UI_sAchievementBadge, id, 36, 62, 3, 3, got ? 1 : 0.35f);
    text(d->title, 150, 58, false, AL_LEFT, AL_TOP, got ? COL_WHITE : TROPHY_GREY, COL_OUTLINE);
    text(d->desc, 150, 84, false, AL_LEFT, AL_TOP, got ? COL_WHITE : TROPHY_GREY, COL_OUTLINE);
    int cur, target; const char* label;
    if (!got && trophy_progress(id, &cur, &target, &label)) {
        char pb[48]; snprintf(pb, sizeof pb, "%s: %d/%d%s", label, cur, target, id == 0 || id == 8 ? " m" : "");
        text(pb, 150, 100, false, AL_LEFT, AL_TOP, COL_LILAC, COL_OUTLINE);
    }
    text("Reward:", 150, 120, false, AL_LEFT, AL_TOP, COL_LILAC, COL_OUTLINE);
    text(d->reward, 150, 136, false, AL_LEFT, AL_TOP, COL_WHITE, COL_OUTLINE);
    text(got ? "Unlocked!" : "Locked", 150, 166, true, AL_LEFT, AL_TOP, got ? COL_YELLOW : TROPHY_GREY, COL_OUTLINE);
    if (trophies_count() == TROPHY_COUNT)
        text("All trophies! The Trophy Helmet is yours.", TOP_W / 2, 220, false, AL_CENTER, AL_MIDDLE, COL_YELLOW, COL_OUTLINE);
}
static void trophy_page(void) {
    char buf[40];
    menu_bg(BOT_W);
    int pages = (TROPHY_COUNT + TROPHY_ROWS - 1) / TROPHY_ROWS;
    snprintf(buf, sizeof buf, "Achievements [%d/%d]", trophies_count(), TROPHY_COUNT);
    text(buf, BOT_W / 2, 4, true, AL_CENTER, AL_TOP, COL_WHITE, COL_OUTLINE);
    for (int r = 0; r < TROPHY_ROWS; r++) {
        int i = trophyPage * TROPHY_ROWS + r;
        if (i >= TROPHY_COUNT) break;
        int ach = TROPHY_ORDER[i];
        float y = 34 + r * 29;
        int id = UI.selCount++;
        bool focus = UI.sel == id, inside = UI.ty >= y && UI.ty < y + 28 && UI.tx < BOT_W;
        if (UI.touchDown && inside) UI.sel = id, focus = true;
        if (focus) { trophyFocus = i; rect(4, y, BOT_W - 8, 28, C2D_Color32(255, 255, 255, 30)); }
        u32 col = T.got[ach] ? COL_WHITE : TROPHY_GREY;
        spr_shade(SPR_UI_sAchievementBadge, ach, 8, y + 1, 0.8f, 0.8f, T.got[ach] ? 1 : 0.35f);
        text(TROPHIES[ach].title, 40, y + 2, false, AL_LEFT, AL_TOP, col, COL_OUTLINE);
        int cur, target; const char* label;
        if (!T.got[ach] && trophy_progress(ach, &cur, &target, &label)) {
            char pb[24]; snprintf(pb, sizeof pb, "%d/%d", cur, target);
            text(pb, BOT_W - 8, y + 2, false, AL_RIGHT, AL_TOP, COL_LILAC, COL_OUTLINE);
        }
        text(TROPHIES[ach].desc, 40, y + 15, false, AL_LEFT, AL_TOP, col, COL_OUTLINE);
    }
    snprintf(buf, sizeof buf, "page %d of %d", trophyPage + 1, pages);
    text(buf, BOT_W / 2, 224, false, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
    int turn = 0;
    if (arrow_lr(BOT_W / 2 - 60, 224, -1, false) || (UI.down & (KEY_L | KEY_DLEFT | KEY_CPAD_LEFT))) turn = -1;
    if (arrow_lr(BOT_W / 2 + 60, 224, 1, false) || (UI.down & (KEY_R | KEY_DRIGHT | KEY_CPAD_RIGHT))) turn = 1;
    if (turn) { trophyPage = (trophyPage + pages + turn) % pages; UI.sel = 0; trophyFocus = trophyPage * TROPHY_ROWS; }
    if (half_button(36, 226, "Back", false, -1) || (UI.down & KEY_B)) set_page(PG_NONE);
}

void pages_draw_bottom(bool inGame) {
    char buf[48];
    rect(0, 0, BOT_W, BOT_H, C2D_Color32(0, 0, 0, 242));
    const float xx = BOT_W / 2;
    bool menuPage = G.page == PG_WARDROBE || G.page == PG_PETS || G.page == PG_SHOP || G.page == PG_EXCHANGE || G.page == PG_TROPHIES || G.page == PG_REWARDS || G.page == PG_SECRET;
    if ((UI.down & KEY_B) && G.page == PG_RADIO) { set_page(PG_NONE); return; }
    if ((UI.down & KEY_B) && G.page != PG_TOP && G.page != PG_SCORES && !menuPage) { set_page(PG_TOP); return; }
    if (menuPage) {
        rect(0, 0, BOT_W, BOT_H, C2D_Color32(0x23, 0x16, 0x65, 0xff));
        if (G.page == PG_WARDROBE) wardrobe_page();
        else if (G.page == PG_PETS) pets_page();
        else if (G.page == PG_TROPHIES) trophy_page();
        else if (G.page == PG_REWARDS) rewards_page();
        else if (G.page == PG_SECRET) secret_page();
        else if (G.page == PG_EXCHANGE) exchange_page();
        else shop_page();
        return;
    }

    switch (G.page) {
    case PG_TOP: {
        const char* items[6]; int n = 0;
        items[n++] = "Back"; items[n++] = "Audio"; items[n++] = "Controls"; items[n++] = "Display"; items[n++] = "Credits";
        items[n++] = inGame ? "End Run" : "Intro";   // title: watch the intro again
        float y0 = BOT_H / 2 - n * 38 / 2.0f + 19;
        for (int i = 0; i < n; i++) {
            if (button(SPR_UI_sMenuButton, xx, y0 + 38 * i, 1, items[i])) {
                if (i == 0) { set_page(PG_NONE); game_save(); }
                else if (i == 1) set_page(PG_AUDIO);
                else if (i == 2) set_page(PG_CONTROLS);
                else if (i == 3) set_page(PG_DISPLAY);
                else if (i == 4) set_page(PG_CREDITS);
                else if (inGame) set_page(PG_QUIT);
                else { set_page(PG_NONE); introReplay = true; intro_start(); }
                return;
            }
        }
        if (UI.down & KEY_B) { set_page(PG_NONE); game_save(); }
        break; }
    case PG_CREDITS:   // the roll itself is on the top screen
        text("Credits", xx, 14, true, AL_CENTER, AL_TOP, COL_WHITE, COL_OUTLINE);
        text("Hold up / down to scroll", xx, 110, false, AL_CENTER, AL_MIDDLE, COL_LILAC, COL_OUTLINE);
        if (button(SPR_UI_sMenuButton, xx, 210, 1, "Back") || (UI.down & KEY_B)) set_page(PG_TOP);
        break;
    case PG_AUDIO:
        text("music volume", xx, 20, true, AL_CENTER, AL_TOP, COL_WHITE, COL_OUTLINE);
        slider(xx, 66, 200, &G.set.musicVol);
        text("sound effects volume", xx, 100, true, AL_CENTER, AL_TOP, COL_WHITE, COL_OUTLINE);
        slider(xx, 146, 200, &G.set.sfxVol);
        if (button(SPR_UI_sMenuButton, xx, 208, 1, "Back")) set_page(PG_TOP);
        break;
    case PG_CONTROLS:
        text("Full Jump Control", xx, 4, true, AL_CENTER, AL_TOP, COL_WHITE, COL_OUTLINE);
        text("Recommended for advanced players. Hold jump\nbutton to do full jump and release to abort jump.", xx, 30, false, AL_CENTER, AL_TOP, COL_WHITE, COL_OUTLINE);
        if (button(SPR_UI_sMenuButton, xx, 82, 1, G.set.jumpRelease ? "Enabled" : "Disabled")) G.set.jumpRelease = !G.set.jumpRelease;
        text("Touch Controls", xx, 108, true, AL_CENTER, AL_TOP, COL_WHITE, COL_OUTLINE);
        if (button(SPR_UI_sMenuButton, xx, 156, 1, G.set.touchControls ? "Enabled" : "Disabled")) G.set.touchControls = !G.set.touchControls;
        if (button(SPR_UI_sMenuButton, xx, 210, 1, "Back")) set_page(PG_TOP);
        break;
    case PG_DISPLAY: {
        gap_pattern(false);
        // which screen you play on
        rect(0, 0, BOT_W, 70, C2D_Color32(0, 0, 0, 200));
        text("Play Screen", xx, 0, true, AL_CENTER, AL_TOP, COL_WHITE, COL_OUTLINE);
        if (button(SPR_UI_sMenuButton, xx, 47, 1, G.set.topPlay ? "Top" : "Bottom"))
            G.set.topPlay = !G.set.topPlay;
        // screen gap (only matters when the run is on the bottom screen)
        u32 gc = G.set.topPlay ? 0xFF808080 : COL_WHITE;
        rect(0, 73, BOT_W, 119, C2D_Color32(0, 0, 0, 200));
        text("Screen Gap", xx, 74, true, AL_CENTER, AL_TOP, gc, COL_OUTLINE);
        text(G.set.topPlay ? "(only used when playing on the bottom screen)"
                           : "Hide part of the level behind the hinge.", xx, 101, false, AL_CENTER, AL_TOP, gc, COL_OUTLINE);
        const GapPreset* gp = &GAP_PRESETS[G.set.gapPreset];
        snprintf(buf, sizeof buf, "%s", gp->name);
        if (button(SPR_UI_sMenuButton, xx, 137, 1, buf)) {
            G.set.gapPreset = (G.set.gapPreset + 1) % GAP_PRESET_COUNT;
            if (GAP_PRESETS[G.set.gapPreset].px >= 0) G.set.screenGap = GAP_PRESETS[G.set.gapPreset].px;
        }
        int v = G.set.screenGap * 100 / GAP_MAX;
        if (slider(xx, 170, 200, &v)) {
            G.set.screenGap = v * GAP_MAX / 100;
            G.set.gapPreset = GAP_PRESET_COUNT - 1;   // Custom
        }
        snprintf(buf, sizeof buf, "%d px   (line up the stripes)", G.set.screenGap);
        text(buf, xx, 180, false, AL_CENTER, AL_TOP, gc, COL_OUTLINE);
        if (button(SPR_UI_sMenuButton, xx, 216, 1, "Back")) set_page(PG_TOP);
        break; }
    case PG_QUIT:
        text("End the run?", xx, 60, true, AL_CENTER, AL_TOP, COL_WHITE, COL_OUTLINE);
        if (button(SPR_UI_sMenuButton, xx, 130, 1, "Nope!")) set_page(PG_TOP);
        if (button(SPR_UI_sMenuButton, xx, 176, 1, "Yes")) { game_end_run(); return; }
        break;
    case PG_RADIO: {
        text(RADIO_NAME(), xx, 14, true, AL_CENTER, AL_TOP, COL_WHITE, COL_OUTLINE);
        slider(xx, 56, 200, &G.set.musicVol);
        text("volume", xx, 66, false, AL_CENTER, AL_TOP, COL_WHITE, COL_OUTLINE);
        float yy = 140;
        int st = G.set.personalRadio, first = music_station_first(st), n = music_station_count(st);
        if (n == 0 || G.set.currentMusic < 0) {
            radio_empty_text(xx, yy, true);
        } else {
            int pos = G.set.currentMusic - first;
            for (int i = -2; i <= 2; i++) {   // the list wraps around the station; long names slide
                int ii = first + ((pos + i) % n + n) % n;
                text_scroll(music_track_name(ii), xx, yy + 20 * i, 196, true, i == 0 ? track_shown_frames() : 0,
                            music_track_ok(ii) ? COL_WHITE : 0xFF808080, i == 0 ? C2D_Color32(50, 100, 150, 255) : COL_OUTLINE);
            }
            int step = 0;   // up = the song above in the list, down = the one below
            if (arrow(xx + 124, yy - 20, true) || (UI.down & KEY_L)) step = -1;
            if (arrow(xx + 124, yy + 20, false) || (UI.down & KEY_R)) step = 1;
            if (step) G.set.currentMusic = first + ((pos + step) % n + n) % n;
        }
        if (button(G.set.loopMusic ? SPR_UI_sLoopMusicEnabled : SPR_UI_sLoopMusicDisabled, xx - 130, yy, 1, ""))
            G.set.loopMusic = !G.set.loopMusic;
        ui_pair_lr(UI.selCount, UI.selCount + 1);   // Back <-> station switch
        if (button(SPR_UI_sMenuButton, xx - 76, 216, 1, "Back")) set_page(PG_NONE);
        if (button(SPR_UI_sMenuButton, xx + 76, 216, 1, G.set.personalRadio ? "Cowhop" : "Personal") || (UI.down & KEY_Y))
            radio_switch();
        break; }
    case PG_SCORES: {   // Stats: replaces rScores (the weekly online board is gone)
        menu_bg(BOT_W);
        text("Stats", xx, 4, true, AL_CENTER, AL_TOP, COL_WHITE, COL_OUTLINE);
        const struct { const char* label; int value; } ROWS[] = {
            { "Coins collected", ST.coins }, { "Cowbelly coins found", ST.cowCoins },
            { "Enemies stomped", ST.stomps }, { "Best stomp combo", ST.bestCombo },
            { "Boxes opened", ST.boxes }, { "Chests opened", ST.chests },
            { "Hearts collected", ST.hearts }, { "Hearts lost", ST.deaths },
            { "Jumps", ST.jumps }, { "Skills used", ST.skills } };
        for (int i = 0; i < (int)(sizeof ROWS / sizeof ROWS[0]); i++) {
            float y = 42 + 15 * i;
            if (i % 2 == 0) rect(16, y - 7, BOT_W - 32, 15, C2D_Color32(255, 255, 255, 14));
            text(ROWS[i].label, 24, y, false, AL_LEFT, AL_MIDDLE, COL_LILAC, COL_OUTLINE);
            snprintf(buf, sizeof buf, "%d", ROWS[i].value);
            text(buf, BOT_W - 24, y, false, AL_RIGHT, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
        }
        if (button(SPR_UI_sMenuButton, xx, 214, 1, "Back") || (UI.down & KEY_B)) set_page(PG_NONE);
        break; }
    default: break;
    }
}
