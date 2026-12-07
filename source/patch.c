/*
 * Copyright (C) 2023 Volodymyr Atamanenko
 *
 * This software may be modified and distributed under the terms
 * of the MIT license. See the LICENSE file for details.
 */

/**
 * @file  patch.c
 * @brief Patching some of the .so internal functions or bridging them to native
 *        for better compatibility.
 */

#include <kubridge.h>
#include <so_util/so_util.h>
#include "options.h"

extern so_module so_mod;

static int (*_getTouchState_fn)(void) = NULL;
static so_hook MMain_drawTouchButton_hook;
static so_hook GameUI_drawQuickSlot_hook;

static void MMain_drawTouchButton_patched(void *grp) {
    if (!options_vbuttons_visible()) {
        int st = _getTouchState_fn ? _getTouchState_fn() : 1;
        if (st != 6) /* preserve 0-9 numeric keypad if ever opened */
            return;
    }
    SO_CONTINUE(int, MMain_drawTouchButton_hook, grp);
}

static void GameUI_drawQuickSlot_patched(void *grp) {
    if (!options_vbuttons_visible())
        return;
    SO_CONTINUE(int, GameUI_drawQuickSlot_hook, grp);
}

void so_patch(void) {
    _getTouchState_fn = (int (*)(void))so_symbol(&so_mod, "_getTouchState");
    uintptr_t draw_btn = (uintptr_t)so_symbol(&so_mod, "MMain_drawTouchButton");
    if (draw_btn)
        MMain_drawTouchButton_hook = hook_addr(draw_btn, (uintptr_t)&MMain_drawTouchButton_patched);
    uintptr_t draw_qslot = (uintptr_t)so_symbol(&so_mod, "GameUI_drawQuickSlot");
    if (draw_qslot)
        GameUI_drawQuickSlot_hook = hook_addr(draw_qslot, (uintptr_t)&GameUI_drawQuickSlot_patched);
}
