// Cowhop 3DS - drawing + immediate-mode UI: sprites from the tex3ds atlases, the m5x7 game font
// with draw_text_outlined-style outlines, makeButton-style buttons, sliders and d-pad focus.
#include "ui.h"
#include "sprites.h"
#include "font.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

UIInput UI;
static C2D_SpriteSheet sheets[SHEET_TOTAL];
static float z;   // painter's order: every draw gets a slightly higher depth

static float zn(void) { z += 0.0001f; return z; }

void ui_init(void) {
    for (int i = 0; i < SHEET_TOTAL; i++) {
        char path[64]; snprintf(path, sizeof path, "romfs:/gfx/sheet%d.t3x", i);
        sheets[i] = C2D_SpriteSheetLoad(path);
        if (!sheets[i]) svcBreak(USERBREAK_PANIC);
        // pixel art: no bilinear blur when drawing UI art at 2x
        C2D_Image im = C2D_SpriteSheetGetImage(sheets[i], 0);
        C3D_TexSetFilter((C3D_Tex*)im.tex, GPU_NEAREST, GPU_NEAREST);
    }
}
void ui_exit(void) {
    for (int i = 0; i < SHEET_TOTAL; i++) if (sheets[i]) C2D_SpriteSheetFree(sheets[i]);
}

void ui_input(void) {
    UI.down = hidKeysDown(); UI.held = hidKeysHeld(); UI.up = hidKeysUp();
    UI.touchDown = UI.down & KEY_TOUCH; UI.touchHeld = UI.held & KEY_TOUCH; UI.touchUp = UI.up & KEY_TOUCH;
    if (UI.touchHeld || UI.touchDown) {
        touchPosition tp; hidTouchRead(&tp);
        UI.tx = tp.px; UI.ty = tp.py; UI.lastTx = UI.tx; UI.lastTy = UI.ty;
    } else { UI.tx = UI.lastTx; UI.ty = UI.lastTy; }
    UI.navLock = UI.navLockNext; UI.navLockNext = false;
    if (UI.selCount > 0 && !UI.navLock) {
        if (UI.down & (KEY_DUP | KEY_CPAD_UP)) UI.sel = (UI.sel + UI.selCount - 1) % UI.selCount;
        if (UI.down & (KEY_DDOWN | KEY_CPAD_DOWN)) UI.sel = (UI.sel + 1) % UI.selCount;
    }
}

// ---- 3D slider: every draw call is shifted sideways by depth * eye * slider.
// depth > 0 sits behind the screen, < 0 pops out of it; 0 is the screen itself.
static float eyeK = 0, depthX = 0;
bool ui_eye2 = false;
void ui_stereo(float eyeTimesStrength, bool secondEye) { eyeK = eyeTimesStrength; depthX = 0; ui_eye2 = secondEye; }
void ui_depth(float d) { depthX = eyeK * d; }

void ui_scene(C3D_RenderTarget* t) { C2D_SceneBegin(t); z = 0; depthX = 0; }
void ui_reset_focus(void) { UI.sel = 0; }
void ui_nav(const signed char (*nav)[4], int count) {
    UI.navLockNext = true;
    if (!UI.navLock || UI.sel < 0 || UI.sel >= count) return;   // first frame: ui_input already moved it
    static const u32 K[4] = { KEY_DUP | KEY_CPAD_UP, KEY_DDOWN | KEY_CPAD_DOWN, KEY_DLEFT | KEY_CPAD_LEFT, KEY_DRIGHT | KEY_CPAD_RIGHT };
    for (int d = 0; d < 4; d++)
        if ((UI.down & K[d]) && nav[UI.sel][d] >= 0) { UI.sel = nav[UI.sel][d]; break; }
}
void ui_pair_lr(int a, int b) {
    if (UI.sel == a && (UI.down & (KEY_DRIGHT | KEY_CPAD_RIGHT))) UI.sel = b;
    else if (UI.sel == b && (UI.down & (KEY_DLEFT | KEY_CPAD_LEFT))) UI.sel = a;
}
void ui_end_focus(void) {
    if (UI.keepFocus) { UI.keepFocus = false; return; }   // widgets counted were the old page's
    if (UI.sel >= UI.selCount && UI.selCount > 0) UI.sel = UI.selCount - 1;
}

