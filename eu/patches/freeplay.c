// Free play (see freeplay.h). Single player, every vehicle but the cannonball.

#include "freeplay.h"
#include "splitscreen.h"

#include <uv_chan.h>
#include <uv_clocks.h>
#include <uv_controller.h>
#include <uv_font.h>
#include <uv_geometry.h>
#include <uv_graphics.h>
#include <uv_math.h>

#include "app/birdman.h"
#include "app/bonus.h"
#include "app/camera.h"
#include "app/demo.h"
#include "app/environment.h"
#include "app/gyrocopter.h"
#include "app/hang_glider.h"
#include "app/hud.h"
#include "app/jumble_hopper.h"
#include "app/level.h"
#include "app/menu.h"
#include "app/menu_utils.h"
#include "app/proxanim.h"
#include "app/rocket_belt.h"
#include "app/skydiving.h"
#include "app/snd.h"
#include "app/task.h"
#include "app/wind_objects.h"
#include "app/code_51E30.h"
#include "app/code_61A60.h"
#include "app/code_66160.h"
#include "app/code_7FE00.h"
#include "app/code_B2900.h"
#include "app/code_D2B10.h"

extern Unk80362690* D_80362690;
extern Camera D_80362E88[1];
extern HangGliderData* D_803676F0;
extern GyrocopterData* D_803676F4;
extern RocketBeltData* D_803676F8;
extern SkyDivingData* D_80367700;
extern BirdmanData* D_80367704;
extern JumbleHopperData* D_80367708;
extern f32 D_8034F850;
extern f32 D_8034F854;
extern ControllerInfo gControllerInfo[UV_MAX_CONTROLLERS];

// Title screen state (splitscreen.c), only the camera spline time is used here.
extern void* D_80378CE0;
extern void func_80343B5C(void);

void func_802EBBB8(void);
s32 func_8032CC44(Unk80362690* arg0);
void func_8032D51C(s32 arg0);
void func_80344258(u8 arg0);
void func_802EEB00(HangGliderData* arg0, u8 arg1);
void func_802F041C(HangGliderData* arg0);
void func_802F50CC(GyrocopterData* arg0);
void func_802F56B4(GyrocopterData* arg0, u8 arg1);
void func_802F764C(GyrocopterData* arg0);
void func_80325E1C(RocketBeltData* arg0);
void func_803273C8(RocketBeltData* arg0, u8 arg1);

#define FREE_END_SECONDS 3.5f
#define FREE_END_SKIP_AFTER 1.0f
// A hit that costs points in a flight test: restart after this time, so the
// bounce is still seen.
#define FREE_HIT_SECONDS 1.5f
// Contacts right after the start do not count.
#define FREE_HIT_GRACE 2.0f
// The rocket belt also "costs points" for putting the feet down outside the
// landing pad. Below this speed it is no crash.
#define FREE_BELT_HIT_SPEED 5.0f

#define FREE_ISLANDS 4
#define FREE_VEHICLES 6
#define FREE_PILOTS 6
#define FREE_ROWS 4

s32 gFreePlayActive = 0;
static s32 sReopen = 0;

static s32 sSelIsland = 0;
static s32 sSelVehicle = 0;
static s32 sSelPilot = 0;
static s32 sSelRow = 0;
static s32 sSelCrashContinue = 0; // 0: a hit restarts the flight

// After a landing, a crash or a dive into the water: seconds since the end of
// the flight, negative while flying.
static f32 sEndTime = -1.0f;
static u8 sEndLanded = 0;
// Seconds since a hit that restarts the flight, negative without one.
static f32 sHitTime = -1.0f;

