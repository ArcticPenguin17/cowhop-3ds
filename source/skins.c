// Cowhop 3DS - skin / hat / pet data, the shop merch list and the wardrobe logic
// (oPlayerSkin, oShop, oSkinSelector, oPetRoom in the original).
#include "skins.h"
#include <stdio.h>
#include <string.h>

Wardrobe W;

const char* SKIN_NAMES[SKIN_COUNT] = { "Cowbelly", "Harambert", "RoboCow_mk1", "Chicken Person", "Kool Shoes",
    "Missing Skin", "Automail Arms", "Snowman", "Empire Armor", "Formal Shoes", "Alien" };
// skinData[2]: which slot a piece fits (0 = full skin). 2 body, 3 hands, 4 feet.
const int SKIN_SLOT[SKIN_COUNT] = { 0, 0, 0, 0, 4, 0, 3, 0, 2, 4, 0 };
const char* HEADITEM_NAMES[HEADITEM_COUNT] = { "None", "Space Helmet", "Trophy Helmet", "Weird Helmet", "Horns",
    "Proper Helmet", "Captain's Cap", "Advanced Helmet", "Ogre Ears", "AtomHat", "Spooky Hat", "Backwards Cap",
    "Trainer Hat", "Explorer Hat", "Magic Hat", "Parrot Hat", "Bitebat Beanie", "Lovestruck Hat", "Bowler Hat",
    "Holiday Hat", "Lizerd Hat", "Sunglasses",
    "Arctic's Hat" };   // 22: port-only, from the secret code "thepenguin"
const char* PET_NAMES[PET_COUNT] = { "Snekosaur", "Lucky Chicken", "Hedgebird", "Jumper", "Flying Spaghetti", "Smoth", "Puptato" };
const char* PET_DESCS[PET_COUNT] = {
    "Cross-breed of snek and dinosaur.\nLegend says it brings the blessings of good health.\n[Gives an additional heart.]",
    "This Chicken brings you luck over the next 5 yrs.\nTake good care of her!\n[Gives a bit more blue coin luck.]",
    "A very nimble species of bird.\nHe inspires you to go fast.\n[Gives a bit more speed.]",
    "A weird flying creature with mustache.\nHe also wears a hat. Some say he likes going into pipes.\n[Gives a bit jump height.]",
    "A flying spaghetti monster.\nBelieved by many to be a diety.\n[Blesses you with much higher enemy boosts.]",
    "A rare cross breed between a sloth and a moth.\nYou have to stop asking questions.\n[Blesses you with much longer buff time.]",
    "This good boy will protect you from harm!\nPlease take good care of him.\n[Throws random potatoes at enemies.]" };
const int PET_UI[PET_COUNT] = { SPR_UI_sSnekosaur, SPR_UI_sChicken, SPR_UI_sHedgeHog, SPR_UI_sJumper, SPR_UI_sSpaghetti, SPR_UI_sSmoth, SPR_UI_sPuptato };
const int PET_SPRITE[PET_COUNT] = { SPR_sSnekosaur, SPR_sChicken, SPR_sHedgeHog, SPR_sJumper, SPR_sSpaghetti, SPR_sSmoth, SPR_sPuptato };

// oShop merch[]: id = index (also the sMerchItems frame). Everything is priced in blue Cowbelly
// coins (merch[2] = 1). The five real-money items of the phone version (RoboCow_mk1, Parrot Hat,
// Missing Skin, Lizerd Hat, Sunglasses: $2-5) cost 10 blue coins per dollar here.
const Merch MERCH[MERCH_COUNT] = {
    { "ogre ears",         MERCH_INDIE, UNLOCK_HAT,  8,  true,  100 },
    { "atom cap",          MERCH_INDIE, UNLOCK_HAT,  9,  true,  30 },
    { "spooky hat",        MERCH_INDIE, UNLOCK_HAT,  10, true,  50 },
    { "RoboCow_mk1",       MERCH_SET,   UNLOCK_SKIN, 2,  true,  30 },
    { "Snekosaur Egg",     MERCH_PET,   UNLOCK_PET,  0,  true,  150 },
    { "Lucky Chicken Egg", MERCH_PET,   UNLOCK_PET,  1,  true,  150 },
    { "Hedgebird Egg",     MERCH_PET,   UNLOCK_PET,  2,  true,  150 },
    { "Jumper Egg",        MERCH_PET,   UNLOCK_PET,  3,  true,  150 },
    { "Spaghetti Egg",     MERCH_PET,   UNLOCK_PET,  4,  true,  200 },
    { "Magic Hat",         MERCH_INDIE, UNLOCK_HAT,  14, true,  30 },
    { "Smoth Egg",         MERCH_PET,   UNLOCK_PET,  5,  true,  150 },
    { "Parrot Hat",        MERCH_INDIE, UNLOCK_HAT,  15, true,  30 },
    { "Bitebat Beanie",    MERCH_INDIE, UNLOCK_HAT,  16, true,  80 },
    { "Bowler Hat",        MERCH_INDIE, UNLOCK_HAT,  18, true,  30 },
    { "Kool Shoes",        MERCH_INDIE, UNLOCK_SKIN, 4,  true,  20 },
    { "Chicken Person",    MERCH_SET,   UNLOCK_SKIN, 3,  true,  200 },
    { "Missing Skin",      MERCH_SET,   UNLOCK_SKIN, 5,  true,  20 },
    { "Holiday Hat",       MERCH_INDIE, UNLOCK_HAT,  19, true,  75 },
    { "Lizerd Hat",        MERCH_INDIE, UNLOCK_HAT,  20, true,  40 },
    { "Puptato Egg",       MERCH_PET,   UNLOCK_PET,  6,  true,  150 },
    { "Automail Arms",     MERCH_INDIE, UNLOCK_SKIN, 6,  true,  100 },
    { "Snowman Skin",      MERCH_SET,   UNLOCK_SKIN, 7,  true,  150 },
    { "Sunglasses",        MERCH_INDIE, UNLOCK_HAT,  21, true,  50 },
    { "Empire Armor",      MERCH_INDIE, UNLOCK_SKIN, 8,  true,  69 },
    { "Formal Shoes",      MERCH_INDIE, UNLOCK_SKIN, 9,  true,  20 },
    { "Alien Skin",        MERCH_SET,   UNLOCK_SKIN, 10, true,  200 },
};
const int MERCH_ORDER[MERCH_COUNT] = { 17, 18, 10, 13, 23, 6, 22, 8, 20, 1, 7, 12, 11, 5, 4, 15, 16, 9, 3, 19, 0, 21, 2, 14, 24, 25 };