static void draw_image(int s_, int f, float x, float y, float kx, float ky, float alpha, u32 tintCol, float shade, bool tinted) {
    const SpriteDef* s = &SPRITES[s_];
    f %= s->frames; if (f < 0) f += s->frames;
    float sx = kx / s->scale, sy = ky / s->scale;   // image already stored at s->scale
    C2D_ImageTint tint;
    if (tinted && shade < 0) C2D_PlainImageTint(&tint, C2D_Color32(0, 0, 0, 255), 1.0f + shade);   // multiply by -shade
    else if (tinted) C2D_PlainImageTint(&tint, tintCol, 1.0f);
    else C2D_AlphaImageTint(&tint, alpha);
    float w = s->w * fabsf(kx), ox = s->ox * fabsf(kx), oy = s->oy * ky;
    x += depthX;
    for (int k = 0; k < s->strips; k++) {
        C2D_Image img = C2D_SpriteSheetGetImage(sheets[s->sheet[f]], s->index[f] + k);
        float yy = y - oy + k * SPR_STRIP_H * fabsf(sy);
        // citro2d keeps the quad at x..x+|w| and only mirrors the texture for a negative
        // scale, so a flipped sprite's left edge is x - (w - ox).
        if (kx >= 0) C2D_DrawImageAt(img, x - ox, yy, zn(), &tint, sx, sy);
        else         C2D_DrawImageAt(img, x - (w - ox), yy, zn(), &tint, sx, sy);
    }
}
void spr(int s, float frame, float x, float y, float k, int facing, float alpha) {
    draw_image(s, (int)floorf(frame), x, y, facing < 0 ? -k : k, k, alpha, 0, 0, false);
}
// image_blend-style darkening: bright 1 = normal, 0.5 = c_gray (8421504)
void spr_shade(int s, float frame, float x, float y, float kx, float ky, float bright) {
    draw_image(s, (int)floorf(frame), x, y, kx, ky, 1, 0, bright < 0.999f ? -bright : 0, bright < 0.999f);
}
void spr_xy(int s, float frame, float x, float y, float kx, float ky, float alpha) {
    draw_image(s, (int)floorf(frame), x, y, kx, ky, alpha, 0, 0, false);
}
// rotated sprite (GameMaker image_angle: degrees, counter-clockwise), rotating about its origin;
// negative kx / ky mirror the sprite like a negative image_xscale / image_yscale
void spr_rot2(int s_, float frame, float x, float y, float kx, float ky, float angleDeg, float alpha) {
    const SpriteDef* s = &SPRITES[s_];
    int f = ((int)floorf(frame)) % s->frames; if (f < 0) f += s->frames;
    C2D_Image img = C2D_SpriteSheetGetImage(sheets[s->sheet[f]], s->index[f]);
    float a = angleDeg * 3.14159265f / 180, ca = cosf(a), sa = sinf(a);
    float dx = (s->w / 2.0f - s->ox) * kx, dy = (s->h / 2.0f - s->oy) * ky;   // origin -> image centre
    float cx = x + depthX + dx * ca + dy * sa, cy = y - dx * sa + dy * ca;
    C2D_ImageTint tint; C2D_AlphaImageTint(&tint, alpha);
    C2D_DrawImageAtRotated(img, cx, cy, zn(), -a, &tint, kx / s->scale, ky / s->scale);
}
void spr_rot(int s, float frame, float x, float y, float k, float angleDeg, float alpha) {
    spr_rot2(s, frame, x, y, k, k, angleDeg, alpha);
}
void rect(float x, float y, float w, float h, u32 col) { C2D_DrawRectSolid(x + depthX, y, zn(), w, h, col); }
void line(float x0, float y0, float x1, float y1, float th, u32 col) { C2D_DrawLine(x0 + depthX, y0, col, x1 + depthX, y1, col, th, zn()); }