static const u16 sIslandMaps[FREE_ISLANDS] = {
    MAP_HOLIDAY_ISLAND, MAP_CRESCENT_ISLAND, MAP_LITTLE_STATES, MAP_EVER_FROST_ISLAND,
};
static const u8 sVehicles[FREE_VEHICLES] = {
    VEHICLE_HANG_GLIDER, VEHICLE_ROCKET_BELT, VEHICLE_GYROCOPTER,
    VEHICLE_SKY_DIVING,  VEHICLE_JUMBLE_HOPPER, VEHICLE_BIRDMAN,
};
// Whose flight test gives the start; another vehicle where the chosen one has
// no test on the island.
static u8 sTaskVehicle = VEHICLE_HANG_GLIDER;
static const u16 sPilots[FREE_PILOTS] = { PILOT_LARK, PILOT_KIWI, PILOT_GOOSE, PILOT_IBIS, PILOT_HAWK, PILOT_ROBIN };

static const char* freeText(const char* en, const char* de, const char* fr) {
    switch (splitUiLanguage()) {
    case UI_LANG_DE: return de;
    case UI_LANG_FR: return fr;
    default:         return en;
    }
}

static const char* freeIslandName(s32 island) {
    switch (island) {
    case 0:  return "Holiday Island";
    case 1:  return "Crescent Island";
    case 2:  return "Little States";
    default: return "Ever Frost Island";
    }
}

static const char* freeVehicleName(u8 veh) {
    switch (veh) {
    case VEHICLE_HANG_GLIDER: return "Hang Glider";
    case VEHICLE_ROCKET_BELT: return "Rocket Belt";
    case VEHICLE_SKY_DIVING:  return "Sky Diving";
    case VEHICLE_JUMBLE_HOPPER: return "Jumble Hopper";
    case VEHICLE_BIRDMAN:     return "Birdman";
    default:                  return "Gyrocopter";
    }
}

s32 freeplayOnTitleLoad(void) {
    s32 wasActive = gFreePlayActive;

    gFreePlayActive = 0;
    sEndTime = -1.0f;
    sHitTime = -1.0f;
    return wasActive;
}

s32 freeplayTakeReopen(void) {
    s32 reopen = sReopen;

    sReopen = 0;
    return reopen;
}

// The calmest flight test that takes place on this island with this vehicle and
// has a start pad: lowest class first.
static s32 freeFindTask(u16 map, u8 veh, u8* outCls, u8* outTest) {
    s32 cls;
    s32 test;

    for (cls = 0; cls < CLASS_COUNT; cls++) {
        for (test = 0; test < 4; test++) {
            u16 taskMap = 0;
            u16 terraId = 0;
            u16 envId = 0;
            TaskTPAD* tpad;

            if (taskInitTest(cls, veh, test, &taskMap, &terraId, &envId) == 0) {
                continue;
            }
            if (taskMap == map && taskGetTPAD(&tpad) > 0) {
                *outCls = (u8)cls;
                *outTest = (u8)test;
                return TRUE;
            }
        }
    }
    return FALSE;
}

static s32 freeStartFlight(void) {
    Unk80362690_Unk0* slot = &D_80362690->unkC[0];
    u8 veh = sVehicles[sSelVehicle];
    u8 cls;
    u8 test;

    D_80362690->unk9C = 0;
    sTaskVehicle = veh;
    if (!freeFindTask(sIslandMaps[sSelIsland], veh, &cls, &test)) {
        // No sky diving on Little States, no jumble hopper on Ever-Frost.
        if (veh == VEHICLE_SKY_DIVING) {
            sTaskVehicle = VEHICLE_HANG_GLIDER;
        } else if (veh == VEHICLE_JUMBLE_HOPPER) {
            sTaskVehicle = VEHICLE_ROCKET_BELT; // starts standing on the ground
        } else {
            return FALSE;
        }
        if (!freeFindTask(sIslandMaps[sSelIsland], sTaskVehicle, &cls, &test)) {
            return FALSE;
        }
    }
    D_80362690->unkA2 = 0;
    D_80362690->unkA4 = FALSE;
    slot->pilot = sPilots[sSelPilot];
    slot->veh = veh;
    slot->cls = cls;
    slot->test = test;
    gFreePlayActive = 1;
    // The title level is gone after this flight: have it loaded again.
    func_802EBBB8();
    return TRUE;
}

