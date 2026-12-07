/*
 * options.h
 *
 * Start+Select options menu (game paused): delegates to shared menu-extras-vita.
 */

#ifndef DESTINIA_OPTIONS_H
#define DESTINIA_OPTIONS_H

#include <stdint.h>
#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <vitaGL.h>

/** Remappable game actions, each one a virtual touch on the 400x240 screen. */
enum { ACT_ATTACK, ACT_SKILL1, ACT_SKILL2, ACT_SKILL3, ACT_SLOT1, ACT_SLOT2, ACT_COUNT };

extern int g_fps_capped; /**< 1 = cap at 30 FPS, 0 = engine's own sleepTime */

void options_init(void);
uint32_t options_binding(int action);
void options_action_pos(int action, int *x, int *y);
/** assets/ subdir with the translated files ("es"/"pt"), NULL = English. */
const char *options_lang_dir(void);
void options_toggle_fps(void);

int options_stick_dpad(void);
int options_stick_deadzone(void);
int options_fps_limit(void);
int options_vbuttons_visible(void);
void options_toggle_vbuttons(void);
uint32_t options_read_pad(const SceCtrlData *pad);
SceGxmMultisampleMode options_msaa_mode(void);

int options_menu_active(void);
void options_menu_open(void);
/** Feeds held/pressed buttons and front touch; returns 1 the frame it closes. */
int options_menu_update(uint32_t held, uint32_t pressed, const SceTouchData *touch);
/** Renders active post-process overlay, FPS counter, menu UI, or crash modal. */
void options_menu_render(void);
void options_menu_mark_stable(void);

#endif // DESTINIA_OPTIONS_H
