// Cowhop 3DS - drawing + immediate-mode UI helpers (sprites, m5x7 text, buttons, sliders)
#pragma once
#include <3ds.h>
#include <citro2d.h>
#include <stdbool.h>

#define TOP_W 400
#define TOP_H 240
#define BOT_W 320
#define BOT_H 240

#define COL_WHITE   0xFFFFFFFF
#define COL_OUTLINE C2D_Color32(102, 77, 125, 255)   // global.outlineColor
#define COL_YELLOW  C2D_Color32(255, 230, 120, 255)
#define COL_LILAC   C2D_Color32(0xcf, 0xb8, 0xff, 255)

enum { AL_LEFT, AL_CENTER, AL_RIGHT };
enum { AL_TOP, AL_MIDDLE, AL_BOTTOM };

typedef struct {
    u32 down, held, up;
    bool touchDown, touchHeld, touchUp;
    int tx, ty, lastTx, lastTy;
    int sel, selCount;   // d-pad focus among buttons/sliders on the current screen
    bool navLock, navLockNext;   // the screen moves the focus itself (ui_nav)
    bool clickSound;
    bool keepFocus;      // the screen changed this frame: don't clamp the restored cursor
} UIInput;
extern UIInput UI;

void ui_init(void);
void ui_exit(void);
void ui_input(void);              // after hidScanInput
// 3D slider: draw the top screen once per eye with ui_stereo(+-slider, rightEye), then put each
// layer at its depth with ui_depth (behind the screen > 0 > in front). ui_eye2 is true while
// drawing the second eye, so per-frame movement in draw code only happens once.
void ui_stereo(float eyeTimesStrength, bool secondEye);
void ui_depth(float d);
extern bool ui_eye2;
void ui_scene(C3D_RenderTarget* t);  // begin drawing to a screen (resets draw order + focus count)
void ui_end_focus(void);          // call after the bottom screen's widgets, clamps focus
void ui_reset_focus(void);
// d-pad map for a screen laid out in 2D: nav[id] = { up, down, left, right } (-1 = stay put).
// Call before drawing the widgets; it replaces the plain up/down order for that screen.
void ui_nav(const signed char (*nav)[4], int count);
// two widgets side by side (ids a, b): left / right jumps between them
void ui_pair_lr(int a, int b);

// k = scale relative to the original art (world art: 0.5 = 1 screen px per 2 room px)
void spr(int spr, float frame, float x, float y, float k, int facing, float alpha);
void spr_rot(int spr, float frame, float x, float y, float k, float angleDeg, float alpha);
void spr_rot2(int spr, float frame, float x, float y, float kx, float ky, float angleDeg, float alpha);
void spr_shade(int spr, float frame, float x, float y, float kx, float ky, float bright);
void spr_xy(int spr, float frame, float x, float y, float kx, float ky, float alpha);
void rect(float x, float y, float w, float h, u32 col);
void line(float x0, float y0, float x1, float y1, float th, u32 col);
// big = original GUI size (2px font pixels), otherwise exact 1px m5x7
void text(const char* s, float x, float y, bool big, int halign, int valign, u32 col, u32 outline);
float text_width(const char* s, bool big);
// one line clipped to maxW around cx; scrolls back and forth if longer (t = frames shown)
void text_scroll(const char* s, float cx, float y, float maxW, bool big, int t, u32 col, u32 outline);

bool button(int sprite, float x, float y, float k, const char* label);  // returns true when activated
bool slider(float x, float y, float w, int* value);                    // 0..100, w px wide