static void freeBeginBoxes(void) {
    func_80314154();
    uvGfxSetFlags(GFX_STATE_XLU);
    uvGfxClearFlags(GFX_STATE_AA | GFX_STATE_ZBUFFER);
    uvGfxBindTexture(GFX_STATE_TEXTURE_NONE);
}

// Rows of the selection screen, from the top.
#define FREE_ROW_Y(row) (160 - (row) * 40)
#define FREE_ROW_HEIGHT 37

static void freeDrawSelectScreen(s32 failed) {
    Camera* camera = D_80362690->unkC[D_80362690->unk9C].unk70;
    const char* values[FREE_ROWS];
    const char* labels[FREE_ROWS];
    s32 row;

    labels[0] = freeText("Island", "Insel", "Ile");
    labels[1] = freeText("Vehicle", "Fahrzeug", "Engin");
    labels[2] = freeText("Pilot", "Pilot", "Pilote");
    labels[3] = freeText("On crash", "Bei Absturz", "En cas de choc");
    values[0] = freeIslandName(sSelIsland);
    values[1] = freeVehicleName(sVehicles[sSelVehicle]);
    values[2] = splitPilotName(sPilots[sSelPilot]);
    values[3] = sSelCrashContinue ? freeText("Fly on", "Weiterfliegen", "Continuer")
                                  : freeText("Restart", "Neustart", "Recommencer");

    uvGfxBegin();
    uvChan_80204FC4(camera->unk22C);
    splitSetHudScissor(-1);

    freeBeginBoxes();
    splitDrawBoxFill(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0x00, 0x06, 0x12, 0x9C);
    splitDrawBoxFill(18, 201, 302, 228, 0x0C, 0x16, 0x2E, 0xE2);
    splitDrawBoxBorder(18, 201, 302, 228, 2, 0x00, 0xFF, 0xFF, 0xFF);
    for (row = 0; row < FREE_ROWS; row++) {
        s32 y0 = FREE_ROW_Y(row);
        s32 y1 = y0 + FREE_ROW_HEIGHT;

        if (row == sSelRow) {
            splitDrawBoxFill(30, y0, 290, y1, 0x24, 0x34, 0x5C, 0xEC);
            splitDrawBoxBorder(30, y0, 290, y1, 2, 0xFF, 0xE6, 0x40, 0xFF);
        } else {
            splitDrawBoxFill(30, y0, 290, y1, 0x0C, 0x12, 0x24, 0xDC);
            splitDrawBoxBorder(30, y0, 290, y1, 1, 0x48, 0x70, 0xA8, 0xFF);
        }
    }
    splitDrawBoxFill(18, 12, 302, 36, 0x08, 0x0C, 0x18, 0xD8);
    func_803141E4();

    splitPrintBoldCentered(160, 205, freeText("FREE PLAY", "FREIES SPIEL", "VOL LIBRE"), 0x00, 0xFF, 0xFF, 0xFF);
    for (row = 0; row < FREE_ROWS; row++) {
        s32 y0 = FREE_ROW_Y(row);

        splitPrintBoldCentered(160, y0 + 19, labels[row], 0x98, 0xB0, 0xCC, 0xFF);
        splitPrintBoldCentered(160, y0 + 2, values[row], 0xFF, (row == sSelRow) ? 0xE6 : 0xFF,
                               (row == sSelRow) ? 0x50 : 0xFF, 0xFF);
    }
    if (failed) {
        splitPrintBoldCentered(160, 15, freeText("Not available", "Nicht verfuegbar", "Indisponible"), 0xFF, 0x55,
                               0x55, 0xFF);
    } else {
        splitPrintBoldCentered(160, 15, freeText("A Start   B Back", "A Start   B Titel", "A Depart   B Retour"),
                               0xFF, 0xE6, 0x50, 0xFF);
    }
    uvFontGenDlist();
    uvGfxEnd();
}

