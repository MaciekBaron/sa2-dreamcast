#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Dreamcast / KallistiOS Headers */
#include <kos.h>
#include <dc/flashrom.h>
#include <dc/video.h>
#include <dc/maple/vmu.h>
#include <dc/maple/purupuru.h>
#include "platform/dc/dc_rumble.h"
#include <dc/vmu_fb.h>
#include <dc/sq.h>

#include "global.h"
#include "core.h"
#include "lib/agb_flash/flash_internal.h"
#include "platform/shared/dma.h"
#include "platform/shared/input.h"
#include "platform/shared/video/gpsp_renderer.h"

#if ENABLE_AUDIO
#include "platform/shared/audio/cgb_audio.h"
#endif

/* KOS initialization flags */
KOS_INIT_FLAGS(INIT_DEFAULT);

static u16 gameImage[DISPLAY_WIDTH * DISPLAY_HEIGHT] __attribute__((aligned(32)));

bool isRunning = true;
bool stepOneFrame = false;

/* Timing Variables */
uint32_t lastGameTime = 0;
float fixedTimestep = 1000.0 / 60.0;
float accumulator = 0.0;

extern void AgbMain(void);

/* VMU debug: shows a short string on the VMU LCD so we can track
   how far initialisation gets without a coder cable. */
static vmufb_t sVmuFb;
static const vmufb_font_t *sVmuFont = NULL;

void vmu_show(const char *msg) {
    maple_device_t *dev;
    int vmu;
    if (!sVmuFont) sVmuFont = vmu_get_font();
    vmufb_clear(&sVmuFb);
    if (sVmuFont)
        vmufb_print_string_into(&sVmuFb, sVmuFont, 0, 13, 48, 6, 0, msg);
    for (vmu = 0; !!(dev = maple_enum_type(vmu, MAPLE_FUNC_LCD)); vmu++)
        vmufb_present(&sVmuFb, dev);
}

static inline uint32_t get_ticks_ms(void) {
    uint32_t s, ms;
    timer_ms_gettime(&s, &ms);
    return (s * 1000) + ms;
}

/* --- Implementation --- */

static void ReadSaveFile() {
    memset(FLASH_BASE, 0xFF, sizeof(FLASH_BASE));
}


static const purupuru_effect_t sRumbleEffects[] = {
    [RUMBLE_SPRING]           = {.cont = false, .motor = 1,             .fpow = 7, .freq = 26, .inc =  1},
    [RUMBLE_BOUNCY_BAR]       = {.cont = false, .motor = 1, .bpow = 3, .fpow = 7, .freq = 20, .inc =  0},
    [RUMBLE_EARTHQUAKE]       = {.cont = false, .motor = 1,             .fpow = 7, .freq = 57, .inc = 51, .conv = true},
    [RUMBLE_SPINDASH_CHARGE]  = {.cont = false, .motor = 1,             .fpow = 3, .freq = 40, .inc = 15},
    [RUMBLE_SPINDASH_RELEASE] = {.cont = false, .motor = 1,             .fpow = 7, .freq = 14, .inc =  2},
    [RUMBLE_MONITOR_BREAK]    = {.cont = false, .motor = 1,             .fpow = 6, .freq = 22, .inc =  2},
    [RUMBLE_BADNIK_DEFEAT]    = {.cont = false, .motor = 1,             .fpow = 5, .freq = 30, .inc =  4},
};

void Platform_Rumble(RumbleEffect effect) {
    maple_device_t *dev = maple_enum_type(0, MAPLE_FUNC_PURUPURU);
    if (!dev) return;
    purupuru_rumble(dev, &sRumbleEffects[effect]);
}

u16 Platform_GetKeyInput(void) {
    u16 newKeys = 0;
    maple_device_t *cont = maple_enum_type(0, MAPLE_FUNC_CONTROLLER);

    if (cont) {
        cont_state_t *state = (cont_state_t *)maple_dev_status(cont);
        if (!state) return newKeys;
        if (state->buttons & CONT_A)      newKeys |= A_BUTTON;
        if (state->buttons & CONT_B)      newKeys |= B_BUTTON;
        if (state->buttons & CONT_START)  newKeys |= START_BUTTON;
        if (state->buttons & CONT_DPAD_UP)    newKeys |= DPAD_UP;
        if (state->buttons & CONT_DPAD_DOWN)  newKeys |= DPAD_DOWN;
        if (state->buttons & CONT_DPAD_LEFT)  newKeys |= DPAD_LEFT;
        if (state->buttons & CONT_DPAD_RIGHT) newKeys |= DPAD_RIGHT;
        if (state->joyx < -40)            newKeys |= DPAD_LEFT;
        if (state->joyx > 40)             newKeys |= DPAD_RIGHT;
        if (state->ltrig > 40)            newKeys |= L_BUTTON;
        if (state->rtrig > 40)            newKeys |= R_BUTTON;
    }
    return newKeys;
}

void VDraw(void) {
    gpsp_draw_frame(gameImage);
    sq_cpy(vram_s, gameImage, 320 * 240 * 2);
    vid_flip(0);
    REG_VCOUNT = DISPLAY_HEIGHT + 1;
}

#if ENABLE_AUDIO
void Platform_QueueAudio(const s16 *data, uint32_t bytesCount) {
    /* Dreamcast KOS SDL doesn't always support SDL_QueueAudio.
       Usually, we'd use a callback, but for now, we leave this placeholder. */
}
#endif

int main(int argc, char **argv) {
    vmu_show("SONIC2");
    vid_set_mode(DM_320x240_NTSC, PM_RGB555);

    /* Skip SDL_INIT_JOYSTICK — we read maple bus directly.
       On real PAL hardware the SDL joystick scan can hang and trigger the watchdog. */

    dbglog(DBG_DEBUG, "main: ReadSaveFile...\n");
    ReadSaveFile();
    dbglog(DBG_DEBUG, "main: ReadSaveFile OK\n");

    /* Multiplayer register hacks */
    REG_RCNT = 0x8000;
    REG_KEYINPUT = 0x3FF;

    lastGameTime = get_ticks_ms();

    dbglog(DBG_DEBUG, "main: entering AgbMain\n");
    AgbMain();
    dbglog(DBG_DEBUG, "main: AgbMain returned\n");
    return 0;
}

/* This replaces the VBlankIntrWait found in the original sdl2.c */
void VBlankIntrWait(void) {
    while (isRunning) {
        uint32_t curTime = get_ticks_ms();
        float deltaTime = (float)(curTime - lastGameTime);
        lastGameTime = curTime;
        if (deltaTime > 100.0f) deltaTime = 100.0f;
        accumulator += deltaTime;

        while (accumulator >= fixedTimestep) {
            REG_KEYINPUT = KEYS_MASK ^ Platform_GetKeyInput();

            /* Run Interrupts/DMAs */
            REG_DISPSTAT |= INTR_FLAG_VBLANK;
            RunDMAs(DMA_VBLANK);
            if (REG_DISPSTAT & DISPSTAT_VBLANK_INTR) {
                gIntrTable[INTR_INDEX_VBLANK]();
            }
            REG_DISPSTAT &= ~INTR_FLAG_VBLANK;
            VDraw();
            accumulator -= fixedTimestep;
            return; // Return to engine after one frame
        }
    }
    exit(0);
}
