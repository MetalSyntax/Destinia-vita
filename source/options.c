/*
 * options.c
 *
 * Adapter connecting DESTINIA PS Vita port to shared menu-extras-vita (vita_menu).
 */

#include "options.h"
#include "audio.h"
#include "utils/graphics_enhancer.h"
#include "vita_menu.h"

#include <stddef.h>

extern void set_text_language(const char *old, const char *dir);
extern const unsigned char font8x8[];

/* Provide psvDebugScreenFont expected by vita_menu using existing 8x8 font. */
const struct {
    const unsigned char *glyphs;
} psvDebugScreenFont = { font8x8 };

int g_fps_capped = 0;

static int cur_lang = 0;
static int prev_filter_nearest = -1;
static int prev_aspect_original = -1;

static const char *const lang_dirs[3] = {NULL, "es", "pt"};

// x/y: on-screen touch button of the action in the game's 400x240 space
static const struct { int x, y; } action_pos[ACT_COUNT] = {
    {345, 185}, // ACT_ATTACK
    {300, 150}, // ACT_SKILL1
    {340, 125}, // ACT_SKILL2
    {380, 140}, // ACT_SKILL3
    {180, 215}, // ACT_SLOT1
    {220, 215}, // ACT_SLOT2
};

static const vita_menu_action_t destinia_actions[ACT_COUNT] = {
    {"Attack / OK",  SCE_CTRL_CROSS | SCE_CTRL_CIRCLE, ACT_ATTACK},
    {"Skill 1",      SCE_CTRL_SQUARE,                    ACT_SKILL1},
    {"Skill 2",      SCE_CTRL_TRIANGLE,                  ACT_SKILL2},
    {"Skill 3",      SCE_CTRL_RTRIGGER,                  ACT_SKILL3},
    {"Quick slot 1", SCE_CTRL_LTRIGGER,                  ACT_SLOT1},
    {"Quick slot 2", 0,                                  ACT_SLOT2},
};

static void sync_from_cfg(const vita_menu_config_t *cfg, void *ctx) {
    (void)ctx;

    g_fps_capped = (cfg->fps_limit == 1);

    if (prev_filter_nearest != cfg->filter_nearest) {
        prev_filter_nearest = cfg->filter_nearest;
        graphics_enhancer_set_filter(cfg->filter_nearest ? FILTER_SHARP_PIXEL_ART : FILTER_SMOOTH_BILINEAR);
    }

    if (prev_aspect_original != cfg->aspect_original) {
        prev_aspect_original = cfg->aspect_original;
        graphics_enhancer_set_aspect(cfg->aspect_original ? ASPECT_RATIO_5_3_FIT : ASPECT_RATIO_FULLSCREEN);
    }

    audio_set_master_volume(cfg->audio_volume);

    if (cur_lang != cfg->lang && cfg->lang >= 0 && cfg->lang < 3) {
        const char *old_dir = lang_dirs[cur_lang];
        cur_lang = cfg->lang;
        set_text_language(old_dir, lang_dirs[cur_lang]);
    }
}

void options_init(void) {
    vita_menu_desc_t desc = {
        .game_title = "DESTINIA",
        .data_slug = "destinia",
        .app_version = "1.0.0",
        .github_repo = "MetalSyntax/Destinia-vita",
        .base_w = 400,
        .base_h = 240,
        .capabilities = VITA_CAP_VBUTTONS | VITA_CAP_STICK_DPAD | VITA_CAP_DEADZONE |
                        VITA_CAP_ASPECT | VITA_CAP_FILTER | VITA_CAP_MSAA |
                        VITA_CAP_SHADER | VITA_CAP_FPS_LIMIT | VITA_CAP_FPS_COUNTER |
                        VITA_CAP_POWER_PROFILE | VITA_CAP_LANG | VITA_CAP_AUDIO |
                        VITA_CAP_GITHUB_UPDATE | VITA_CAP_GITHUB_ISSUE,
        .actions = destinia_actions,
        .num_actions = ACT_COUNT,
        .on_apply = sync_from_cfg,
        .user_ctx = NULL,
    };
    vita_menu_init(&desc);

    const vita_menu_config_t *cfg = vita_menu_get_config();
    g_fps_capped = (cfg->fps_limit == 1);
    prev_filter_nearest = cfg->filter_nearest;
    prev_aspect_original = cfg->aspect_original;
    cur_lang = (cfg->lang >= 0 && cfg->lang < 3) ? cfg->lang : 0;
    audio_set_master_volume(cfg->audio_volume);
}

uint32_t options_binding(int a) {
    if (a < 0 || a >= ACT_COUNT) return 0;
    return vita_menu_get_config()->bindings[a];
}

void options_action_pos(int a, int *x, int *y) {
    if (a < 0 || a >= ACT_COUNT) { *x = -1; *y = -1; return; }
    *x = action_pos[a].x;
    *y = action_pos[a].y;
}

const char *options_lang_dir(void) { return lang_dirs[cur_lang]; }

void options_toggle_fps(void) {
    g_fps_capped = !g_fps_capped;
}

int options_stick_dpad(void) { return vita_menu_get_config()->stick_dpad; }
int options_stick_deadzone(void) { return vita_menu_get_config()->stick_deadzone; }
int options_fps_limit(void) { return vita_menu_get_config()->fps_limit; }
int options_vbuttons_visible(void) { return vita_menu_get_config()->vbuttons_visible; }
void options_toggle_vbuttons(void) { vita_menu_toggle_vbuttons(); }
uint32_t options_read_pad(const SceCtrlData *pad) { return vita_menu_read_pad(pad); }
SceGxmMultisampleMode options_msaa_mode(void) { return vita_menu_msaa_mode(); }

int options_menu_active(void) { return vita_menu_active(); }
void options_menu_open(void) { vita_menu_open(); }
int options_menu_update(uint32_t held, uint32_t pressed, const SceTouchData *touch) {
    return vita_menu_update(held, pressed, touch);
}
void options_menu_render(void) { vita_menu_render(); }
void options_menu_mark_stable(void) { vita_menu_mark_stable(); }