s32 freeplayRunSelectScreen(void) {
    s32 stickLock = 1;
    s32 failed = 0;

    while (TRUE) {
        f32 sx;
        f32 sy;
        s32 press;
        s32 step = 0;

        demo_80323020();
        func_80313D74();
        if (D_80378CE0 != NULL) {
            func_80343B5C();
        }

        sx = gControllerInfo[0].stickAxes[0];
        sy = gControllerInfo[0].stickAxes[1];
        press = (gControllerInfo[0].button & ~gControllerInfo[0].prevButton);
        if (sx > -0.35f && sx < 0.35f && sy > -0.35f && sy < 0.35f) {
            stickLock = 0;
        }

        if ((sy > 0.55f && !stickLock) || (press & U_JPAD)) {
            sSelRow = (sSelRow + FREE_ROWS - 1) % FREE_ROWS;
            stickLock = 1;
            sndPlaySfx(SFX_UI_MOVE_CHIME);
        } else if ((sy < -0.55f && !stickLock) || (press & D_JPAD)) {
            sSelRow = (sSelRow + 1) % FREE_ROWS;
            stickLock = 1;
            sndPlaySfx(SFX_UI_MOVE_CHIME);
        } else if ((sx > 0.55f && !stickLock) || (press & R_JPAD)) {
            step = 1;
            stickLock = 1;
        } else if ((sx < -0.55f && !stickLock) || (press & L_JPAD)) {
            step = -1;
            stickLock = 1;
        } else if (press & (A_BUTTON | START_BUTTON)) {
            sndPlaySfx(SFX_UI_CONFIRM);
            if (freeStartFlight()) {
                return TRUE;
            }
            failed = 1;
        } else if (press & B_BUTTON) {
            sndPlaySfx(SFX_UI_CANCEL);
            return FALSE;
        }

        if (step != 0) {
            failed = 0;
            sndPlaySfx(SFX_UI_MOVE_CHIME);
            if (sSelRow == 0) {
                sSelIsland = (sSelIsland + step + FREE_ISLANDS) % FREE_ISLANDS;
            } else if (sSelRow == 1) {
                sSelVehicle = (sSelVehicle + step + FREE_VEHICLES) % FREE_VEHICLES;
            } else if (sSelRow == 2) {
                sSelPilot = (sSelPilot + step + FREE_PILOTS) % FREE_PILOTS;
            } else {
                sSelCrashContinue ^= 1;
            }
        }

        freeDrawSelectScreen(failed);
    }
}

// The task stays for its start pad, landing pads, wind, thermals and weather.
// Rings, balls, targets and the like are loaded as empty lists, which also
// resets what an earlier flight test left behind.
void freeplayInitTask(Unk80362690* arg0, Unk80362690_Unk0* slot) {
    TaskObjects* task;

    taskInitTest(slot->cls, sTaskVehicle, slot->test, &arg0->map, &arg0->terraId, &arg0->envId);

    // A hang glider start lies far from its landing pad: jump out above the pad.
    if (slot->veh == VEHICLE_SKY_DIVING && sTaskVehicle != VEHICLE_SKY_DIVING) {
        TaskTPAD* tpad;
        TaskLPAD* lpad;

        if (taskGetTPAD(&tpad) > 0 && taskGetLPAD(&lpad) > 0) {
            tpad[0].pos.x = lpad[0].pos.x;
            tpad[0].pos.y = lpad[0].pos.y;
        }
    }

    task = (TaskObjects*)((u8*)taskGet_80345C80() - __builtin_offsetof(TaskObjects, comm.unk48));
    task->comm.countRNGS = 0;
    task->comm.countBALS = 0;
    task->comm.countTARG = 0;
    task->comm.countHPAD = 0;
    task->comm.countBTGT = 0;
    task->comm.countPHTS = 0;
    task->comm.countFALC = 0;
    task->comm.countHOPD = 0;
}

void freeplayAfterTaskLoad(Unk80362690* arg0) {
    // Hidden bonus stars would swap the vehicle: take them out of the world.
    bonusDeinit();
    // The state of a finished task: no goals, no "land now", no time limit.
    arg0->unkA0 = 0;
    sEndTime = -1.0f;
    sHitTime = -1.0f;
}

