#ifndef PW64_EU_PATCH_SPLITSCREEN_H
#define PW64_EU_PATCH_SPLITSCREEN_H

#include "patches.h"

/* Host functions implemented in eu/src/splitscreen_host.cpp (eu/recomp/eu_syms.ld). */
s32 pw64_split_enabled(void);
void pw64_player_switch(s32 player_idx);
void pw64_players_sync(void);
s32 pw64_active_player(void);
void pw64_set_split_enabled(s32 enabled);
s32 pw64_split_collision_mode(void);

#define SPLIT_COLLISION_OFF    0
#define SPLIT_COLLISION_BOUNCE 1
#define SPLIT_COLLISION_CRASH  2

/* Draws the other player's colored marker on the active player's radar. */
void splitDrawRadarOtherPlayer(s32 x, s32 y, f32 xOff, f32 yOff, f32 pitch);

/* Top/Bottom split-screen viewports (N64 y-up coordinates, 1-px seam at y=120). */
#define SPLIT_P1_Y0 121
#define SPLIT_P1_Y1 240
#define SPLIT_P2_Y0 0
#define SPLIT_P2_Y1 119
#define SPLIT_HALF_H 119

/* 1 while actively inside a 2P split-screen Hang Glider test, 0 otherwise. */
extern s32 gSplitActive;

/* 0 while rendering P1 (top), 1 while rendering P2 (bottom), -1 outside split draw. */
extern s32 gSplitRenderPlayer;

/* Restores a widescreen scissor restricted to the active split-screen half (3D channels). */
static inline void splitSetBandScissor(s32 player) {
    if (player == 0) {
        /* Top half: N64 y=121..240 -> screen y-down 0..119 */
        gEXSetScissor(gGfxDisplayListHead++, G_SC_NON_INTERLACE, G_EX_ORIGIN_LEFT, G_EX_ORIGIN_RIGHT,
                      0, 0, 0, SCREEN_HEIGHT - SPLIT_P1_Y0);
    } else if (player == 1) {
        /* Bottom half: N64 y=0..119 -> screen y-down 121..240 */
        gEXSetScissor(gGfxDisplayListHead++, G_SC_NON_INTERLACE, G_EX_ORIGIN_LEFT, G_EX_ORIGIN_RIGHT,
                      0, SCREEN_HEIGHT - SPLIT_P2_Y1, 0, SCREEN_HEIGHT);
    }
}

/*
 * Widescreen HUD scissor safe for gSPTextureRectangle (uvSprtDraw / uvFontGenDlist).
 * RT64's convertFixedRect subtracts horizontalMisalignment (< resScale.y) from a
 * G_EX_ORIGIN_LEFT scissor without clamping to 0 for Rectangle projections, yielding a
 * negative VkRect2D.offset.x on Vulkan (e.g. 1280x720 Expand + Clamp16x9) that drops all
 * HUD sprites and digits. Starting 1 N64 px from the left edge guarantees left >= 1 at
 * every resolution and aspect ratio while keeping all HUD elements unclipped.
 */
static inline void splitSetHudScissor(s32 player) {
    if (player == 0) {
        gEXSetScissor(gGfxDisplayListHead++, G_SC_NON_INTERLACE, G_EX_ORIGIN_LEFT, G_EX_ORIGIN_RIGHT,
                      1, 0, 0, SCREEN_HEIGHT - SPLIT_P1_Y0);
    } else if (player == 1) {
        gEXSetScissor(gGfxDisplayListHead++, G_SC_NON_INTERLACE, G_EX_ORIGIN_LEFT, G_EX_ORIGIN_RIGHT,
                      1, SCREEN_HEIGHT - SPLIT_P2_Y1, 0, SCREEN_HEIGHT);
    } else {
        gEXSetScissor(gGfxDisplayListHead++, G_SC_NON_INTERLACE, G_EX_ORIGIN_LEFT, G_EX_ORIGIN_RIGHT,
                      1, 0, 0, SCREEN_HEIGHT);
    }
}

#endif /* PW64_EU_PATCH_SPLITSCREEN_H */
