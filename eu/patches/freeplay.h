#ifndef PW64_EU_PATCH_FREEPLAY_H
#define PW64_EU_PATCH_FREEPLAY_H

#include "patches.h"

#include "app/game.h"

/*
 * Free play: explore an island without a task. A flight test of that island and
 * vehicle is loaded for its start pad, weather and landing pads, with every
 * target list emptied. No time limit, fuel stays full, nothing is scored or
 * saved. freeplay.c holds the mode, splitscreen.c calls into it from the title
 * menu, the test setup, the flight loop and the teardown.
 */

/* 1 from the start of a free flight until the title screen is loaded again. */
extern s32 gFreePlayActive;

/* Title screen was (re)loaded. Returns 1 if the player comes from free play. */
s32 freeplayOnTitleLoad(void);

/* Returns 1 once if the pause menu asked for the selection screen. */
s32 freeplayTakeReopen(void);

/* Island, vehicle and pilot selection on the title screen. Returns 1 after the
 * flight has been set up (next state: GAME_STATE_TEST_SETUP), 0 on "back". */
s32 freeplayRunSelectScreen(void);

/* Hooks of gameUpdateStateTestSetup: after taskInitTest and after taskLoad. */
void freeplayInitTask(Unk80362690* arg0, Unk80362690_Unk0* slot);
void freeplayAfterTaskLoad(Unk80362690* arg0);

/* One frame of GAME_STATE_TEST_UPDATE in free play. Returns the next state. */
s32 freeplayUpdate(Unk80362690* arg0);

/* Drawing and text helpers that live in splitscreen.c. */
#define UI_LANG_EN 0
#define UI_LANG_DE 1
#define UI_LANG_FR 2
s32 splitUiLanguage(void);
void splitDrawBoxFill(s32 x0, s32 y0, s32 x1, s32 y1, u8 r, u8 g, u8 b, u8 a);
void splitDrawBoxBorder(s32 x0, s32 y0, s32 x1, s32 y1, s32 t, u8 r, u8 g, u8 b, u8 a);
s32 splitEncodeBold(const char* src, s16* dst, s32 maxChars);
void splitPrintBoldCentered(s32 cx, s32 y, const char* ascii, u8 r, u8 g, u8 b, u8 a);
const char* splitPilotName(u16 pilot);

#endif /* PW64_EU_PATCH_FREEPLAY_H */