static s32 freeRestart(Unk80362690* arg0) {
    func_8032D51C(0);
    func_802ECE94(arg0);
    sEndTime = -1.0f;
    sHitTime = -1.0f;
    return GAME_STATE_TEST_SETUP;
}

static s32 freeLeave(Unk80362690* arg0, s32 reopen) {
    func_8032D51C(0);
    func_802ECE94(arg0);
    sReopen = reopen;
    // Title menu at once, without the intro flight.
    func_80344258(0);
    func_802EBBB8();
    return GAME_STATE_TITLE;
}

// Returns TRUE when the vehicle took a hit that would cost points in a test.
static s32 freeMovementFrame(Unk80362690* arg0, Unk80362690_Unk0* slot) {
    u8 status = 1;
    s32 hit = FALSE;
    f32 speed;
    u8 wet;

    switch (slot->veh) {
    case VEHICLE_HANG_GLIDER:
        D_803676F0 = (HangGliderData*)slot->vehicleData;
        hangGliderMovementFrame(D_803676F0, arg0->state);
        switch (D_803676F0->unk8C) {
        case 0: status = 1; break;
        case 1: status = 2; break;
        case 2: status = 3; break;
        case 3: status = 4; break;
        case 4: status = 5; break;
        }
        func_802EDAF0(slot, &D_803676F0->unk10, D_803676F0->unk10.m[3][2], D_803676F0->unk1B0, slot->unk24, 1.0f,
                      0.0f, D_803676F0->unk4, D_803676F0->unk8D, D_803676F0->unkE8, status);
        hit = (D_803676F0->unk8D != 0);
        break;
    case VEHICLE_GYROCOPTER:
        D_803676F4 = (GyrocopterData*)slot->vehicleData;
        D_803676F4->fuel = 1.0f;
        gyrocopterMovementFrame(D_803676F4, arg0->state);
        switch (D_803676F4->unkC0) {
        case 0: status = 1; break;
        case 1: status = 2; break;
        case 2: status = 3; break;
        case 3: status = 4; break;
        case 4: status = (D_803676F4->unk5F == 0) ? 2 : 5; break;
        }
        // Elapsed time is passed as 0: a pilot who waits on the start pad would
        // otherwise end the flight after 30 seconds.
        func_802EDAF0(slot, &D_803676F4->unk10, D_803676F4->unk10.m[3][2], D_803676F4->unk1A8, D_803676F4->unk54,
                      D_803676F4->fuel, 0.0f, D_803676F4->unk4, D_803676F4->unkC1, D_803676F4->unkD0, status);
        if (status == 5) {
            slot->unkA = 5;
        }
        hit = (D_803676F4->unkC1 != 0);
        break;
    case VEHICLE_ROCKET_BELT:
        D_803676F8 = (RocketBeltData*)slot->vehicleData;
        D_803676F8->unkF8 = 1.0f;
        speed = D_803676F8->unk1F4; // before a hit slows the pilot down
        rocketBeltMovementFrame(D_803676F8, arg0->state);
        switch (D_803676F8->unk90) {
        case 0: status = 1; break;
        case 1: status = 1; break;
        case 2: status = 3; break;
        case 3: status = 4; break;
        case 4: status = 5; break;
        }
        func_802EDAF0(slot, &D_803676F8->unk10, D_803676F8->unk10.m[3][2], D_803676F8->unk1F4, D_803676F8->unk114,
                      D_803676F8->unkF8, 0.0f, D_803676F8->unk4, D_803676F8->unk91, D_803676F8->unkE8, status);
        hit = (D_803676F8->unk91 != 0) && (speed > FREE_BELT_HIT_SPEED);
        // "Points off" means nothing here, not even for a soft contact.
        if (D_803676F8->unk91 != 0) {
            hudWarningText(-1, 0.0f, 0.0f);
        }
        break;
    case VEHICLE_SKY_DIVING:
        D_80367700 = (SkyDivingData*)slot->vehicleData;
        // No formation to join: straight to the free fall above the island.
        if (D_80367700->unk264 == 1.0f) {
            skydivingBelow(D_80367700);
        }
        skydivingMovementFrame(D_80367700, arg0->state);
        switch (D_80367700->unk70) {
        case 2: status = 5; break;
        case 3: status = 4; break;
        default: status = 1; break;
        }
        func_802EDAF0(slot, &D_80367700->unk10, D_80367700->unk10.m[3][2], D_80367700->unk16C, D_80367700->unk2C4, 1.0f,
                      0.0f, D_80367700->unk4, 0, D_80367700->unkB8, status);
        break;
    case VEHICLE_JUMBLE_HOPPER:
        D_80367708 = (JumbleHopperData*)slot->vehicleData;
        wet = D_80367708->unk4F;
        jumbleHopperMovementFrame(D_80367708, arg0->state);
        status = (D_80367708->unk4C == 0xA) ? 5 : 1;
        func_802EDAF0(slot, &D_80367708->unk74, D_80367708->unk74.m[3][2], D_80367708->unk180, 0.0f, 1.0f, 0.0f,
                      D_80367708->unk4, 0, D_80367708->unk4F, status);
        // A jump into the water.
        hit = (wet == 0) && (D_80367708->unk4F != 0);
        break;
    case VEHICLE_BIRDMAN:
        D_80367704 = (BirdmanData*)slot->vehicleData;
        birdMovementFrame(D_80367704, arg0->state);
        switch (D_80367704->unk104) {
        case 1: status = 3; break;
        case 2: status = 4; break;
        case 3: status = 5; break;
        default: status = 1; break;
        }
        func_802EDAF0(slot, &D_80367704->unk10, D_80367704->unk10.m[3][2], D_80367704->unk224, 0.0f, 1.0f, 0.0f,
                      D_80367704->unk4, 0, D_80367704->unk15C, status);
        break;
    }
    // The same for the other vehicles.
    if (hit) {
        hudWarningText(-1, 0.0f, 0.0f);
    }
    return hit;
}

