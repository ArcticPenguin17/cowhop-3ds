// Cowhop 3DS - player skins, head items (hats), pets and the shop's merch list
// (oPlayerSkin, oShop, oPet / oPetRoom in the original)
#pragma once
#include <stdbool.h>
#include "sprites.h"

#define PET_COUNT 7
enum { PART_HEAD, PART_BODY, PART_FHAND, PART_BHAND, PART_FFOOT, PART_BFOOT, PART_HAT };
enum { SLOT_HAT, SLOT_HEAD, SLOT_BODY, SLOT_HANDS, SLOT_FEET, SLOT_COUNT };
enum { PET_SNEKOSAUR, PET_CHICKEN, PET_HEDGEBIRD, PET_JUMPER, PET_SPAGHETTI, PET_SMOTH, PET_PUPTATO };

extern const char* SKIN_NAMES[SKIN_COUNT];
extern const int   SKIN_SLOT[SKIN_COUNT];         // 0 = full skin (any part), else the only slot it fits
extern const char* HEADITEM_NAMES[HEADITEM_COUNT];
#define HAT_ARCTIC 22   // Arctic's Hat (port-only, secret code)
extern const char* PET_NAMES[PET_COUNT];
extern const char* PET_DESCS[PET_COUNT];
extern const int   PET_SPRITE[PET_COUNT];
extern const int   PET_UI[PET_COUNT];       // full-size pet sprites for menus

typedef enum { MERCH_PET, MERCH_SET, MERCH_INDIE } MerchTab;
typedef enum { UNLOCK_SKIN, UNLOCK_HAT, UNLOCK_PET } UnlockKind;
typedef struct {
    const char* name;
    MerchTab tab;
    UnlockKind kind; int target;
    bool blueCoins;   // paid with blue Cowbelly coins (every item in the original shop)
    int price;
} Merch;
#define MERCH_COUNT 26
extern const Merch MERCH[MERCH_COUNT];
extern const int MERCH_ORDER[MERCH_COUNT];     // shop display order (merchandise[])

typedef struct {
    bool skin[SKIN_COUNT], hat[HEADITEM_COUNT], pet[PET_COUNT];   // owned
    int head, body, hands, feet, hat_;                               // worn
    int pet_;                                                        // active pet (-1 none)
} Wardrobe;
extern Wardrobe W;

void wardrobe_defaults(void);
bool merch_owned(int m);
void merch_unlock(int m);
bool skin_fits(int skin, int slot);
void wardrobe_cycle(int slot, int dir);     // skin selector arrows
const char* wardrobe_label(int slot, char* buf, int n);
void pet_cycle(int dir);                    // pet room arrows
