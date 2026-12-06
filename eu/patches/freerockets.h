#ifndef PW64_EU_PATCH_FREEROCKETS_H
#define PW64_EU_PATCH_FREEROCKETS_H

#include "patches.h"

#include "app/game.h"

/*
 * Rockets in free play: every vehicle fires the gyrocopter's rockets with L (the
 * gyrocopter also with Z, as always). With two players on one machine a hit
 * counts a point and the one who was hit starts again. Over the internet rockets
 * are not shared yet, so L does nothing there.
 */

/* The duel: with two players one can play to a number of hits or against the
 * clock. A tie at the end goes on until one of them scores. */
#define FREE_DUEL_OFF 0
#define FREE_DUEL_POINTS 1 /* value: hits that win */
#define FREE_DUEL_TIME 2   /* value: seconds */

/* Chosen before the flight is loaded; kept over restarts. */
void freeDuelConfigure(s32 mode, s32 value);
s32 freeDuelMode(void);
s32 freeDuelValue(void);
/* 0 while it goes on, 1 or 2 when player 1 or 2 has won. */
s32 freeDuelResult(void);
s32 freeDuelPoints(s32 player);
f32 freeDuelClock(void);

/* A flight is being set up: no rockets, no points. */
void freeRocketsReset(void);
/* Before the flight is unloaded. */
void freeRocketsRelease(void);
/* Before a player starts again (whose context is active). */
void freeRocketsDrop(Unk80362690_Unk0* slot, s32 player);
/* Before a player's vehicle moves (context active). */
void freeRocketsBeforeMove(Unk80362690_Unk0* slot, s32 player);
/* Once per frame after all players moved: fire, fly, hit. With two players the
 * context of either one may be active afterwards. */
void freeRocketsFrame(Unk80362690* arg0, s32 players);
/* Crosshair, points and messages in a player's HUD. */
void freeRocketsDrawHud(s32 player);

#endif /* PW64_EU_PATCH_FREEROCKETS_H */