// The same sequence as after a real flight test (landing message, then the end),
// but without scoring. Returns TRUE when the flight is over.
static s32 freeFlightOver(Unk80362690_Unk0* slot) {
    if (slot->unkA == 5) {
        return TRUE;
    }
    switch (slot->unk7C) {
    case 1:
        if ((D_8034F850 - slot->unk80) >= 1.0f) {
            hud_8031DAA8(1, 2.5f);
            slot->unk7C = 2;
        }
        break;
    case 2:
        if ((D_8034F850 - slot->unk80) >= 3.5f) {
            slot->unk7C = 3;
        }
        break;
    case 3:
        if ((D_8034F850 - slot->unk80) >= 4.0f) {
            hud_8031DAA8(2, 0.5f);
            slot->unk7C = 4;
        }
        break;
    case 4:
        return (D_8034F850 - slot->unk80) >= 4.5f;
    case 5:
        return TRUE;
    }
    return FALSE;
}

static void freeBeginEnd(Unk80362690_Unk0* slot) {
    sEndTime = 0.0f;
    sEndLanded = (slot->unkA == 3);
    if (slot->unk79 != 0) {
        switch (slot->veh) {
        case VEHICLE_HANG_GLIDER:
            func_802F041C((HangGliderData*)slot->vehicleData);
            break;
        case VEHICLE_GYROCOPTER:
            func_802F764C((GyrocopterData*)slot->vehicleData);
            break;
        case VEHICLE_ROCKET_BELT:
            func_80325E1C((RocketBeltData*)slot->vehicleData);
            break;
        case VEHICLE_BIRDMAN:
            bird_802CD0F8((BirdmanData*)slot->vehicleData);
            break;
        }
    }
    hudText_8031D8E0(-1, 0.0f, 0.0f);
    hudWarningText(-1, 0.0f, 0.0f);
    hudGetState()->renderFlags = 0;
    hud_8031DAA8(0, 0.0f);
}

