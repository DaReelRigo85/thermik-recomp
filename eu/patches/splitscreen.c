// EU 2-Player Split-Screen PoC (Phase 1-2: Top/Bottom Hang Glider).
//
// Strictly isolated under eu/patches/. When pw64_split_enabled() is 0 (default),
// every patched function runs the unmodified single-player path.

#include "splitscreen.h"

#include <uv_audio.h>
#include <uv_chan.h>
#include <uv_controller.h>
#include <uv_dobj.h>
#include <uv_environment.h>
#include <uv_graphics.h>
#include <uv_matrix.h>
#include <uv_memory.h>
#include <uv_model.h>
#include <uv_sprite.h>
#include <uv_texture.h>

#include "app/camera.h"
#include "app/cannonball.h"
#include "app/demo.h"
#include "app/env_sound.h"
#include "app/environment.h"
#include "app/fdr.h"
#include "app/game.h"
#include "app/gyrocopter.h"
#include "app/hang_glider.h"
#include "app/hud.h"
#include "app/jumble_hopper.h"
#include "app/level.h"
#include "app/proxanim.h"
#include "app/results.h"
#include "app/rocket_belt.h"
#include "app/save.h"
#include "app/skydiving.h"
#include "app/snd.h"
#include "app/task.h"
#include "app/text_data.h"
#include "app/title_screen.h"
#include "app/wind_objects.h"
#include "app/code_61A60.h"
#include "app/code_7C4C0.h"
#include "app/code_7FE00.h"
#include "app/code_9A960.h"
#include "app/code_A8C30.h"
#include "app/code_B2900.h"
#include "app/code_D2B10.h"

// ---------------------------------------------------------------------------
//  Shared split-screen runtime state (in patch .bss, 0x80801000+ ext RDRAM)
// ---------------------------------------------------------------------------
s32 gSplitActive = 0;
s32 gSplitRenderPlayer = -1;

static u8 sPlayerDone[2];
static u8 sP2VehicleData[0x740] __attribute__((aligned(16)));
static Camera sP2Camera __attribute__((aligned(16)));
static Unk80364210 sP2Results __attribute__((aligned(16)));

// Enlarged double-buffered matrix stack & split-screen sub-display-list in
// extended RDRAM so two full 3D views + two HUDs never overflow N64 static pools.
#define SPLIT_NUM_MATRICES 2048
#define SPLIT_DL_COMMANDS 16384
#define SPLIT_SPRITE_SLOTS 32
#define SPLIT_SPRITE_DL_LEN 48
static Mtx sSplitMstack[2][SPLIT_NUM_MATRICES] __attribute__((aligned(16)));
static Gfx sSplitDL[2][SPLIT_DL_COMMANDS] __attribute__((aligned(16)));
static Gfx sSplitSprtDL[2][SPLIT_SPRITE_SLOTS][SPLIT_SPRITE_DL_LEN] __attribute__((aligned(16)));
static s32 sSplitSprtFrame = -1;
static s32 sSplitSprtIdx = 0;

// ---------------------------------------------------------------------------
//  External EU game globals (resolved via eu/recomp/eu_data_syms.toml)
// ---------------------------------------------------------------------------
extern s16 gGfxMstackIdx;
extern u16 gGfxFbIndex;
extern s32 gGfxFrameCount;
extern u32 gGfxStateStackData;
extern u32 gGfxBoundTexture;
extern Gfx* gGfxDisplayListHead;

extern ControllerInfo gControllerInfo[UV_MAX_CONTROLLERS];
extern UserEventCallbackInfo D_8025BF00[30];
extern SystemEventCallbackInfo D_8025C3F0[5];

extern Unk80362690* D_80362690;
extern Unk80362690 D_80362698;
extern u8 D_80362748[1][0x740];
extern Camera D_80362E88[1];
extern Unk80364210 D_80364210[1];
extern HangGliderData* D_803676F0;
extern GyrocopterData* D_803676F4;
extern RocketBeltData* D_803676F8;
extern CannonballData* D_803676FC;
extern SkyDivingData* D_80367700;
extern BirdmanData* D_80367704;
extern JumbleHopperData* D_80367708;
extern s32 D_8036770C;
extern s32 D_8034F160;
extern s32 D_8034F164;
extern f32 D_8034F850;
extern f32 D_8034F854;
extern u8 D_8037DC84;

// Helpers declared in game.c / pause / gyrocopter / snd
void func_802EBBC8(Unk80362690* arg0);
s32 func_8032CF28(Unk80362690* arg0);
void func_8032CC44(Unk80362690* arg0);
void func_8032D51C(s32 arg0);
void func_8033E3A8(s32 arg0);
void func_802F50CC(GyrocopterData* arg0);

// ---------------------------------------------------------------------------
//  1. Enlarged matrix stack (350 -> 2048 matrices per framebuffer)
// ---------------------------------------------------------------------------
RECOMP_PATCH void uvGfxMstackPushF(Mtx4F* src) {
    gGfxMstackIdx++;
    if (gGfxMstackIdx >= SPLIT_NUM_MATRICES) {
        _uvDebugPrintf("gfx : too many double buffered matrices [%d]\n", gGfxMstackIdx);
        gGfxMstackIdx--;
        return;
    }
    uvMat4CopyF2L(&sSplitMstack[gGfxFbIndex][gGfxMstackIdx], src);
}

RECOMP_PATCH void uvGfxMstackPushL(Mtx src) {
    gGfxMstackIdx++;
    if (gGfxMstackIdx >= SPLIT_NUM_MATRICES) {
        _uvDebugPrintf("gfx : too many double buffered matrices [%d]\n", gGfxMstackIdx);
        gGfxMstackIdx--;
        return;
    }
    uvMat4CopyL(&sSplitMstack[gGfxFbIndex][gGfxMstackIdx], src);
}