// ---- m5x7 text (fMain), drawn like draw_text_outlined: 8 offset copies then the fill
// horizontal clip window for text (scrolling names); glyphs straddling an edge are cropped
static float clipLx = -1e9f, clipRx = 1e9f;
static const Glyph* glyph(char c) {
    int i = (unsigned char)c - FONT_FIRST;
    if (i < 0 || i >= FONT_COUNT) i = 0;
    return &FONT_GLYPHS[i];
}
static float line_width(const char* s, int n, bool big) {
    float w = 0;
    for (int i = 0; i < n; i++) w += glyph(s[i])->shift;
    return big ? w : w / 2;
}
// One line of text kept inside maxW px around cx: centred if it fits, otherwise it scrolls
// (pause, slide to the end, pause, jump back). t = frames since this text appeared.
void text_scroll(const char* s, float cx, float y, float maxW, bool big, int t, u32 col, u32 outline) {
    float w = text_width(s, big);
    if (w <= maxW) { text(s, cx, y, big, AL_CENTER, AL_MIDDLE, col, outline); return; }
    const int PAUSE = 90;
    float over = w - maxW, speed = big ? 0.75f : 0.5f;
    int travel = (int)ceilf(over / speed), cycle = PAUSE + travel + PAUSE;
    int p = t % cycle;
    float off = p < PAUSE ? 0 : p < PAUSE + travel ? (p - PAUSE) * speed : over;
    float l = cx - maxW / 2;
    clipLx = l - 1; clipRx = l + maxW + 1;   // +-1 keeps the outline
    text(s, l - off, y, big, AL_LEFT, AL_MIDDLE, col, outline);
    clipLx = -1e9f; clipRx = 1e9f;
}
float text_width(const char* s, bool big) {
    float best = 0; const char* p = s;
    while (*p) { int n = strcspn(p, "\n"); float w = line_width(p, n, big); if (w > best) best = w; p += n; if (*p) p++; }
    return best;
}
static void draw_line(const char* s, int n, float x, float y, bool big, u32 col) {
    float k = big ? 1 : 0.5f;
    C2D_ImageTint tint; C2D_PlainImageTint(&tint, col, 1.0f);
    for (int i = 0; i < n; i++) {
        const Glyph* g = glyph(s[i]);
        int gi = (int)(g - FONT_GLYPHS);
        if (g->w > 0 && s[i] != ' ') {
            C2D_Image img = C2D_SpriteSheetGetImage(sheets[FONT_SHEET], gi * 2 + (big ? 0 : 1));
            float gx = floorf(x + depthX + g->offset * k), gw = g->w * k;
            float clipL = clipLx + depthX, clipR = clipRx + depthX;
#ifdef __3DS__
            gw = img.subtex->width;
#endif
            if (gx >= clipL && gx + gw <= clipR)
                C2D_DrawImageAt(img, gx, floorf(y), zn(), &tint, 1, 1);
#ifdef __3DS__
            else if (gx + gw > clipL && gx < clipR) {   // crop the glyph's texture to the window
                Tex3DS_SubTexture st = *img.subtex;
                int cutL = gx < clipL ? (int)ceilf(clipL - gx) : 0, cutR = gx + gw > clipR ? (int)ceilf(gx + gw - clipR) : 0;
                if (cutL + cutR < st.width) {
                    float du = (st.right - st.left) / st.width;
                    st.left += du * cutL; st.right -= du * cutR; st.width -= cutL + cutR;
                    img.subtex = &st;
                    C2D_DrawImageAt(img, gx + cutL, floorf(y), zn(), &tint, 1, 1);
                }
            }
#endif
        }
        x += g->shift * k;
    }
}
void text(const char* s, float x, float y, bool big, int ha, int va, u32 col, u32 outline) {
    float lh = big ? FONT_LINE_H : FONT_LINE_H / 2;
    int lines = 1; for (const char* p = s; *p; p++) if (*p == '\n') lines++;
    float y0 = va == AL_TOP ? y : va == AL_MIDDLE ? y - lh * lines / 2 : y - lh * lines;
    const char* p = s;
    for (int li = 0; li < lines; li++) {
        int n = strcspn(p, "\n");
        float w = line_width(p, n, big);
        float x0 = ha == AL_LEFT ? x : ha == AL_CENTER ? x - w / 2 : x - w;
        float yy = y0 + li * lh;
        if (outline) {
            static const int D[8][2] = {{1,1},{-1,-1},{0,1},{1,0},{0,-1},{-1,0},{-1,1},{1,-1}};
            for (int d = 0; d < 8; d++) draw_line(p, n, x0 + D[d][0], yy + D[d][1], big, outline);
        }
        draw_line(p, n, x0, yy, big, col);
        p += n; if (*p) p++;
    }
}

