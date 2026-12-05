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