void wardrobe_defaults(void) {
    memset(&W, 0, sizeof W);
    W.skin[0] = W.skin[1] = true;     // Cowbelly + Harambert
    W.hat[0] = W.hat[1] = true;       // None + Space Helmet
    W.hat_ = 1; W.pet_ = -1;
}

bool merch_owned(int m) {
    const Merch* x = &MERCH[m];
    return x->kind == UNLOCK_SKIN ? W.skin[x->target] : x->kind == UNLOCK_HAT ? W.hat[x->target] : W.pet[x->target];
}
void merch_unlock(int m) {
    const Merch* x = &MERCH[m];
    if (x->kind == UNLOCK_SKIN) W.skin[x->target] = true;
    else if (x->kind == UNLOCK_HAT) W.hat[x->target] = true;
    else { W.pet[x->target] = true; if (W.pet_ < 0) W.pet_ = x->target; }
}

bool skin_fits(int skin, int slot) {
    if (!W.skin[skin]) return false;
    if (SKIN_SLOT[skin] == 0) return true;
    return (slot == SLOT_BODY && SKIN_SLOT[skin] == 2) || (slot == SLOT_HANDS && SKIN_SLOT[skin] == 3) ||
           (slot == SLOT_FEET && SKIN_SLOT[skin] == 4);
}

void wardrobe_cycle(int slot, int dir) {
    if (slot == SLOT_HAT) {
        int i = W.hat_;
        for (int n = 0; n < HEADITEM_COUNT; n++) { i = (i + dir + HEADITEM_COUNT) % HEADITEM_COUNT; if (W.hat[i]) break; }
        W.hat_ = i;
        return;
    }
    int* cur = slot == SLOT_HEAD ? &W.head : slot == SLOT_BODY ? &W.body : slot == SLOT_HANDS ? &W.hands : &W.feet;
    int i = *cur;
    for (int n = 0; n < SKIN_COUNT; n++) { i = (i + dir + SKIN_COUNT) % SKIN_COUNT; if (skin_fits(i, slot)) break; }
    *cur = i;
}

const char* wardrobe_label(int slot, char* buf, int n) {
    switch (slot) {
    case SLOT_HAT:   snprintf(buf, n, "%s", HEADITEM_NAMES[W.hat_]); break;
    case SLOT_HEAD:  snprintf(buf, n, "%s Head", SKIN_NAMES[W.head]); break;
    case SLOT_BODY:  snprintf(buf, n, "%s Body", SKIN_NAMES[W.body]); break;
    case SLOT_HANDS: snprintf(buf, n, SKIN_SLOT[W.hands] ? "%s" : "%s Arms", SKIN_NAMES[W.hands]); break;
    case SLOT_FEET:  snprintf(buf, n, SKIN_SLOT[W.feet] ? "%s" : "%s Feet", SKIN_NAMES[W.feet]); break;
    }
    return buf;
}

void pet_cycle(int dir) {
    int i = W.pet_ < 0 ? (dir > 0 ? PET_COUNT - 1 : 0) : W.pet_;
    for (int n = 0; n < PET_COUNT; n++) { i = (i + dir + PET_COUNT) % PET_COUNT; if (W.pet[i]) { W.pet_ = i; return; } }
}
