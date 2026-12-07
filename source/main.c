/*
 * main.c
 *
 * PS Vita native loader & wrapper for DESTINIA (Gamevil).
 */

#include "utils/init.h"
#include "utils/glutil.h"
#include "utils/logger.h"
#include "utils/utils.h"
#include "reimpl/io.h"
#include "java.h"
#include "audio.h"
#include "utils/graphics_enhancer.h"
#include "options.h"

#include <kubridge.h>

#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <psp2/power.h>

#include <falso_jni/FalsoJNI.h>
#include <so_util/so_util.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <math.h>

int _newlib_heap_size_user = 256 * 1024 * 1024;

#ifdef USE_SCELIBC_IO
int sceLibcHeapSize = 4 * 1024 * 1024;
#endif

so_module so_mod;

typedef void (*initGame_t)(JNIEnv *env, jobject thiz, jbyteArray uniqueID, jint ulen, jbyteArray model, jint mlen, jint w, jint h, jbyte isKorean);
typedef jint (*jniRun_t)(JNIEnv *env, jobject thiz, jbyteArray buffer, jint frame_count);
typedef void (*jniTouch_t)(JNIEnv *env, jobject thiz, jint x, jint y, jint action);
typedef void (*destroyGame_t)(JNIEnv *env, jobject thiz);
typedef jint (*bannerShow_t)(JNIEnv *env, jobject thiz);
typedef void (*setGamePlaying_t)(JNIEnv *env, jobject thiz, jbyte playing);
typedef void (*setEarnedCoin_t)(JNIEnv *env, jobject thiz, jint coin);

static initGame_t initGame_fn = NULL;
static jniRun_t jniRun_fn = NULL;
static jniTouch_t jniTouch_fn = NULL;
static destroyGame_t destroyGame_fn = NULL;
static bannerShow_t bannerShow_fn = NULL;

#define GAME_W 400
#define GAME_H 240
#define VITA_SCREEN_W 960.0f
#define VITA_SCREEN_H 544.0f

// Aspect ratio preserved scaling:
// 400x240 (5:3 aspect ratio = 1.6667)
// Render height = 544, Render width = 544 * (5/3) = 906.6667f
// Horizontal margins = (960 - 906.6667) / 2 = 26.6667f
#define RENDER_W 906.6667f
#define RENDER_H 544.0f
#define MARGIN_X 26.6667f

// Virtual button coordinates in 400x240 space
#define DPAD_CENTER_X 60
#define DPAD_CENTER_Y 175
#define DPAD_RADIUS   40

// Attack/skill/slot buttons live in options.c (remappable)
#define BTN_MAP_X     380
#define BTN_MAP_Y     20

static int game_started = 0;

/**
 * Swaps the UI strings hardcoded in the .so using assets/<dir>/libstrings.txt
 * ("# sha1 <so sha1>" then "vaddr\tslot\ten\ttr" lines, written by
 * scripts/destinia_lang.py): en->tr, or tr->en when revert. Applied only if the
 * .so sha1 matches and the expected text + NUL padding up to the slot are intact.
 */