// Camera and animation after the end of a flight, as on the results screen.
static void freeEndFrame(Unk80362690_Unk0* slot) {
    switch (slot->veh) {
    case VEHICLE_HANG_GLIDER:
        func_802EEB00((HangGliderData*)slot->vehicleData, sEndLanded);
        break;
    case VEHICLE_GYROCOPTER:
        func_802F56B4((GyrocopterData*)slot->vehicleData, sEndLanded);
        break;
    case VEHICLE_ROCKET_BELT:
        func_803273C8((RocketBeltData*)slot->vehicleData, sEndLanded);
        break;
    case VEHICLE_SKY_DIVING:
        skydivingMovementFrame((SkyDivingData*)slot->vehicleData, GAME_STATE_RESULTS);
        break;
    case VEHICLE_BIRDMAN:
        bird_802CEB68((BirdmanData*)slot->vehicleData, sEndLanded);
        break;
    }
    sEndTime += D_8034F854;
}

enum FreePauseChoice {
    FREE_PAUSE_CONTINUE,
    FREE_PAUSE_MAP,
    FREE_PAUSE_RESTART,
    FREE_PAUSE_SELECT,
    FREE_PAUSE_QUIT,
    FREE_PAUSE_ITEMS
};

static s32 sPauseIds[FREE_PAUSE_ITEMS] = { 0x21, 0x21, 0x21, 0x21, 0x21 }; // replaced below
static s16 sPauseText[FREE_PAUSE_ITEMS][20];

static s32 freePauseMenu(Unk80362690* arg0) {
    Camera* camera = D_80362690->unkC[D_80362690->unk9C].unk70;
    HUDState* hud = hudGetState();
    u8 renderFlags = hud->renderFlags;
    s32 choice;
    s32 i;

    splitEncodeBold(freeText("Continue", "Weiter", "Continuer"), sPauseText[FREE_PAUSE_CONTINUE], 16);
    splitEncodeBold(freeText("Map", "Karte", "Carte"), sPauseText[FREE_PAUSE_MAP], 16);
    splitEncodeBold(freeText("Restart", "Neustart", "Recommencer"), sPauseText[FREE_PAUSE_RESTART], 16);
    splitEncodeBold(freeText("Change", "Auswahl", "Changer"), sPauseText[FREE_PAUSE_SELECT], 16);
    splitEncodeBold(freeText("Quit", "Beenden", "Quitter"), sPauseText[FREE_PAUSE_QUIT], 16);

    sndPlaySfx(SFX_UI_PAUSE);
    hud->renderFlags = HUD_RENDER_DISABLE;
    menuCreateItems(99, 72, 6, 1.0f, 1.0f, sPauseIds, FREE_PAUSE_ITEMS);
    for (i = 0; i < FREE_PAUSE_ITEMS; i++) {
        menuSetItem(i, sPauseText[i]);
    }
    menuUtilSetButtonMode(1);
    do {
        uvGfxSetFrameTime(0.000001f);
        choice = menuCheckInputs();
        while (choice != -2 && demoButtonCheck(arg0->unk9C, A_BUTTON) != 0) {
            demo_80323020();
        }
        uvGfxBegin();
        uvChan_80204FC4(camera->unk22C);
        func_80314154();
        uvVtxBeginPoly();
        uvVtx(90, 80, 0, 0, 0, 0, 0, 0, 0x7F);
        uvVtx(230, 80, 0, 0, 0, 0, 0, 0, 0x7F);
        uvVtx(230, 186, 0, 0, 0, 0, 0, 0, 0x7F);
        uvVtx(90, 186, 0, 0, 0, 0, 0, 0, 0x7F);
        uvVtxEndPoly();
        func_803141E4();
        menuRender();
        uvFontGenDlist();
        uvGfxEnd();
    } while (choice == -2 || choice == -3);
    uvGfxSetFrameTime(0.0f);
    menuUtilSetButtonMode(0);
    hud->renderFlags = renderFlags;
    if (choice < 0) {
        choice = FREE_PAUSE_CONTINUE;
    }
    return choice;
}