RECOMP_PATCH Mtx* uvGfxMstackTop(void) {
    return &sSplitMstack[gGfxFbIndex][gGfxMstackIdx];
}

// Per-draw sprite display-list ring buffer during split-screen so P2's HUD
// sprites (Speed/Timer/SeaLevel/Radar) never overwrite P1's sprite DLs.
RECOMP_PATCH void uvSprtDisplayList(uvSprite_t* sprite) {
    Gfx* dlist;
    f32 temp_fv0;
    f32 temp_fv1;
    Sprite* sp = &sprite->sprite;

    if (gSplitActive && gSplitRenderPlayer >= 0) {
        if (sSplitSprtFrame != gGfxFrameCount) {
            sSplitSprtFrame = gGfxFrameCount;
            sSplitSprtIdx = 0;
        }
        if (sSplitSprtIdx < SPLIT_SPRITE_SLOTS) {
            sp->rsp_dl = sSplitSprtDL[gGfxFbIndex][sSplitSprtIdx++];
        } else {
            sp->rsp_dl = sprite->dlist[gGfxFbIndex];
        }
    } else {
        sp->rsp_dl = sprite->dlist[gGfxFbIndex];
    }
    sp->rsp_dl_next = sp->rsp_dl;

    if (sprite->textureId != 0xFFFF) {
        temp_fv0 = (f32)sprite->width / gGfxUnkPtrs->textures[sprite->textureId]->width;
        temp_fv1 = (f32)sprite->height / gGfxUnkPtrs->textures[sprite->textureId]->height;
        spScale(sp, temp_fv0, temp_fv1);
    } else {
        spScale(sp, 1.0f, 1.0f);
    }
    sp->red = sprite->red;
    sp->green = sprite->green;
    sp->blue = sprite->blue;
    sp->alpha = sprite->alpha;
    spMove(sp, sprite->xpos, (s16)(SCREEN_HEIGHT - sprite->ypos));
    dlist = spDraw(sp);
    if (dlist != NULL) {
        gSPDisplayList(gGfxDisplayListHead++, dlist);
    }
    gGfxStateStackData = (gGfxStateStackData & ~GFX_STATE_TEXTURE_MASK) | 0xFFE;
    gGfxBoundTexture = 0xFFE;
}