static void lang_so_strings(const char *dir, int revert) {
    static char *so_sha1 = NULL;
    char path[128], line[256], buf[64];
    snprintf(path, sizeof(path), DATA_PATH "assets/%s/libstrings.txt", dir);
    FILE *f = fopen(path, "r");
    if (!f) return;
    if (!so_sha1) so_sha1 = file_sha1sum(SO_PATH);
    if (!fgets(line, sizeof(line), f) || !so_sha1 || strncasecmp(line + 7, so_sha1, 40) != 0) {
        l_warn("[Lang] %s: .so sha1 mismatch, hardcoded strings stay English", path);
        fclose(f);
        return;
    }
    int ok = 0, bad = 0;
    while (fgets(line, sizeof(line), f)) {
        char *a = strtok(line, "\t"), *c = strtok(NULL, "\t");
        char *en = strtok(NULL, "\t"), *tr = strtok(NULL, "\r\n");
        if (!tr) continue;
        if (revert) { char *t = en; en = tr; tr = t; }
        uintptr_t off = strtoul(a, NULL, 16);
        size_t cap = strtoul(c, NULL, 10), le = strlen(en), lt = strlen(tr);
        char *p = (char *)(so_mod.text_base + off);
        // .rodata: 0x3fb34..0x41768
        int match = off >= 0x3fb34 && off + cap < 0x41768 && cap < sizeof(buf) &&
                    lt <= cap && le <= cap && memcmp(p, en, le + 1) == 0;
        for (size_t i = le + 1; match && i <= cap; i++) match = p[i] == 0;
        if (!match) { bad++; continue; }
        memset(buf, 0, cap + 1);
        memcpy(buf, tr, lt);
        kuKernelCpuUnrestrictedMemcpy(p, buf, cap + 1);
        ok++;
    }
    fclose(f);
    l_info("[Lang] %s%s: %d .so strings, %d skipped", revert ? "-" : "+", dir, ok, bad);
}

/**
 * Text language switch (assets/ subdir, NULL = English), at boot and live from
 * the options menu. java.c serves X_en.* from assets/<dir>/, so everything the
 * engine loads lazily (dialogue, scripts, quests, map/char names) follows on its
 * own; the tables loaded once at init are reloaded here into their fixed buffers.
 * ponytail: TDT tables kept in Mem_staticAlloc'd memory (equip/skill/attr/pet
 * names, titles) are not reloaded (it would leak the static pool) - they switch
 * on the next GameUI_initialize, i.e. after loading a save.
 */
void set_text_language(const char *old, const char *dir) {
    if (old) lang_so_strings(old, 1);
    if (dir) lang_so_strings(dir, 0);
    if (!game_started || old == dir) return;
    static const char *loaders[] = {"loadGameTxt", "loadItemInfo", "loadMonInfoData"};
    for (int i = 0; i < 3; i++) {
        void (*fn)(void) = (void (*)(void))so_symbol(&so_mod, loaders[i]);
        if (fn) fn();
    }
    l_info("[Lang] text language: %s", dir ? dir : "en");
}