// makeButton: sprite frame 1 while held, outlined label, fires on press (+ d-pad focus / A)
bool button(int sprite, float x, float y, float k, const char* label) {
    const SpriteDef* s = &SPRITES[sprite];
    int id = UI.selCount++;
    bool focus = UI.sel == id;
    float l = x - s->ox * k, t = y - s->oy * k, r = l + s->w * k, b = t + s->h * k;
    bool inside = UI.tx >= l && UI.tx < r && UI.ty >= t && UI.ty < b;
    bool pressed = (UI.touchDown && inside) || (focus && (UI.down & KEY_A));
    bool held = (UI.touchHeld && inside) || (focus && (UI.held & KEY_A));
    if (UI.touchDown && inside) UI.sel = id;
    spr(sprite, held && s->frames > 1 ? 1 : 0, x, y, k, 1, 1);
    if (focus) {   // focus marker for d-pad use: a white arrow pointing at the button
        float ay = floorf((t + b) / 2), ax = l - 2;
        for (int i = 0; i < 4; i++) rect(ax - 2 - i, ay - i, 1, 1 + 2 * i, COL_WHITE);
    }
    if (label && *label) text(label, (l + r) / 2, (t + b) / 2 + (held ? 1 : 0), true, AL_CENTER, AL_MIDDLE, COL_WHITE, COL_OUTLINE);
    if (pressed) UI.clickSound = true;
    return pressed;
}

// volume slider like oSettings: 200px line, value*2 px, 16x16 knob, d-pad left/right when focused
bool slider(float x, float y, float w, int* value) {
    int id = UI.selCount++;
    bool focus = UI.sel == id, changed = false;
    float l = x - w / 2;
    if (UI.touchHeld && UI.tx >= l - 30 && UI.tx <= l + w + 30 && UI.ty >= y - 30 && UI.ty <= y + 30) {
        int v = (int)((UI.tx - l) / w * 100 + 0.5f);
        v = v < 0 ? 0 : v > 100 ? 100 : v;
        if (v != *value) { *value = v; changed = true; }
        UI.sel = id;
    }
    if (focus) {
        if ((UI.held & (KEY_DLEFT | KEY_CPAD_LEFT)) && *value > 0) { (*value)--; changed = true; }
        if ((UI.held & (KEY_DRIGHT | KEY_CPAD_RIGHT)) && *value < 100) { (*value)++; changed = true; }
    }
    rect(l, y - 1, w, 2, COL_WHITE);
    float kx = l + *value / 100.0f * w;
    rect(kx - 8, y - 8, 16, 16, focus ? C2D_Color32(255, 255, 0, 255) : COL_WHITE);
    return changed;
}