// ---------------------------------------------------------------------------
//  2. Fix decomp off-by-one bug in uvEventRemoveCb when callback list is full
// ---------------------------------------------------------------------------
RECOMP_PATCH void uvEventRemoveCb(EventCallbackInfo arg0, ...) {
    SystemEventCallbackInfo* var_a3;
    UserEventCallbackInfo* var_a1;
    s32 i;
    s32 j;
    s32 temp_v0;
    __builtin_va_list args;

    __builtin_va_start(args, arg0);

    while (TRUE) {
        temp_v0 = __builtin_va_arg(args, s32);
        if (temp_v0 == 0x24) {
            break;
        }
        if (temp_v0 >= 0x24) {
            _uvDebugPrintf("removing callback to unknown event\n");
            return;
        }

        if (temp_v0 < 5) {
            var_a3 = &D_8025C3F0[temp_v0];
            for (i = 0; i < var_a3->count; i++) {
                if ((arg0.cb == var_a3->unk0[i].cb) && (arg0.arg == var_a3->unk0[i].arg)) {
                    for (j = i; j < var_a3->count - 1; j++) {
                        var_a3->unk0[j].cb = var_a3->unk0[j + 1].cb;
                        var_a3->unk0[j].arg = var_a3->unk0[j + 1].arg;
                    }
                    var_a3->count--;
                    var_a3->unk0[var_a3->count].cb = NULL;
                    var_a3->unk0[var_a3->count].arg = NULL;
                    i--;
                }
            }
        } else {
            var_a1 = &D_8025BF00[temp_v0];
            for (i = 0; i < var_a1->count; i++) {
                if ((arg0.cb == var_a1->unk0[i].cb) && (arg0.arg == var_a1->unk0[i].arg)) {
                    for (j = i; j < var_a1->count - 1; j++) {
                        var_a1->unk0[j].cb = var_a1->unk0[j + 1].cb;
                        var_a1->unk0[j].arg = var_a1->unk0[j + 1].arg;
                    }
                    var_a1->count--;
                    var_a1->unk0[var_a1->count].cb = NULL;
                    var_a1->unk0[var_a1->count].arg = NULL;
                    i--;
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------
//  3. Controller routing: pad 0 maps to active player during split-screen
// ---------------------------------------------------------------------------
static s32 splitPadIndex(s32 idx) {
    if (gSplitActive && idx == 0) {
        return pw64_active_player();
    }
    return idx;
}

RECOMP_PATCH f32 uvControllerGetStick(s32 contIdx, s32 axis) {
    return gControllerInfo[splitPadIndex(contIdx)].stickAxes[axis];
}

RECOMP_PATCH s32 uvControllerButtonCheck(s32 idx, s32 mask) {
    if (gControllerInfo[splitPadIndex(idx)].button & mask) {
        return 1;
    }
    return 0;
}

RECOMP_PATCH s32 uvControllerGetButton(s32 idx) {
    return gControllerInfo[splitPadIndex(idx)].button;
}

RECOMP_PATCH s32 uvControllerButtonPress(s32 idx, s32 button) {
    s32 p = splitPadIndex(idx);
    if ((gControllerInfo[p].button & button) && !(gControllerInfo[p].prevButton & button)) {
        return 1;
    }
    return 0;
}

RECOMP_PATCH s32 uvControllerButtonRelease(s32 idx, s32 button) {
    s32 p = splitPadIndex(idx);
    if (!(gControllerInfo[p].button & button) && (gControllerInfo[p].prevButton & button)) {
        return 1;
    }
    return 0;
}

// ---------------------------------------------------------------------------
//  4. func_802EDDEC: use unkC[].vehicleData instead of hardcoded D_80362748[]
// ---------------------------------------------------------------------------
RECOMP_PATCH void func_802EDDEC(Mtx4F* arg0) {
    Mtx4F* sp54;
    Vec3F* sp50;
    u16 sp4E;
    u16 i;
    Vec3F sp40;
    Unk80362690_Unk0* slot = &D_80362690->unkC[D_80362690->unk9C];

    switch (slot->veh) {
    case VEHICLE_HANG_GLIDER:
        D_803676F0 = (HangGliderData*)slot->vehicleData;
        sp54 = &D_803676F0->unk10;
        sp50 = &D_803676F0->unk308;
        sp4E = D_803676F0->objId;
        break;
    case VEHICLE_GYROCOPTER:
        D_803676F4 = (GyrocopterData*)slot->vehicleData;
        sp54 = &D_803676F4->unk10;
        sp50 = &D_803676F4->unk668;
        sp4E = D_803676F4->objId;
        for (i = 0; i < 4; i++) {
            sp40.x = D_803676F4->unk5EC[i].x;
            sp40.y = D_803676F4->unk5EC[i].y;
            sp40.z = 0.0f;
            uvMat4LocalToWorld(arg0, &D_803676F4->unk3B0[i].unk0, &sp40);
        }
        break;
    case VEHICLE_ROCKET_BELT:
        D_803676F8 = (RocketBeltData*)slot->vehicleData;
        sp54 = &D_803676F8->unk10;
        sp50 = &D_803676F8->unk374;
        sp4E = D_803676F8->objId;
        break;
    case VEHICLE_CANNONBALL:
        D_803676FC = (CannonballData*)slot->vehicleData;
        sp54 = &D_803676FC->unk14;
        sp50 = &D_803676FC->unk294;
        sp4E = D_803676FC->objId;
        break;
    case VEHICLE_SKY_DIVING:
        D_80367700 = (SkyDivingData*)slot->vehicleData;
        sp54 = &D_80367700->unk10;
        sp50 = &D_80367700->unk230;
        sp4E = D_80367700->objId;
        break;
    case VEHICLE_JUMBLE_HOPPER:
        D_80367708 = (JumbleHopperData*)slot->vehicleData;
        sp54 = &D_80367708->unk74;
        sp50 = &D_80367708->unk670;
        sp4E = D_80367708->objId;
        break;
    case VEHICLE_BIRDMAN:
        D_80367704 = (BirdmanData*)slot->vehicleData;
        sp54 = &D_80367704->unk10;
        sp50 = &D_80367704->unk400;
        sp4E = D_80367704->objId;
        break;
    default:
        return;
    }
    uvMat4Copy(sp54, arg0);
    sp50->x = arg0->m[3][0];
    sp50->y = arg0->m[3][1];
    sp50->z = arg0->m[3][2];
    uvDobjPosm(sp4E, 0, sp54);
    camera_802D4ECC(slot->unk70, arg0);
}

// ---------------------------------------------------------------------------
//  5. Viewport & Frustum helpers for Top/Bottom Split-Screen
// ---------------------------------------------------------------------------
static void applySplitViewport(Camera* cam, s32 player) {
    s16 y0 = (player == 0) ? SPLIT_P1_Y0 : SPLIT_P2_Y0;
    s16 y1 = (player == 0) ? SPLIT_P1_Y1 : SPLIT_P2_Y1;
    // RT64 only auto-widens full-screen 320x240 3D passes; for half-height
    // 320x119 passes stretched across a widescreen display, widen clipX by
    // pw64_widescreen_factor() so 3D proportions stay exact 1:1 on 4:3/16:10/16:9.
    f32 widen = pw64_widescreen_factor();
    f32 halfY = 0.4906542f * ((f32)SPLIT_HALF_H / (f32)SCREEN_WIDTH);
    f32 fovScale = 1.15f;

    cam->viewX0 = 0;
    cam->viewX1 = SCREEN_WIDTH;
    cam->viewY0 = y0;
    cam->viewY1 = y1;
    cam->aspect = ((f32)SCREEN_WIDTH / (f32)SPLIT_HALF_H) * widen;
    cam->clipX0 = -0.4906542f * widen * fovScale;
    cam->clipX1 =  0.4906542f * widen * fovScale;
    cam->clipY0 = -halfY * fovScale;
    cam->clipY1 =  halfY * fovScale;
    uvChan_80204D94(cam->unk22C, 0, SCREEN_WIDTH, y0, y1);
    cam->unk20 = 0.0f; // force camera_802D45C4 to rebuild frustum
    camera_802D45C4(cam, 1.0f);
}

static void restoreFullViewport(Camera* cam) {
    cam->viewX0 = SUBSCREEN_X0;
    cam->viewX1 = SUBSCREEN_X1;
    cam->viewY0 = SUBSCREEN_Y0;
    cam->viewY1 = SUBSCREEN_Y1;
    cam->aspect = (f32)(SUBSCREEN_X1 - SUBSCREEN_X0) / (f32)(SUBSCREEN_Y1 - SUBSCREEN_Y0);
    cam->clipX0 = -0.4906542f;
    cam->clipX1 = 0.4906542f;
    cam->clipY0 = -0.35f;
    cam->clipY1 = 0.35f;
    uvChan_80204D94(cam->unk22C, SUBSCREEN_X0, SUBSCREEN_X1, SUBSCREEN_Y0, SUBSCREEN_Y1);
    cam->unk20 = 0.0f;
    camera_802D45C4(cam, 1.0f);
}

// ---------------------------------------------------------------------------
//  6. gameUpdateStateTestSetup (2P Hang Glider Top/Bottom PoC + 1P original)
// ---------------------------------------------------------------------------
RECOMP_PATCH s32 gameUpdateStateTestSetup(Unk80362690* arg0) {
    Unk80362690_Unk0* temp_s0;
    f32 sp28;
    s32 wantSplit;

    temp_s0 = &arg0->unkC[arg0->unk9C];
    sp28 = 1.0f;
    gSplitActive = 0;
    gSplitRenderPlayer = -1;
    sPlayerDone[0] = 0;
    sPlayerDone[1] = 0;

    uvGfxClearScreen(0x00, 0x00, 0x00, 0xFF);
    uvGfxBegin();
    uvGfxEnd();
    uvGfxClearScreen(0x00, 0x00, 0x00, 0xFF);
    uvGfxBegin();
    uvGfxEnd();

    temp_s0->smokeId = -1;
    temp_s0->unk7B = 0;
    if (temp_s0->veh == VEHICLE_CANNONBALL) {
        D_803676FC = (CannonballData*)temp_s0->vehicleData;
        return cannonLoad802D77D8(arg0, D_803676FC);
    }
    if (arg0->unkA2 == 0) {
        envSoundInit();
        sndSetMusicState(MUS_STATE_STOP_SEQ);
    }
    hud_8031A2CC();
    hudText_8031D8E0(-1, 0.0f, 0.0f);
    hudWarningText(-1, 0.0f, 0.0f);
    hud_8031DAA8(0, 0.0f);
    proxAnimDispatchInit();
    taskInitTest(temp_s0->cls, temp_s0->veh, temp_s0->test, &arg0->map, &arg0->terraId, &arg0->envId);
    levelLoad(arg0->map, temp_s0->pilot, temp_s0->veh, TRUE);
    uvChanTerra(temp_s0->unk70->unk22C, arg0->terraId);
    uvEnvFunc(arg0->envId, 0, env_802E0CF0);
    arg0->unkA0 = 1;
    taskLoad();
    windObjLoad();

    wantSplit = pw64_split_enabled() && !arg0->unkA4 && (arg0->unkA2 == 0) && (temp_s0->veh == VEHICLE_HANG_GLIDER);

    if (wantSplit) {
        Mtx4F p2Start;
        s32 p;

        // Snapshot clean pre-vehicle globals into both player slots.
        pw64_players_sync();

        for (p = 0; p < 2; p++) {
            pw64_player_switch(p);
            temp_s0 = &arg0->unkC[0];
            if (p == 0) {
                temp_s0->vehicleData = D_80362748[0];
                temp_s0->unk70 = &D_80362E88[0];
                temp_s0->unk74 = &D_80364210[0];
            } else {
                temp_s0->vehicleData = sP2VehicleData;
                temp_s0->unk70 = &sP2Camera;
                temp_s0->unk74 = &sP2Results;
            }
            func_8034B5E0((u8)p, temp_s0->unk70);
            uvChanTerra((u8)p, arg0->terraId);
            uvChanEnv((u8)p, arg0->envId);

            D_803676F0 = (HangGliderData*)temp_s0->vehicleData;
            // Keep contIdx = 0 for both players so D_80362690->unkC[hg->contIdx] never overflows!
            // Pad routing maps contIdx 0 -> pw64_active_player() while gSplitActive == 1.
            hangGliderLoadLevel(0, temp_s0->pilot, D_803676F0, temp_s0->unk70);
            hangGliderEnterLeave(D_803676F0);
            applySplitViewport(temp_s0->unk70, p);

            if (p == 1) {
                uvMat4Copy(&p2Start, &D_803676F0->unk10);
                uvMat4LocalTranslate(&p2Start, 10.0f, 0.0f, 0.0f);
                func_802EDDEC(&p2Start);
            }

            func_802EDD9C(temp_s0, &D_803676F0->unk10);
            hudInit();
            camera_802D4DE8(temp_s0->unk70, 0);
            hudText_8031D8E0(TEXT_START, 1.5f, 8.0f);
            func_8032B508(temp_s0->unk74);
        }

        pw64_player_switch(0);
        gSplitActive = 1;
        sndSetMusic(BGM_HANG_GLIDER);
        arg0->unkA1 = 0;
        func_80313E0C(0.0f);
        fdrSetBlen(0.5f);
        fdr_802E68B0(1);
        sndSetMusicState(MUS_STATE_PLAY_SEQ);
        func_8033FCD0(VEHICLE_HANG_GLIDER);
        uvEventPost(0xB, 0);
        return GAME_STATE_TEST_UPDATE;
    }

    // ---- Original single-player path ----
    if (arg0->unkA2 == 0) {
        func_8034B5E0(temp_s0->unk70->unk22C, temp_s0->unk70);
    } else {
        D_8034F160 = -1;
    }
    switch (temp_s0->veh) {
    case VEHICLE_HANG_GLIDER:
        D_803676F0 = (HangGliderData*)temp_s0->vehicleData;
        hangGliderLoadLevel(arg0->unk9C, temp_s0->pilot, D_803676F0, temp_s0->unk70);
        hangGliderEnterLeave(D_803676F0);
        func_802EDD9C(temp_s0, &D_803676F0->unk10);
        if ((arg0->state != GAME_STATE_DEMO_PILOT) && (arg0->unkA2 == 0)) {
            sndSetMusic(BGM_HANG_GLIDER);
        }
        sp28 = 0.5f;
        break;
    case VEHICLE_GYROCOPTER:
        D_803676F4 = (GyrocopterData*)temp_s0->vehicleData;
        gyrocopterLoadLevel(arg0->unk9C, temp_s0->pilot, D_803676F4, temp_s0->unk70);
        gyrocopterEnterLeave(D_803676F4);
        func_802EDD9C(temp_s0, &D_803676F4->unk10);
        if ((arg0->state != GAME_STATE_DEMO_PILOT) && (arg0->unkA2 == 0)) {
            sndSetMusic(BGM_GYROCOPTER);
        }
        break;
    case VEHICLE_ROCKET_BELT:
        D_803676F8 = (RocketBeltData*)temp_s0->vehicleData;
        rocketBeltLoadLevel(arg0->unk9C, temp_s0->pilot, D_803676F8, temp_s0->unk70);
        rocketBeltEnterLeave(D_803676F8);
        func_802EDD9C(temp_s0, &D_803676F8->unk10);
        if ((arg0->state != GAME_STATE_DEMO_PILOT) && (arg0->unkA2 == 0)) {
            sndSetMusic(BGM_ROCKET_BELT);
        }
        sp28 = 0.5f;
        break;
    case VEHICLE_SKY_DIVING:
        D_80367700 = (SkyDivingData*)temp_s0->vehicleData;
        skydivingLoadLevel(arg0->unk9C, temp_s0->pilot, D_80367700, temp_s0->unk70);
        skydivingEnterLeave(D_80367700);
        func_802EDD9C(temp_s0, &D_80367700->unk10);
        if ((arg0->state != GAME_STATE_DEMO_PILOT) && (arg0->unkA2 == 0)) {
            sndSetMusic(BGM_SKYDIVING);
        }
        sp28 = 0.5f;
        break;
    case VEHICLE_JUMBLE_HOPPER:
        D_80367708 = (JumbleHopperData*)temp_s0->vehicleData;
        jumbleHopperLoadLevel(arg0->unk9C, temp_s0->pilot, D_80367708, temp_s0->unk70);
        jumbleHopperEnterLeave(D_80367708);
        func_802EDD9C(temp_s0, &D_80367708->unk74);
        if ((arg0->state != GAME_STATE_DEMO_PILOT) && (arg0->unkA2 == 0)) {
            sndSetMusic(BGM_JUMBLE_HOPPER);
        }
        sp28 = 0.5f;
        break;
    case VEHICLE_BIRDMAN:
        D_80367704 = (BirdmanData*)temp_s0->vehicleData;
        birdLoadLevel(arg0->unk9C, temp_s0->pilot, D_80367704, temp_s0->unk70);
        birdEnterLeave(D_80367704);
        func_802EDD9C(temp_s0, &D_80367704->unk10);
        if ((arg0->state != GAME_STATE_DEMO_PILOT) && (arg0->unkA2 == 0)) {
            sndSetMusic(BGM_BIRDMAN);
        }
        break;
    }
    hudInit();
    camera_802D4DE8(temp_s0->unk70, 0);
    if (arg0->unkA2 == 0) {
        hudText_8031D8E0(TEXT_START, 1.5f, 8.0f);
    }
    arg0->unkA1 = 0;
    func_8032B508(temp_s0->unk74);
    func_80313E0C(0.0f);
    fdrSetBlen(sp28);
    fdr_802E68B0(1);
    if (arg0->unkA2 == 0) {
        sndSetMusicState(MUS_STATE_PLAY_SEQ);
        func_8033FCD0(temp_s0->veh);
    }
    uvEventPost(0xB, 0);
    return GAME_STATE_TEST_UPDATE;
}

// ---------------------------------------------------------------------------
//  7. func_802ECE94 (Teardown both players cleanly when gSplitActive == 1)
// ---------------------------------------------------------------------------
RECOMP_PATCH void func_802ECE94(Unk80362690* arg0) {
    Unk80362690_Unk0* temp_s0;

    if (gSplitActive) {
        pw64_player_switch(1);
        temp_s0 = &arg0->unkC[0];
        if (temp_s0->vehicleData != NULL) {
            hangGliderEnterLeave(temp_s0->vehicleData);
            func_802EF328(temp_s0->vehicleData);
            hud_8031DAA8(0, 0.0f);
            hudGetState()->renderFlags = 0;
            temp_s0->unk7C = 0;
            temp_s0->unk80 = 0.0f;
        }
        uvChan_80204A8C(1, 0); // disable channel 1 outside split-screen

        pw64_player_switch(0);
        restoreFullViewport(arg0->unkC[0].unk70);
        gSplitActive = 0;
        gSplitRenderPlayer = -1;
    }

    temp_s0 = &arg0->unkC[arg0->unk9C];
    uvEventPost(0xD, 0);
    if (arg0->unkA2 == 0) {
        func_8033FCD0(0xFF);
    }
    if (temp_s0->vehicleData != NULL) {
        if (!arg0->unkA4 && (arg0->unkA2 == 0)) {
            saveFileWrite(temp_s0->unk8A);
        }
        switch (temp_s0->veh) {
        case VEHICLE_HANG_GLIDER:
            hangGliderEnterLeave(temp_s0->vehicleData);
            func_802EF328(temp_s0->vehicleData);
            break;
        case VEHICLE_GYROCOPTER:
            gyrocopterEnterLeave(temp_s0->vehicleData);
            func_802F5F80(temp_s0->vehicleData);
            break;
        case VEHICLE_ROCKET_BELT:
            rocketBeltEnterLeave(temp_s0->vehicleData);
            func_80325100(temp_s0->vehicleData);
            break;
        case VEHICLE_CANNONBALL:
            cannonLevelEnterLeave(temp_s0->vehicleData);
            cannonEndTarget(temp_s0->vehicleData);
            break;
        case VEHICLE_SKY_DIVING:
            skydivingEnterLeave(temp_s0->vehicleData);
            func_8032FE4C(temp_s0->vehicleData);
            break;
        case VEHICLE_JUMBLE_HOPPER:
            jumbleHopperEnterLeave(temp_s0->vehicleData);
            func_802FA290(temp_s0->vehicleData);
            break;
        case VEHICLE_BIRDMAN:
            birdEnterLeave(temp_s0->vehicleData);
            bird_802CC51C(temp_s0->vehicleData);
            break;
        }
        taskDeinitLevel();
        windObjDeinit();
        level_8030BA60();
        if (arg0->unkA2 == 0) {
            sndSetMusicState(MUS_STATE_STOP_SEQ);
        }
        hud_8031DAA8(0, 0.0f);
        hudGetState()->renderFlags = 0;
        temp_s0->unk7C = 0;
        temp_s0->unk80 = 0.0f;
    }
}

// ---------------------------------------------------------------------------
//  8. gameUpdateStateTestUpdate (2P Hang Glider loop + 1P original)
// ---------------------------------------------------------------------------
static void splitRenderDivider(void) {
    gEXSetScissorWideFrame(gGfxDisplayListHead++);
    gDPPipeSync(gGfxDisplayListHead++);
    gDPSetCycleType(gGfxDisplayListHead++, G_CYC_FILL);
    gDPSetFillColor(gGfxDisplayListHead++, GPACK_RGBA5551(0, 0, 0, 1) << 16 | GPACK_RGBA5551(0, 0, 0, 1));
    gEXFillRectangle(gGfxDisplayListHead++, G_EX_ORIGIN_LEFT, G_EX_ORIGIN_RIGHT, 0, 119, 0, 121);
    gDPPipeSync(gGfxDisplayListHead++);
    gDPSetCycleType(gGfxDisplayListHead++, G_CYC_2CYCLE);
}

static s32 splitHangGliderUpdate(Unk80362690* arg0) {
    Unk80362690_Unk0* sp6C;
    u8 sp6B;
    f32 sp64;
    f32 sp60;
    f32 sp5C;
    s32 gameState = GAME_STATE_TEST_UPDATE;
    s32 p;
    Gfx* savedHead;
    Gfx* subDL;

    pw64_player_switch(0);
    demoLogInput();
    uvEventPost(0xE, 0);

    // Shared world tick (once per frame)
    proxAnimUpdate();
    level_8030BD20();
    env_802E15F0();
    func_802F89A0(D_80362E88);
    windObjFrameUpdate();

    // Per-player Hang Glider physics, status & shadow
    for (p = 0; p < 2; p++) {
        pw64_player_switch(p);
        sp6C = &arg0->unkC[0];
        D_803676F0 = (HangGliderData*)sp6C->vehicleData;

        if (!sPlayerDone[p]) {
            hangGliderMovementFrame(D_803676F0, arg0->state);
            switch (D_803676F0->unk8C) {
            case 0: sp6B = 1; break;
            case 1: sp6B = 2; break;
            case 2: sp6B = 3; break;
            case 3: sp6B = 4; break;
            case 4: sp6B = 5; break;
            default: sp6B = 1; break;
            }
            func_802EDAF0(sp6C, &D_803676F0->unk10, D_803676F0->unk10.m[3][2], D_803676F0->unk1B0, sp6C->unk24, 1.0f,
                          D_803676F0->unk8, D_803676F0->unk4, D_803676F0->unk8D, D_803676F0->unkE8, sp6B);

            if (sp6C->unkA == 5) {
                sPlayerDone[p] = 1;
            }
            switch (sp6C->unk7C) {
            case 1:
                if ((D_8034F850 - sp6C->unk80) >= 1.0f) {
                    hud_8031DAA8(1, 2.5f);
                    sp6C->unk7C = 2;
                }
                break;
            case 2:
                if ((D_8034F850 - sp6C->unk80) >= 3.5f) {
                    sp6C->unk7C = 3;
                }
                break;
            case 3:
                if ((D_8034F850 - sp6C->unk80) >= 4.0f) {
                    hud_8031DAA8(2, 0.5f);
                    sp6C->unk7C = 4;
                }
                break;
            case 4:
                if ((D_8034F850 - sp6C->unk80) >= 4.5f) {
                    sPlayerDone[p] = 1;
                }
                break;
            case 5:
                sPlayerDone[p] = 1;
                break;
            }
        }
        func_8033F6F8(&sp6C->unk2C, &sp6C->unk2C);
    }

    pw64_player_switch(0);
    uvEventPost(0x16, 0);
    if (taskFrameUpdate(&arg0->unkC[0].unk2C, arg0->unkC[0].unk20) == 1) {
        sPlayerDone[0] = 1;
    }
    if (sPlayerDone[0] && sPlayerDone[1]) {
        gameState = GAME_STATE_RESULTS;
    }

    // Render both views into our large extended-RDRAM sub-display-list
    uvGfxBegin();
    subDL = sSplitDL[gGfxFbIndex];
    gSPDisplayList(gGfxDisplayListHead++, subDL);
    savedHead = gGfxDisplayListHead;
    gGfxDisplayListHead = subDL;

    for (p = 0; p < 2; p++) {
        pw64_player_switch(p);
        gSplitRenderPlayer = p;
        func_8034B624(arg0->unkC[0].unk70);
    }
    gSplitRenderPlayer = -1;
    splitRenderDivider();

    gSPEndDisplayList(gGfxDisplayListHead++);
    gGfxDisplayListHead = savedHead;
    uvGfxEnd();

    pw64_player_switch(0);
    func_80313D74();

    // Pause menu (controlled by P1 START)
    sp6C = &arg0->unkC[0];
    if ((demoButtonPress(0, START_BUTTON) != 0) && (demoButtonCheck(0, A_BUTTON) == 0)) {
        if ((sp6C->unkA != 3) && (sp6C->unkA != 4)) {
            gSplitRenderPlayer = -1;
            restoreFullViewport(sp6C->unk70);
            uvEventPost(0x12, 0);
            sp5C = D_8034F850;
            sndSetMusicState(MUS_STATE_PAUSE_MENU);

            switch (func_8032CF28(arg0)) {
            case 0:
                applySplitViewport(sp6C->unk70, 0);
                break;
            case 1:
                uvEventPost(0x17, 0);
                func_8032CC44(arg0);
                uvEventPost(0x18, 0);
                applySplitViewport(sp6C->unk70, 0);
                break;
            case 3:
                func_8032D51C(0);
                func_802ECE94(arg0);
                if (sp6C->unk7B == 0) {
                    D_8037DC84 = 1;
                }
                gameState = (sp6C->unk7B != 0) ? GAME_STATE_VEHICLE_CLASS_SELECT : GAME_STATE_TEST_DETAILS;
                sp6C->unk7B = 0;
                break;
            case 2:
                // Retry: clean full restart of both players
                func_8032D51C(0);
                func_802ECE94(arg0);
                gameState = GAME_STATE_TEST_SETUP;
                break;
            }
            sndSetMusicState(MUS_STATE_PAUSE_EXIT);
            D_8034F850 = sp5C;
            uvEventPost(0x13, 0);
        }
    }

    taskGet_80345CC0(&sp64, &sp60);
    if ((sp64 > 0.0f) && (sp64 < D_8034F850) && (arg0->unkA0 != 0)) {
        if ((sp6C->unkA != 3) && (sp6C->unkA != 4)) {
            hudText_8031D8E0(TEXT_LAND_MOW, 1.5f, 8.0f);
            sndPlaySfx(SFX_UI_HUD_CHIME);
            taskDeinit();
            arg0->unkA0 = 0;
        }
    }
    if ((sp60 > 0.0f) && (sp60 < D_8034F850)) {
        gameState = GAME_STATE_RESULTS;
        arg0->unkA1 = 1;
    }

    if (gameState == GAME_STATE_RESULTS) {
        // Restore P1 full-screen viewport for the Results tally screen
        pw64_player_switch(0);
        uvChan_80204A8C(1, 0);
        restoreFullViewport(arg0->unkC[0].unk70);
    }
    return gameState;
}

RECOMP_PATCH s32 gameUpdateStateTestUpdate(Unk80362690* arg0) {
    Unk80362690_Unk0* sp6C;
    u8 sp6B;
    f32 sp64;
    f32 sp60;
    f32 sp5C;
    s32 gameState;
    s32 sp50;
    s32 sp4C;
    f32 sp48;
    f32 sp44;
    GyrocopterData* sp40;

    if (gSplitActive) {
        return splitHangGliderUpdate(arg0);
    }

    // ---- Original single-player path ----
    sp6C = &arg0->unkC[arg0->unk9C];
    gameState = GAME_STATE_TEST_UPDATE;
    if ((D_8036770C == 0) && arg0->unkA4 && (D_8036770C == 0)) {
        demoSetRecMode(2);
        D_8036770C = 1;
    }
    demoLogInput();
    uvEventPost(0xE, 0);
    if (arg0->unkA4 && ((demoGetRecMode() == 0) || ((sp50 = uvControllerButtonPress(arg0->unk9C, A_BUTTON | B_BUTTON | START_BUTTON)) != 0))) {
        sndPlaySfx(SFX_UI_CANCEL);
        func_802EBBC8(arg0);
        func_8032D51C(0);
        if (D_8034F164 != 0) {
            return 2;
        }
        if (sp50 != 0) {
            func_80344258(0);
        }
        return 0;
    }
    if (sp6C->veh == VEHICLE_CANNONBALL) {
        return cannonFrame802D7B7C(arg0);
    }
    proxAnimUpdate();
    level_8030BD20();
    env_802E15F0();
    func_802F89A0(D_80362E88);
    windObjFrameUpdate();

    switch (sp6C->veh) {
    case VEHICLE_HANG_GLIDER:
        D_803676F0 = (HangGliderData*)sp6C->vehicleData;
        hangGliderMovementFrame(D_803676F0, arg0->state);
        switch (D_803676F0->unk8C) {
        case 0: sp6B = 1; break;
        case 1: sp6B = 2; break;
        case 2: sp6B = 3; break;
        case 3: sp6B = 4; break;
        case 4: sp6B = 5; break;
        }
        func_802EDAF0(sp6C, &D_803676F0->unk10, D_803676F0->unk10.m[3][2], D_803676F0->unk1B0, sp6C->unk24, 1.0f, D_803676F0->unk8, D_803676F0->unk4,
                      D_803676F0->unk8D, D_803676F0->unkE8, sp6B);
        break;
    case VEHICLE_GYROCOPTER:
        D_803676F4 = (GyrocopterData*)sp6C->vehicleData;
        gyrocopterMovementFrame(D_803676F4, arg0->state);
        switch (D_803676F4->unkC0) {
        case 0: sp6B = 1; break;
        case 1: sp6B = 2; break;
        case 2: sp6B = 3; break;
        case 3: sp6B = 4; break;
        case 4: sp6B = (D_803676F4->unk5F == 0) ? 2 : 5; break;
        }
        func_802EDAF0(sp6C, &D_803676F4->unk10, D_803676F4->unk10.m[3][2], D_803676F4->unk1A8, D_803676F4->unk54, D_803676F4->fuel, D_803676F4->elapsedTime,
                      D_803676F4->unk4, D_803676F4->unkC1, D_803676F4->unkD0, sp6B);
        if (sp6B == 5) {
            sp6C->unkA = 5;
        }
        break;
    case VEHICLE_ROCKET_BELT:
        D_803676F8 = sp6C->vehicleData;
        rocketBeltMovementFrame(D_803676F8, arg0->state);
        switch (D_803676F8->unk90) {
        case 0: sp6B = 1; break;
        case 1: sp6B = 1; break;
        case 2: sp6B = 3; break;
        case 3: sp6B = 4; break;
        case 4: sp6B = 5; break;
        }
        func_802EDAF0(sp6C, &D_803676F8->unk10, D_803676F8->unk10.m[3][2], D_803676F8->unk1F4, D_803676F8->unk114, D_803676F8->unkF8, D_803676F8->unk8,
                      D_803676F8->unk4, D_803676F8->unk91, D_803676F8->unkE8, sp6B);
        break;
    case VEHICLE_SKY_DIVING:
        D_80367700 = (SkyDivingData*)sp6C->vehicleData;
        skydivingMovementFrame(D_80367700, arg0->state);
        switch (D_80367700->unk70) {
        case 0: sp6B = 1; break;
        case 1: sp6B = 1; break;
        case 4: sp6B = 1; break;
        case 5: sp6B = 1; break;
        case 2: sp6B = 5; break;
        case 3: sp6B = 4; break;
        }
        func_802EDAF0(sp6C, &D_80367700->unk10, D_80367700->unk10.m[3][2], D_80367700->unk16C, D_80367700->unk2C4, 1.0f, D_80367700->unk8, D_80367700->unk4, 0,
                      D_80367700->unkB8, sp6B);
        break;
    case VEHICLE_JUMBLE_HOPPER:
        D_80367708 = (JumbleHopperData*)sp6C->vehicleData;
        jumbleHopperMovementFrame(D_80367708, arg0->state);
        sp6B = (D_80367708->unk4C == 0xA) ? 5 : 1;
        func_802EDAF0(sp6C, &D_80367708->unk74, D_80367708->unk74.m[3][2], D_80367708->unk180, 0.0f, 1.0f, D_80367708->unk8, D_80367708->unk4, 0,
                      D_80367708->unk4F, sp6B);
        break;
    case VEHICLE_BIRDMAN:
        D_80367704 = (BirdmanData*)sp6C->vehicleData;
        birdMovementFrame(D_80367704, arg0->state);
        switch (D_80367704->unk104) {
        case 0: sp6B = 1; break;
        case 3: sp6B = 5; break;
        case 1: sp6B = 3; break;
        case 2: sp6B = 4; break;
        }
        func_802EDAF0(sp6C, &D_80367704->unk10, D_80367704->unk10.m[3][2], D_80367704->unk224, 0.0f, 1.0f, D_80367704->unk8, D_80367704->unk4, 0,
                      D_80367704->unk15C, sp6B);
        break;
    }
    if (sp6C->unkA == 5) {
        gameState = GAME_STATE_RESULTS;
    }

    switch (sp6C->unk7C) {
    case 1:
        if ((D_8034F850 - sp6C->unk80) >= 1.0f) {
            hud_8031DAA8(1, 2.5f);
            sp6C->unk7C = 2;
        }
        break;
    case 2:
        if ((D_8034F850 - sp6C->unk80) >= 3.5f) {
            sp6C->unk7C = 3;
        }
        break;
    case 3:
        if ((D_8034F850 - sp6C->unk80) >= 4.0f) {
            hud_8031DAA8(2, 0.5f);
            sp6C->unk7C = 4;
        }
        break;
    case 4:
        if ((D_8034F850 - sp6C->unk80) >= 4.5f) {
            gameState = GAME_STATE_RESULTS;
        }
        break;
    case 5:
        gameState = GAME_STATE_RESULTS;
        break;
    }
    uvEventPost(0x16, 0);
    if (taskFrameUpdate(&sp6C->unk2C, sp6C->unk20) == 1) {
        gameState = GAME_STATE_RESULTS;
    }
    func_8033F6F8(&sp6C->unk2C, &sp6C->unk2C);
    uvGfxBegin();
    func_8034B624(sp6C->unk70);
    uvGfxEnd();
    func_80313D74();
    // pause menu
    if ((demoButtonPress(arg0->unk9C, START_BUTTON) != 0) && (demoButtonCheck(arg0->unk9C, A_BUTTON) == 0)) {
        if ((sp6C->unkA != 3) && (sp6C->unkA != 4)) {
            sp40 = (GyrocopterData*)sp6C->vehicleData;
            if (sp6C->veh == VEHICLE_GYROCOPTER) {
                sp4C = sp40->usingFuel;
                sp48 = sp40->unkE8;
                sp44 = sp40->unkF0;
                sp40->usingFuel = FALSE;
                sp40->unkE8 = 0.0f;
                sp40->unkF0 = 0.0f;
                func_802F50CC(sp40);
            }
            uvEventPost(0x12, 0);
            sp5C = D_8034F850;
            sndSetMusicState(MUS_STATE_PAUSE_MENU);

            switch (func_8032CF28(arg0)) {
            case 0:
                break;
            case 1:
                uvEventPost(0x17, 0);
                func_8032CC44(arg0);
                uvEventPost(0x18, 0);
                break;
            case 3:
                func_8032D51C(0);
                func_802ECE94(arg0);
                if (sp6C->unk7B == 0) {
                    D_8037DC84 = 1;
                }
                if (sp6C->unk7B != 0) {
                    gameState = GAME_STATE_VEHICLE_CLASS_SELECT;
                } else {
                    gameState = GAME_STATE_TEST_DETAILS;
                }
                sp6C->unk7B = 0;
                break;
            case 2:
                func_8032D51C(0);
                func_8033E3A8(1);
                if (sp6C->veh == VEHICLE_HANG_GLIDER) {
                    func_802F03C4(sp6C->vehicleData);
                }
                break;
            }
            sndSetMusicState(MUS_STATE_PAUSE_EXIT);
            D_8034F850 = sp5C;
            uvEventPost(0x13, 0);
            if (sp6C->veh == VEHICLE_GYROCOPTER) {
                sp40->usingFuel = sp4C;
                sp40->unkE8 = sp48;
                sp40->unkF0 = sp44;
                func_802F50CC(sp40);
            }
        }
    }
    taskGet_80345CC0(&sp64, &sp60);
    if ((sp64 > 0.0f) && (sp64 < D_8034F850) && (arg0->unkA0 != 0)) {
        if ((sp6C->unkA != 3) && (sp6C->unkA != 4)) {
            hudText_8031D8E0(TEXT_LAND_MOW, 1.5f, 8.0f);
            sndPlaySfx(SFX_UI_HUD_CHIME);
            taskDeinit();
            arg0->unkA0 = 0;
        }
    }
    if ((sp60 > 0.0f) && (sp60 < D_8034F850)) {
        gameState = GAME_STATE_RESULTS;
        arg0->unkA1 = 1;
    }
    return gameState;
}