int main(int argc, char *argv[]) {
    ensure_destinia_dirs();

    l_info("[Destinia] Starting loader initialization...");
    soloader_init_all();

    // Lookup exported native entry points
    initGame_fn = (initGame_t)so_symbol(&so_mod, "Java_game_destiniaeng_GameThread_initGame");
    jniRun_fn = (jniRun_t)so_symbol(&so_mod, "Java_game_destiniaeng_GameThread_jniRun");
    jniTouch_fn = (jniTouch_t)so_symbol(&so_mod, "Java_game_destiniaeng_GameThread_jniTouch");
    destroyGame_fn = (destroyGame_t)so_symbol(&so_mod, "Java_game_destiniaeng_GameThread_destroyGame");
    bannerShow_fn = (bannerShow_t)so_symbol(&so_mod, "Java_game_destiniaeng_GameThread_bannerShow");

    if (!initGame_fn || !jniRun_fn || !jniTouch_fn) {
        l_fatal("[Destinia] Failed to resolve required JNI entrypoints from libdestinia_jni.so!");
        return -1;
    }
    l_info("[Destinia] JNI symbols resolved successfully.");

    audio_init();
    graphics_enhancer_init();
    options_init(); // before gl_init (MSAA) and initGame (language)
    gl_init();

    // Input initialization
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);

    // Prepare JNI arguments
    const char *uid_str = "PSVITA0000000001";
    const char *model_str = "PlayStation Vita";

    jbyteArray j_uid = jni->NewByteArray(&jni, (jsize)strlen(uid_str));
    jbyte *uid_ptr = jni->GetByteArrayElements(&jni, j_uid, NULL);
    memcpy(uid_ptr, uid_str, strlen(uid_str));
    jni->ReleaseByteArrayElements(&jni, j_uid, uid_ptr, 0);

    jbyteArray j_model = jni->NewByteArray(&jni, (jsize)strlen(model_str));
    jbyte *model_ptr = jni->GetByteArrayElements(&jni, j_model, NULL);
    memcpy(model_ptr, model_str, strlen(model_str));
    jni->ReleaseByteArrayElements(&jni, j_model, model_ptr, 0);

    // 400 * 240 * 2 = 192000 bytes framebuffer
    jbyteArray j_buffer = jni->NewByteArray(&jni, 192000);
    uint16_t *framebuffer = (uint16_t *)jni->GetByteArrayElements(&jni, j_buffer, NULL);
    if (!j_buffer || !framebuffer) {
        l_fatal("[Destinia] Failed to allocate framebuffer (192000 bytes)!");
        return -1;
    }

    set_text_language(NULL, options_lang_dir());

    l_info("[Destinia] Calling initGame (width=%d, height=%d, isKorean=0)...", GAME_W, GAME_H);
    initGame_fn(&jni, (jobject)0x42424242, j_uid, (jint)strlen(uid_str), j_model, (jint)strlen(model_str), GAME_W, GAME_H, 0);
    l_info("[Destinia] Native initGame completed.");
    game_started = 1;
    int combo_used = 0, select_tap = 0;

    // OpenGL texture setup
    GLuint game_tex;
    glGenTextures(1, &game_tex);
    glBindTexture(GL_TEXTURE_2D, game_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, GAME_W, GAME_H, 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glViewport(0, 0, (GLsizei)VITA_SCREEN_W, (GLsizei)VITA_SCREEN_H);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glEnable(GL_TEXTURE_2D);

    int frame_count = 0;
    int prev_touch_active = 0;
    int prev_btn_active = 0;
    int prev_btn_x = -1, prev_btn_y = -1;
    uint32_t prev_buttons = 0;

    l_info("[Destinia] Entering main render and game loop...");

    while (1) {
        SceCtrlData pad;
        sceCtrlPeekBufferPositive(0, &pad, 1);

        SceTouchData touch;
        sceTouchPeek(SCE_TOUCH_PORT_FRONT, &touch, 1);

        uint32_t pressed = pad.buttons & ~prev_buttons;
        uint32_t released = prev_buttons & ~pad.buttons;

        // Options menu open: game paused, menu overlay rendered via vitaGL
        if (options_menu_active()) {
            uint32_t m_buttons = options_read_pad(&pad);
            uint32_t m_pressed = m_buttons & ~prev_buttons;
            options_menu_update(m_buttons, m_pressed, &touch);
            prev_buttons = pad.buttons;
            graphics_enhancer_render(game_tex);
            options_menu_render();
            options_menu_mark_stable();
            gl_swap();
            sceKernelDelayThread(16666);
            continue;
        }

        // 1. Graphical Enhancement Mode Hotkeys:
        // Hold L1 + R1 + TRIANGLE -> Cycle Shaders / Enhancers
        // Hold L1 + R1 + SQUARE   -> Cycle Aspect Ratio Mode
        if ((pad.buttons & SCE_CTRL_L1) && (pad.buttons & SCE_CTRL_R1)) {
            if ((pad.buttons & SCE_CTRL_TRIANGLE) && !(prev_buttons & SCE_CTRL_TRIANGLE)) {
                graphics_enhancer_cycle_filter();
            } else if ((pad.buttons & SCE_CTRL_SQUARE) && !(prev_buttons & SCE_CTRL_SQUARE)) {
                graphics_enhancer_cycle_aspect();
            } else if (((prev_buttons & (SCE_CTRL_L1 | SCE_CTRL_R1)) != (SCE_CTRL_L1 | SCE_CTRL_R1)) &&
                       !(pad.buttons & (SCE_CTRL_TRIANGLE | SCE_CTRL_SQUARE))) {
                options_toggle_vbuttons();
            }
        }

        // 2. Start = game menu, Select = map: both fire on release so that
        // Start+Select (options menu) and Select+R (frame rate) don't leak into the game.
        int start_sel = pad.buttons & (SCE_CTRL_START | SCE_CTRL_SELECT);
        if (start_sel == (SCE_CTRL_START | SCE_CTRL_SELECT) && !combo_used) {
            combo_used = 1;
            if (prev_btn_active) jniTouch_fn(&jni, (jobject)0x42424242, (jint)prev_btn_x, (jint)prev_btn_y, 1);
            if (prev_touch_active) jniTouch_fn(&jni, (jobject)0x42424242, 0, 0, 1);
            prev_btn_active = prev_touch_active = 0;
            options_menu_open();
            prev_buttons = pad.buttons;
            continue;
        }
        if ((pad.buttons & SCE_CTRL_SELECT) && (pressed & SCE_CTRL_RTRIGGER)) {
            combo_used = 1;
            options_toggle_fps();
        }
        if ((released & SCE_CTRL_START) && !combo_used)
            jniTouch_fn(&jni, (jobject)0x42424242, 0, 0, 3); // Action 3 = Menu
        if ((released & SCE_CTRL_SELECT) && !combo_used)
            select_tap = 2; // touch down on the map icon this frame, up the next one
        if (!start_sel) combo_used = 0;

        // 3. Process Touch Screen (Front Touch)
        int touch_active = (touch.reportNum > 0);
        if (touch_active) {
            float rx, ry, rw, rh;
            graphics_enhancer_get_render_bounds(&rx, &ry, &rw, &rh);

            float tx = (float)touch.report[0].x / 1920.0f * VITA_SCREEN_W;
            float ty = (float)touch.report[0].y / 1088.0f * VITA_SCREEN_H;

            // Map to 400x240 screen area based on active viewport
            float gx = (tx - rx) * ((float)GAME_W / rw);
            float gy = (ty - ry) * ((float)GAME_H / rh);

            if (gx < 0.0f) gx = 0.0f;
            if (gx >= (float)GAME_W) gx = (float)GAME_W - 1.0f;
            if (gy < 0.0f) gy = 0.0f;
            if (gy >= (float)GAME_H) gy = (float)GAME_H - 1.0f;

            int action = prev_touch_active ? 2 : 0; // 0=Down, 2=Move
            jniTouch_fn(&jni, (jobject)0x42424242, (jint)gx, (jint)gy, (jint)action);
            prev_touch_active = 1;
        } else if (prev_touch_active) {
            jniTouch_fn(&jni, (jobject)0x42424242, 0, 0, 1); // 1=Up
            prev_touch_active = 0;
        }

        // 4. Process Physical Buttons & Analog Sticks if no active front touch
        if (!touch_active) {
            int cur_btn_x = -1, cur_btn_y = -1;

            // Directional input: Analog stick or D-Pad
            int stick_dx = (int)pad.lx - 128;
            int stick_dy = (int)pad.ly - 128;
            int stick_mag = stick_dx * stick_dx + stick_dy * stick_dy;

            int dz = (options_stick_deadzone() * 128) / 100;
            if (options_stick_dpad() && stick_mag > (dz * dz)) {
                float angle = atan2f((float)stick_dy, (float)stick_dx);
                cur_btn_x = DPAD_CENTER_X + (int)(cosf(angle) * (float)DPAD_RADIUS);
                cur_btn_y = DPAD_CENTER_Y + (int)(sinf(angle) * (float)DPAD_RADIUS);
            } else if ((pad.buttons & SCE_CTRL_UP) && (pad.buttons & SCE_CTRL_LEFT)) {
                cur_btn_x = DPAD_CENTER_X - 28; cur_btn_y = DPAD_CENTER_Y - 28;
            } else if ((pad.buttons & SCE_CTRL_UP) && (pad.buttons & SCE_CTRL_RIGHT)) {
                cur_btn_x = DPAD_CENTER_X + 28; cur_btn_y = DPAD_CENTER_Y - 28;
            } else if ((pad.buttons & SCE_CTRL_DOWN) && (pad.buttons & SCE_CTRL_LEFT)) {
                cur_btn_x = DPAD_CENTER_X - 28; cur_btn_y = DPAD_CENTER_Y + 28;
            } else if ((pad.buttons & SCE_CTRL_DOWN) && (pad.buttons & SCE_CTRL_RIGHT)) {
                cur_btn_x = DPAD_CENTER_X + 28; cur_btn_y = DPAD_CENTER_Y + 28;
            } else if (pad.buttons & SCE_CTRL_UP) {
                cur_btn_x = DPAD_CENTER_X; cur_btn_y = DPAD_CENTER_Y - DPAD_RADIUS;
            } else if (pad.buttons & SCE_CTRL_DOWN) {
                cur_btn_x = DPAD_CENTER_X; cur_btn_y = DPAD_CENTER_Y + DPAD_RADIUS;
            } else if (pad.buttons & SCE_CTRL_LEFT) {
                cur_btn_x = DPAD_CENTER_X - DPAD_RADIUS; cur_btn_y = DPAD_CENTER_Y;
            } else if (pad.buttons & SCE_CTRL_RIGHT) {
                cur_btn_x = DPAD_CENTER_X + DPAD_RADIUS; cur_btn_y = DPAD_CENTER_Y;
            } else if (select_tap == 2) {
                cur_btn_x = BTN_MAP_X; cur_btn_y = BTN_MAP_Y;
            } else if (!start_sel) { // remappable actions (options.c), first bound one wins
                for (int a = 0; a < ACT_COUNT; a++)
                    if (pad.buttons & options_binding(a)) {
                        options_action_pos(a, &cur_btn_x, &cur_btn_y);
                        break;
                    }
            }
            if (select_tap) select_tap--;

            if (cur_btn_x >= 0 && cur_btn_y >= 0) {
                int action = prev_btn_active ? 2 : 0;
                jniTouch_fn(&jni, (jobject)0x42424242, (jint)cur_btn_x, (jint)cur_btn_y, (jint)action);
                prev_btn_active = 1;
                prev_btn_x = cur_btn_x;
                prev_btn_y = cur_btn_y;
            } else if (prev_btn_active) {
                jniTouch_fn(&jni, (jobject)0x42424242, (jint)prev_btn_x, (jint)prev_btn_y, 1); // Up
                prev_btn_active = 0;
                prev_btn_x = -1;
                prev_btn_y = -1;
            }
        }

        prev_buttons = pad.buttons;

        // 5. Tick game engine and render frame
        uint64_t start_time = sceKernelGetProcessTimeWide();
        int sleepTime = jniRun_fn(&jni, (jobject)0x42424242, j_buffer, (jint)frame_count++);

        if (sleepTime == 0) {
            l_info("[Destinia] Engine requested exit (sleepTime = 0).");
            break;
        }

        // 6. Upload 400x240 RGB565 buffer to vitaGL texture
        glBindTexture(GL_TEXTURE_2D, game_tex);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, GAME_W, GAME_H, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, framebuffer);

        // 7. Draw textured quad with graphics enhancer (Shaders / Scaling)
        graphics_enhancer_render(game_tex);

        options_menu_render();
        options_menu_mark_stable();

        gl_swap();

        // 7. Framerate limiter
        uint64_t elapsed_us = sceKernelGetProcessTimeWide() - start_time;
        uint64_t target_us = (sleepTime > 0 && sleepTime < 1000) ? ((uint64_t)sleepTime * 1000) : 33333;
        int fps_lim = options_fps_limit();
        if ((g_fps_capped || fps_lim == 1) && target_us < 33333) target_us = 33333;
        else if (fps_lim == 2 && target_us < 16666) target_us = 16666;

        if (elapsed_us < target_us) {
            sceKernelDelayThread((SceUInt)(target_us - elapsed_us));
        }
    }

    if (destroyGame_fn) {
        destroyGame_fn(&jni, (jobject)0x42424242);
    }
    audio_shutdown();

    sceKernelExitProcess(0);
    return 0;
}