// Pause during flight. Returns the next state.
static s32 freePause(Unk80362690* arg0, Unk80362690_Unk0* slot) {
    GyrocopterData* gyro = (GyrocopterData*)slot->vehicleData;
    s32 usingFuel = 0;
    f32 gyroUnkE8 = 0.0f;
    f32 gyroUnkF0 = 0.0f;
    s32 gameState = GAME_STATE_TEST_UPDATE;
    f32 gameTime;
    s32 choice;

    if (slot->veh == VEHICLE_GYROCOPTER) {
        usingFuel = gyro->usingFuel;
        gyroUnkE8 = gyro->unkE8;
        gyroUnkF0 = gyro->unkF0;
        gyro->usingFuel = FALSE;
        gyro->unkE8 = 0.0f;
        gyro->unkF0 = 0.0f;
        func_802F50CC(gyro);
    }
    uvEventPost(0x12, 0);
    gameTime = D_8034F850;
    sndSetMusicState(MUS_STATE_PAUSE_MENU);

    choice = freePauseMenu(arg0);
    switch (choice) {
    case FREE_PAUSE_MAP:
        uvEventPost(0x17, 0);
        func_8032CC44(arg0);
        uvEventPost(0x18, 0);
        break;
    case FREE_PAUSE_RESTART:
        gameState = freeRestart(arg0);
        break;
    case FREE_PAUSE_SELECT:
        gameState = freeLeave(arg0, 1);
        break;
    case FREE_PAUSE_QUIT:
        gameState = freeLeave(arg0, 0);
        break;
    }
    sndSetMusicState(MUS_STATE_PAUSE_EXIT);
    D_8034F850 = gameTime;
    uvEventPost(0x13, 0);
    // The vehicle is gone after a restart or after leaving.
    if (gameState == GAME_STATE_TEST_UPDATE && slot->veh == VEHICLE_GYROCOPTER) {
        gyro->usingFuel = usingFuel;
        gyro->unkE8 = gyroUnkE8;
        gyro->unkF0 = gyroUnkF0;
        func_802F50CC(gyro);
    }
    return gameState;
}

s32 freeplayUpdate(Unk80362690* arg0) {
    Unk80362690_Unk0* slot = &arg0->unkC[arg0->unk9C];

    demoLogInput();
    uvEventPost(0xE, 0);
    proxAnimUpdate();
    level_8030BD20();
    env_802E15F0();
    func_802F89A0(D_80362E88);
    windObjFrameUpdate();

    if (sEndTime < 0.0f) {
        s32 flying = (slot->unkA == 1); // not already landed or going down

        if (freeMovementFrame(arg0, slot) && flying && !sSelCrashContinue && sHitTime < 0.0f &&
            D_8034F850 > FREE_HIT_GRACE) {
            sHitTime = 0.0f;
        }
        if (freeFlightOver(slot)) {
            freeBeginEnd(slot);
        }
    } else {
        freeEndFrame(slot);
        if (sEndTime >= FREE_END_SECONDS ||
            (sEndTime >= FREE_END_SKIP_AFTER && demoButtonPress(arg0->unk9C, A_BUTTON | START_BUTTON) != 0)) {
            return freeRestart(arg0);
        }
    }

    if (sHitTime >= 0.0f) {
        sHitTime += D_8034F854;
        if (sHitTime >= FREE_HIT_SECONDS) {
            return freeRestart(arg0);
        }
    }

    uvEventPost(0x16, 0);
    taskFrameUpdate(&slot->unk2C, slot->unk20);
    func_8033F6F8(&slot->unk2C, &slot->unk2C);
    uvGfxBegin();
    func_8034B624(slot->unk70);
    uvGfxEnd();
    func_80313D74();

    if (sEndTime < 0.0f && sHitTime < 0.0f && (demoButtonPress(arg0->unk9C, START_BUTTON) != 0) &&
        (demoButtonCheck(arg0->unk9C, A_BUTTON) == 0) && (slot->unkA != 3) && (slot->unkA != 4)) {
        return freePause(arg0, slot);
    }
    return GAME_STATE_TEST_UPDATE;
}
