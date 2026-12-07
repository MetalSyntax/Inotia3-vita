/*
 * @file  wr_touch.c
 * @brief See wr_touch.h. Faithful port of WrapperEventHandler.MultiTouchListener.
 */

#include "wr_touch.h"
#include "utils/utils.h"
#include "utils/logger.h"
#include "utils/settings.h"
#include "utils/remap_menu.h"
#include "overlay.h"

#include <psp2/touch.h>
#include <psp2/ctrl.h>
#include <vitaGL.h>
#include <so_util/so_util.h>

#include <stdlib.h>

extern so_module so_mod;

#define WR_MAX_HW_REPORTS 8

// Floor for wr_process_buttons()'s synthetic per-button ids (BUTTON_MAP's
// virtual_hw_id below) -- real SceTouchReport::id is an 8-bit hardware
// counter, so anything at/above this is guaranteed to never collide with one.
// wr_process_touch()'s own end-of-frame release loop uses this same floor to
// tell real hardware slots apart from virtual button slots (see the comment
// there for why that distinction matters).
#define WR_VIRTUAL_HW_ID_BASE 1000

// Vita's front touch panel reports in a fixed 1920x1088 coordinate space --
// exactly 2x the 960x544 panel resolution nativePreInit() reports to the
// .so (main.c's SCREEN_W/SCREEN_H) -- regardless of what's actually plugged
// in, so a flat /2 is always the right panel->screen scale (same constant
// Zenonia3-vita's loader/main.c uses for its own touch code).
#define TOUCH_PANEL_SCALE 2

// Per-slot state, mirroring WrapperEventHandler's prevPoint[]/dragTime[]
// arrays (Point[]/prevStatus[] are folded into slotHwId/active below).
static int slotHwId[WR_MAX_TOUCH_POINT];   // raw SceTouchReport::id occupying this slot, -1 = free
static int slotX[WR_MAX_TOUCH_POINT];      // last position sent to the engine (screen px)
static int slotY[WR_MAX_TOUCH_POINT];
static uint64_t slotDragTime[WR_MAX_TOUCH_POINT];

static int active_slot_count(void) {
    int n = 0;
    for (int i = 0; i < WR_MAX_TOUCH_POINT; i++) if (slotHwId[i] != -1) n++;
    return n;
}

static inline int makeword(int x, int y) {
    return ((x & 0xFFFF) << 16) | (y & 0xFFFF);
}

// --- D-pad menu-cursor navigation --------------------------------------------
//
// User request: navigate menus with the D-pad (X confirms) instead of only
// via the touchscreen. Investigation ruled out reviving the engine's own
// dormant CONTROL2_navigateKeyProc cursor system (out_ghidra.c ~19187,
// ~25384): its input queue (g_lnkInputQueue) is only ever fed by
// TOUCH_HandleCletEvent, which has ZERO callers anywhere in the decompile --
// that whole path is unreachable dead code in this build, and reviving it
// would mean reinstating an orphaned call site, materially riskier than this.
//
// Instead: `UI_listControl` (confirmed via `nm -D libgame.so`, a real exported
// data symbol, present in both 1-3-2 and 1-4-5) is a LIVE array of UICONTROL
// entries (44 bytes/0x2c stride) the engine itself populates for whichever
// screen currently has touchable widgets, and hit-tests by simple center-rect
// (confirmed by reading UICONTROLLIST_Event/UICONTROL_IsInEventArea,
// out_ghidra.c ~129838-129990). This reads that array to get REAL button
// coordinates (no guessing/hardcoding), and drives selection by synthesizing
// an ordinary DOWN+UP touch tap at the chosen entry's center through the SAME
// slot pool and native_event() path BUTTON_MAP already uses -- indistinguishable
// from a real finger tap to the engine, no internal function called directly.
//
// Activation is gated purely on `ui_list_count() > 0` -- NOT also on
// GAMESTATE_nState==3 as a first attempt did: that state number turned out
// not to correspond to the screens users actually call "the main menu"
// (D-pad did nothing there), and the live control count is the only signal
// that actually matters ("are there touchable widgets right now"), so the
// state check was a wrong, overly-restrictive assumption -- removed rather
// than guessing at the right state number without a way to verify it.
//
// Coverage caveat: some menu sub-screens (Shop/SkillEquip/SystemSetting, per
// TouchUIView_Touch<Screen> ad-hoc handlers) don't populate UI_listControl at
// all -- on those, ui_list_count() is 0 and this silently does nothing,
// leaving the D-pad's normal BUTTON_MAP behavior active there instead (see
// wr_process_buttons). Extending coverage to those screens would need
// per-screen hardcoded coordinates (same style as BUTTON_MAP), not attempted
// here.
#define UICTRL_LIST_OFF_COUNT   0xc
#define UICTRL_LIST_OFF_ENTRIES 0x10
#define UICTRL_ENTRY_STRIDE     0x2c
#define UICTRL_OFF_CENTER_X     0xc
#define UICTRL_OFF_CENTER_Y     0x10
#define UICTRL_OFF_WIDTH        0x14
#define UICTRL_OFF_HEIGHT       0x18
#define UICTRL_OFF_CLICK_CB     0x28

#define WR_MENU_CURSOR_VIRTUAL_HW_ID (WR_VIRTUAL_HW_ID_BASE + 100) // distinct from BUTTON_MAP's 0..11
#define PAUSE_MENU_RECT_COUNT 7
#define PAUSE_MENU_RECTS_OFFSET 0x0016d74c

static void *g_ui_list_control = NULL;  // &UI_listControl (a struct instance, not a pointer-to-struct)
// CIRCLE = back/close (wr_circle_back) -- engine globals, resolved in wr_touch_init.
static int16_t *g_state_nState;
static int32_t *g_gamestate_nState;
static uint8_t *g_popupmsg_bOn;
static int32_t *g_keyset_nData;
static int (*g_popupmsg_presskey)(int);
// handleCletEvent (out_ghidra.c ~25243) routes a touch to, in order: the
// POPUPMSG / NPC / choice / wipe-out popups, then UI_listControl only while
// IsIfreeEvent(), then per-GAMESTATE ad-hoc handlers (pause menu, shops...).
static uint8_t *g_npc_popup, *g_choice_popup, *g_wipe_popup;
static int (*g_is_ifree_event)(void);
static int (*g_sgl_get_screen_orient)(void);
static int (*g_sgl_get_screen_w)(void);
static int (*g_sgl_get_screen_h)(void);
static int (*g_sgl_get_device_w)(void);
static int (*g_sgl_get_device_h)(void);
static const int32_t *g_pause_menu_rects = NULL; // 7 x {x0, y0, x1, y1} in 480x320

enum {
    MENU_MODE_NONE = 0,
    MENU_MODE_UILIST = 1,
    MENU_MODE_PAUSE = 2,
};

static int g_menu_cursor_index = -1;
static int g_was_menu_mode = MENU_MODE_NONE;

static int popup_active(void) {
    return (g_popupmsg_bOn && *g_popupmsg_bOn) || (g_npc_popup && *g_npc_popup) ||
           (g_choice_popup && *g_choice_popup) || (g_wipe_popup && *g_wipe_popup);
}

static int ui_list_count(void) {
    if (!g_ui_list_control) return 0;
    return *(int32_t *) ((uint8_t *) g_ui_list_control + UICTRL_LIST_OFF_COUNT);
}

static uint8_t *ui_entry(int idx) {
    if (!g_ui_list_control) return NULL;
    uint8_t *entries = *(uint8_t **) ((uint8_t *) g_ui_list_control + UICTRL_LIST_OFF_ENTRIES);
    return entries ? entries + (size_t) idx * UICTRL_ENTRY_STRIDE : NULL;
}

static int ui_entry_clickable(int idx) {
    uint8_t *e = ui_entry(idx);
    return e && *(void **) (e + UICTRL_OFF_CLICK_CB) != NULL;
}

static void ui_entry_rect(int idx, int *cx, int *cy, int *w, int *h) {
    uint8_t *e = ui_entry(idx);
    *cx = e ? *(int32_t *) (e + UICTRL_OFF_CENTER_X) : 0;
    *cy = e ? *(int32_t *) (e + UICTRL_OFF_CENTER_Y) : 0;
    *w  = e ? *(int32_t *) (e + UICTRL_OFF_WIDTH)   : 0;
    *h  = e ? *(int32_t *) (e + UICTRL_OFF_HEIGHT)  : 0;
}

static int pause_menu_active(void) {
    return g_pause_menu_rects && g_state_nState && g_gamestate_nState &&
           *g_state_nState == 7 && *g_gamestate_nState == 3;
}

static int pause_entry_clickable(int idx) {
    if (!g_pause_menu_rects || idx < 0 || idx >= PAUSE_MENU_RECT_COUNT) return 0;
    const int32_t *r = &g_pause_menu_rects[idx * 4];
    return r[2] > r[0] && r[3] > r[1] &&
           r[0] >= -10 && r[1] >= -10 && r[2] <= 490 && r[3] <= 330;
}

static void pause_entry_rect(int idx, int *cx, int *cy, int *w, int *h) {
    const int32_t *r = &g_pause_menu_rects[idx * 4];
    *cx = (r[0] + r[2]) / 2;
    *cy = (r[1] + r[3]) / 2;
    *w  = r[2] - r[0];
    *h  = r[3] - r[1];
}

static int menu_entry_count(int mode) {
    if (mode == MENU_MODE_UILIST) return ui_list_count();
    if (mode == MENU_MODE_PAUSE)  return PAUSE_MENU_RECT_COUNT;
    return 0;
}

static int menu_entry_clickable(int mode, int idx) {
    if (mode == MENU_MODE_UILIST) return ui_entry_clickable(idx);
    if (mode == MENU_MODE_PAUSE)  return pause_entry_clickable(idx);
    return 0;
}

static void menu_entry_rect(int mode, int idx, int *cx, int *cy, int *w, int *h) {
    if (mode == MENU_MODE_UILIST) { ui_entry_rect(idx, cx, cy, w, h); return; }
    if (mode == MENU_MODE_PAUSE)  { pause_entry_rect(idx, cx, cy, w, h); return; }
    *cx = *cy = *w = *h = 0;
}

// Re-evaluates cursor validity/entry each call and returns the active menu mode
// (MENU_MODE_UILIST, MENU_MODE_PAUSE, or MENU_MODE_NONE).
static int wr_touch_menu_cursor_mode(void) {
    int mode = MENU_MODE_NONE;
    if (!popup_active()) {
        if (ui_list_count() > 0 && (!g_is_ifree_event || (g_is_ifree_event() & 0xff))) {
            mode = MENU_MODE_UILIST;
        } else if (pause_menu_active()) {
            mode = MENU_MODE_PAUSE;
        }
    }

    int count = menu_entry_count(mode);
    if (mode == MENU_MODE_NONE || count <= 0) {
        g_menu_cursor_index = -1;
        g_was_menu_mode = MENU_MODE_NONE;
        return MENU_MODE_NONE;
    }

    if (g_was_menu_mode != mode || g_menu_cursor_index < 0 ||
        g_menu_cursor_index >= count || !menu_entry_clickable(mode, g_menu_cursor_index)) {
        g_menu_cursor_index = -1;
        for (int i = 0; i < count; i++) {
            if (menu_entry_clickable(mode, i)) { g_menu_cursor_index = i; break; }
        }
    }
    g_was_menu_mode = mode;
    return (g_menu_cursor_index >= 0) ? mode : MENU_MODE_NONE;
}

// Inverse of SGL_ChangeOrientationPosition (libgame.so 0xbf108): maps logical
// 480x320 coordinates into raw device coordinates expected by handleCletEvent.
static void logical_to_device_pos(int lx, int ly, int *dx, int *dy) {
    int orient = g_sgl_get_screen_orient ? g_sgl_get_screen_orient() : 0;
    int scr_w  = g_sgl_get_screen_w ? g_sgl_get_screen_w() : 480;
    int scr_h  = g_sgl_get_screen_h ? g_sgl_get_screen_h() : 320;
    int dev_w  = g_sgl_get_device_w ? g_sgl_get_device_w() : 960;
    int dev_h  = g_sgl_get_device_h ? g_sgl_get_device_h() : 544;
    if (scr_w <= 0) scr_w = 480;
    if (scr_h <= 0) scr_h = 320;

    if (orient == 3) {
        *dy = dev_w - (lx * dev_w + scr_w / 2) / scr_w;
        *dx = (ly * dev_h + scr_h / 2) / scr_h;
    } else if (orient == 1) {
        *dy = (lx * dev_w + scr_w / 2) / scr_w;
        *dx = dev_h - (ly * dev_h + scr_h / 2) / scr_h;
    } else {
        *dx = (lx * dev_w + scr_w / 2) / scr_w;
        *dy = (ly * dev_h + scr_h / 2) / scr_h;
    }
}

// dir: 0=up, 1=down, 2=left, 3=right.
static int find_nearest_in_direction(int mode, int current_idx, int dir) {
    int cx, cy, cw, ch;
    menu_entry_rect(mode, current_idx, &cx, &cy, &cw, &ch);
    int best = -1;
    long best_score = -1;
    int count = menu_entry_count(mode);
    for (int i = 0; i < count; i++) {
        if (i == current_idx || !menu_entry_clickable(mode, i)) continue;
        int ex, ey, ew, eh;
        menu_entry_rect(mode, i, &ex, &ey, &ew, &eh);
        int dx = ex - cx, dy = ey - cy;
        int primary, secondary;
        switch (dir) {
            case 0: if (dy >= 0) continue; primary = -dy; secondary = dx; break;
            case 1: if (dy <= 0) continue; primary = dy;  secondary = dx; break;
            case 2: if (dx >= 0) continue; primary = -dx; secondary = dy; break;
            default: if (dx <= 0) continue; primary = dx; secondary = dy; break;
        }
        long score = (long) primary + (long) (secondary < 0 ? -secondary : secondary) * 2;
        if (best < 0 || score < best_score) { best = i; best_score = score; }
    }
    return best;
}

static void release_menu_confirm_slot(wr_native_event_fn native_event) {
    for (int s = 0; s < WR_MAX_TOUCH_POINT; s++) {
        if (slotHwId[s] == WR_MENU_CURSOR_VIRTUAL_HW_ID) {
            native_event(WR_TOUCH_UP, s + 1, makeword(slotX[s], slotY[s]), active_slot_count());
            slotHwId[s] = -1;
        }
    }
}

// Moves the selection (D-pad edges) and drives CROSS press/release across
// frames so the engine's press+release touch cycle always fires reliably.
static void wr_touch_process_menu_cursor(int mode, unsigned int now_buttons, unsigned int prev_buttons,
                                          wr_native_event_fn native_event) {
    int up    = (now_buttons & SCE_CTRL_UP)    && !(prev_buttons & SCE_CTRL_UP);
    int down  = (now_buttons & SCE_CTRL_DOWN)  && !(prev_buttons & SCE_CTRL_DOWN);
    int left  = (now_buttons & SCE_CTRL_LEFT)  && !(prev_buttons & SCE_CTRL_LEFT);
    int right = (now_buttons & SCE_CTRL_RIGHT) && !(prev_buttons & SCE_CTRL_RIGHT);
    int cross_now  = (now_buttons & SCE_CTRL_CROSS) != 0;
    int cross_prev = (prev_buttons & SCE_CTRL_CROSS) != 0;

    int dir = up ? 0 : down ? 1 : left ? 2 : right ? 3 : -1;
    if (dir >= 0) {
        int next = find_nearest_in_direction(mode, g_menu_cursor_index, dir);
        if (next >= 0) g_menu_cursor_index = next;
    }

    if (!cross_now) {
        release_menu_confirm_slot(native_event);
    } else if (!cross_prev && g_menu_cursor_index >= 0) {
        release_menu_confirm_slot(native_event);
        int cx, cy, w, h, dx, dy;
        menu_entry_rect(mode, g_menu_cursor_index, &cx, &cy, &w, &h);
        logical_to_device_pos(cx, cy, &dx, &dy);
        int slot = -1;
        for (int s = 0; s < WR_MAX_TOUCH_POINT; s++) if (slotHwId[s] == -1) { slot = s; break; }
        if (slot >= 0) {
            slotHwId[slot] = WR_MENU_CURSOR_VIRTUAL_HW_ID;
            slotX[slot] = dx;
            slotY[slot] = dy;
            native_event(WR_TOUCH_DOWN, slot + 1, makeword(dx, dy), active_slot_count());
        }
    }
}

// Call once per frame, right before gl_swap() -- draws corner brackets around
// the currently-selected control via overlay_begin()/overlay_end() (safe with
// vitaGL's 2-deep projection stack and GL_TEXTURE1): white in Main Menu /
// UI_listControl menus, Inotia HUD cyan/blue (#5FF0FF) in the Pause Menu.
void wr_touch_draw_menu_highlight(void) {
    int mode = wr_touch_menu_cursor_mode();
    if (mode == MENU_MODE_NONE) return;
    int cx, cy, w, h;
    menu_entry_rect(mode, g_menu_cursor_index, &cx, &cy, &w, &h);
    if (w <= 0) w = 40;
    if (h <= 0) h = 40;

    float x0 = (cx - w / 2.0f - 2.0f) * 2.0f;
    float x1 = (cx + w / 2.0f + 2.0f) * 2.0f;
    float y0 = (cy - h / 2.0f - 2.0f) * 1.7f;
    float y1 = (cy + h / 2.0f + 2.0f) * 1.7f;

    overlay_begin();
    if (mode == MENU_MODE_PAUSE) {
        overlay_brackets(x0, y0, x1, y1);
    } else {
        overlay_brackets_color(x0, y0, x1, y1, 255, 255, 255, 240, 20, 24, 32, 210);
    }
    overlay_end();
}

void wr_touch_init(void) {
    for (int i = 0; i < WR_MAX_TOUCH_POINT; i++) {
        slotHwId[i] = -1;
        slotX[i] = 0;
        slotY[i] = 0;
        slotDragTime[i] = 0;
    }
    // psvita-porting skill's input_handling.md: sceTouchPeek() always
    // reports reportNum == 0 until sampling is explicitly turned on.
    sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG); // read_pad()'s left stick

    g_ui_list_control = (void *) so_symbol(&so_mod, "UI_listControl");
    if (!g_ui_list_control) {
        l_warn("wr_touch_init: UI_listControl not found -- "
               "D-pad menu navigation disabled, touch/BUTTON_MAP unaffected");
    }
    g_state_nState          = (int16_t *) so_symbol(&so_mod, "STATE_nState");
    g_gamestate_nState      = (int32_t *) so_symbol(&so_mod, "GAMESTATE_nState");
    g_popupmsg_bOn          = (uint8_t *) so_symbol(&so_mod, "POPUPMSG_bOn");
    g_keyset_nData          = (int32_t *) so_symbol(&so_mod, "KEYSET_nData");
    g_popupmsg_presskey     = (void *) so_symbol(&so_mod, "POPUPMSG_PressKey");
    g_npc_popup             = (uint8_t *) so_symbol(&so_mod, "NPCPopup");
    g_choice_popup          = (uint8_t *) so_symbol(&so_mod, "isChoicePopupActive");
    g_wipe_popup            = (uint8_t *) so_symbol(&so_mod, "WipeOutPopup");
    g_is_ifree_event        = (void *) so_symbol(&so_mod, "IsIfreeEvent");
    g_sgl_get_screen_orient = (void *) so_symbol(&so_mod, "SGL_GetScreenOrientation");
    g_sgl_get_screen_w      = (void *) so_symbol(&so_mod, "SGL_GetScreenWidth");
    g_sgl_get_screen_h      = (void *) so_symbol(&so_mod, "SGL_GetScreenHeight");
    g_sgl_get_device_w      = (void *) so_symbol(&so_mod, "SGL_GetDeviceWidth");
    g_sgl_get_device_h      = (void *) so_symbol(&so_mod, "SGL_GetDeviceHeight");
    if (so_mod.text_base) {
        g_pause_menu_rects = (const int32_t *) ((uintptr_t) so_mod.text_base + PAUSE_MENU_RECTS_OFFSET);
    }
}

void wr_process_touch(wr_native_event_fn native_event) {
    SceTouchData touch;
    sceTouchPeek(SCE_TOUCH_PORT_FRONT, &touch, 1);

    int seen[WR_MAX_TOUCH_POINT] = {0};

    for (int r = 0; r < touch.reportNum && r < WR_MAX_HW_REPORTS; r++) {
        int hwId = touch.report[r].id;
        int x = touch.report[r].x / TOUCH_PANEL_SCALE;
        if (setting_aspect)
            x = (x - 27) * 960 / 906;
        int y = touch.report[r].y / TOUCH_PANEL_SCALE;
        if (x < 0) x = 0; else if (x > 960) x = 960;
        if (y < 0) y = 0; else if (y > 544) y = 544;

        int slot = -1;
        for (int s = 0; s < WR_MAX_TOUCH_POINT; s++) {
            if (slotHwId[s] == hwId) { slot = s; break; }
        }

        if (slot == -1) {
            // New finger -- ACTION_DOWN/POINTER_DOWN (case 0/5).
            for (int s = 0; s < WR_MAX_TOUCH_POINT; s++) {
                if (slotHwId[s] == -1) { slot = s; break; }
            }
            if (slot == -1) continue; // more than 5 simultaneous touches -- drop, matches MAX_TOUCH_POINT

            slotHwId[slot] = hwId;
            slotX[slot] = x;
            slotY[slot] = y;
            slotDragTime[slot] = 0;
            seen[slot] = 1;

            int touchCount = active_slot_count();
            native_event(WR_TOUCH_DOWN, slot + 1, makeword(x, y), touchCount);
            continue;
        }

        seen[slot] = 1;

        // Already-tracked finger -- ACTION_MOVE (case 2), gated by the same
        // 40ms + >2px drag threshold WrapperEventHandler applies before
        // forwarding a move (avoids flooding the engine with sub-pixel jitter).
        uint64_t now = current_timestamp_ms();
        int dx = x - slotX[slot];
        int dy = y - slotY[slot];
        if (now - slotDragTime[slot] > 40 && (abs(dx) > 2 || abs(dy) > 2)) {
            slotDragTime[slot] = now;
            slotX[slot] = x;
            slotY[slot] = y;
            native_event(WR_TOUCH_DRAG, slot + 1, makeword(x, y), active_slot_count());
        }
    }

    // Any slot that was active but didn't show up in this frame's reports
    // lifted -- ACTION_UP/POINTER_UP (case 1/6). touchCount is reported
    // *before* freeing the slot, matching WrapperEventHandler (decrements
    // PointerCountInGame only after queuing the release event).
    //
    // Slots occupied by wr_process_buttons()'s virtual button ids
    // (slotHwId >= WR_VIRTUAL_HW_ID_BASE) must be skipped here: they never
    // appear in touch.report (this is real sceTouchPeek() hardware data, a
    // button press never shows up in it), so without this guard every held
    // button got force-released the very next frame after its DOWN -- a
    // physical button could never register as "still held", only ever as a
    // single tap, regardless of how long it was actually pressed. Those
    // slots are exclusively owned and released by wr_process_buttons()'s own
    // press/release transition logic below.
    for (int s = 0; s < WR_MAX_TOUCH_POINT; s++) {
        if (slotHwId[s] != -1 && slotHwId[s] < WR_VIRTUAL_HW_ID_BASE && !seen[s]) {
            int touchCount = active_slot_count();
            native_event(WR_TOUCH_UP, s + 1, makeword(slotX[s], slotY[s]), touchCount);
            slotHwId[s] = -1;
        }
    }
}

// --- Physical-button-to-touch mapping ---------------------------------------
// This game's on-screen controls (movement d-pad + a tightly packed cluster
// of attack/skill/item circles, all quite small) are awkward to hit
// precisely on a handheld's actual touchscreen -- mapping the Vita's real
// buttons to synthetic touches at those same fixed screen coordinates makes
// the game fully playable without ever touching the panel.
//
// Corrida 76: the coordinates below were originally measured off a
// reference screenshot of the Android APK (960x640) and edge-anchor
// converted to this port's 960x544 canvas -- reasonable in principle, but
// the user reported physical D-Pad UP doing nothing (confirmed: every other
// direction worked), and provided a REAL screenshot taken directly from
// this port running on actual hardware
// (2026-08-11-184634.jpg, confirmed via `sips` to be exactly 960x544, this
// port's own native canvas -- no scaling/conversion needed at all, unlike
// the old reference image). Brightness-centroid measurement (Python/PIL)
// directly against that screenshot found the ENTIRE bottom-anchored
// cluster (d-pad, attack, skills, items) sitting measurably lower on
// screen than the old reference-derived values assumed -- and the
// top-anchored pause button sitting measurably higher -- with the error
// growing the further an element sits from its anchor edge (UP, the
// tallest element in the d-pad, had the single largest miss at ~47px;
// items already close to the bottom edge were only off by single-digit
// pixels and needed no correction). This matches the reported symptom
// exactly: UP's old y=294 missed the real up-arrow's hit region entirely,
// while LEFT/RIGHT/DOWN's smaller misses (18-28px) still landed inside
// their targets by luck. Re-measured coordinates below (UP/DOWN/LEFT/
// RIGHT/START/CROSS/CIRCLE/SQUARE/TRIANGLE) come directly from that
// screenshot; LTRIGGER/RTRIGGER/SELECT measured within single digits of
// their existing values (near the bottom edge, low accumulated error) and
// were left unchanged. CIRCLE/SQUARE/TRIANGLE's real on-screen slots were
// all unequipped/empty in the screenshot (no skill/item icon lit) --
// matched to their existing SCE_CTRL_* assignment by closest X coordinate
// (X isn't affected by the vertical edge-anchor error at all, so it's the
// more reliable signal for telling the 3 otherwise-identical empty circles
// apart) rather than by icon appearance.
typedef struct {
    unsigned int button;   // one SCE_CTRL_* bit
    int x, y;               // target screen coordinate, 960x544 space
    int virtual_hw_id;      // fake SceTouchReport::id -- must never collide
                             // with a real one (an 8-bit hardware counter),
                             // and must stay >= WR_VIRTUAL_HW_ID_BASE so
                             // wr_process_touch() knows to leave it alone
} wr_button_map_t;

static const wr_button_map_t BUTTON_MAP[] = {
    // Movement d-pad (left side of screen).
    { SCE_CTRL_UP,        140, 341, WR_VIRTUAL_HW_ID_BASE + 0 },
    { SCE_CTRL_DOWN,       145, 507, WR_VIRTUAL_HW_ID_BASE + 1 },
    { SCE_CTRL_LEFT,        42, 417, WR_VIRTUAL_HW_ID_BASE + 2 },
    { SCE_CTRL_RIGHT,      245, 417, WR_VIRTUAL_HW_ID_BASE + 3 },
    // Main attack (the large reticle circle, bottom-right corner).
    { SCE_CTRL_CROSS,      880, 470, WR_VIRTUAL_HW_ID_BASE + 4 },
    // Skill circles (top-right cluster: gold cross icon, dark/spiky icon).
    { SCE_CTRL_CIRCLE,     917, 365, WR_VIRTUAL_HW_ID_BASE + 5 },
    { SCE_CTRL_SQUARE,     757, 427, WR_VIRTUAL_HW_ID_BASE + 6 },
    // Item/shield circle (the diamond icon, above the main attack button).
    { SCE_CTRL_TRIANGLE,   827, 365, WR_VIRTUAL_HW_ID_BASE + 7 },
    // Item quick-slots (bottom row: potion, then two more slots).
    { SCE_CTRL_LTRIGGER,   540, 499, WR_VIRTUAL_HW_ID_BASE + 8 },
    { SCE_CTRL_RTRIGGER,   640, 499, WR_VIRTUAL_HW_ID_BASE + 9 },
    { SCE_CTRL_SELECT,     735, 499, WR_VIRTUAL_HW_ID_BASE + 10 },
    // Pause (top-left, below the party portraits).
    { SCE_CTRL_START,       42, 272, WR_VIRTUAL_HW_ID_BASE + 11 },
};
#define WR_BUTTON_MAP_COUNT (sizeof(BUTTON_MAP) / sizeof(BUTTON_MAP[0]))

static unsigned int g_prev_buttons = 0;

// Every physical button already drives some BUTTON_MAP tap, so this hotkey
// chord unavoidably overlaps some of them -- detected on the exact frame all
// three buttons first become simultaneously held, and consumed (skipped in
// the normal per-BUTTON_MAP dispatch below) so the chord itself doesn't also
// fire a spurious in-game tap.
#define REMAP_MENU_CHORD_MASK (SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER | SCE_CTRL_SELECT)

// L+R together, WITHOUT SELECT, toggles hiding the on-screen touch-control
// graphics (D-pad art + attack/skill/item circle cluster the game draws
// every frame) -- a purely visual toggle, see patch.c's VP_Draw*-family
// hooks (the only code that reads g_touch_ui_hidden, via wr_touch_ui_hidden()
// below). Deliberately excludes SELECT so this can never fire on the same
// frame as REMAP_MENU_CHORD_MASK above (checked first, and returns before
// this is ever reached on that frame); requiring SELECT to be UP here too
// means holding L+R while SELECT joins in later never double-fires this
// chord either. LTRIGGER/RTRIGGER are ALSO each individually mapped to an
// item quick-slot tap in BUTTON_MAP -- consumed_mask below suppresses just
// those two for the frame the chord fires, same as REMAP_MENU_CHORD_MASK's
// own comment describes, so toggling never ALSO fires a spurious item tap.
#define TOGGLE_TOUCH_UI_CHORD_MASK (SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER)
// START+SELECT opens the unified options menu (remap_menu_run, remap_menu.c).
#define FPS_CHORD_MASK (SCE_CTRL_START | SCE_CTRL_SELECT)

int wr_touch_ui_hidden(void) {
    return setting_hud_hidden;
}

// CIRCLE = back/close. Uses the engine's own Android BACK: nativeEvent(2, 4 /*KEYCODE_BACK*/)
// -> handleKeyEvent (out_ghidra.c ~25042), which closes in-game menus (STATE 7, GAMESTATE 3..12)
// but opens the quit Yes/No in the field (GAMESTATE 2) / title (STATE 5) -- skipped there -- and
// is ignored while a POPUPMSG box is up, which we cancel the way the engine does (KEYSET_nData[18]).
static void wr_circle_back(wr_native_event_fn native_event) {
    if (!g_state_nState || !g_gamestate_nState || !g_popupmsg_bOn || !g_keyset_nData || !g_popupmsg_presskey) return;
    if (*g_popupmsg_bOn) { g_popupmsg_presskey(g_keyset_nData[18]); return; }
    if (*g_state_nState == 5) return;
    if (*g_state_nState == 7 && (*g_gamestate_nState < 3 || *g_gamestate_nState > 12)) return;
    native_event(2, 4, -1, -1); // CS_KEY_PRESSEVENT
    native_event(3, 4, -1, -1); // CS_KEY_RELEASEEVENT
}

// Sends UP for every slot held by a physical button. A slot that never gets
// its UP stays "pressed" in the engine forever: dialogue taps stop advancing,
// drags become multi-touch, and once all slots leak no input works at all.
static void release_virtual_slots(wr_native_event_fn native_event) {
    for (int s = 0; s < WR_MAX_TOUCH_POINT; s++) {
        if (slotHwId[s] >= WR_VIRTUAL_HW_ID_BASE) {
            native_event(WR_TOUCH_UP, s + 1, makeword(slotX[s], slotY[s]), active_slot_count());
            slotHwId[s] = -1;
        }
    }
}

// Left stick -> D-pad bits (same deadzone idea as the Zenonia ports).
static unsigned int read_pad(void) {
    SceCtrlData pad;
    sceCtrlPeekBufferPositive(0, &pad, 1);
    unsigned int b = pad.buttons;
    if (pad.lx < 128 - 64) b |= SCE_CTRL_LEFT;
    else if (pad.lx > 128 + 64) b |= SCE_CTRL_RIGHT;
    if (pad.ly < 128 - 64) b |= SCE_CTRL_UP;
    else if (pad.ly > 128 + 64) b |= SCE_CTRL_DOWN;
    return b;
}

void wr_process_buttons(wr_native_event_fn native_event) {
    if (remap_menu_crash_modal_active()) {
        release_virtual_slots(native_event);
        remap_menu_run_modal();
        g_prev_buttons = read_pad();
        return;
    }

    unsigned int buttons = read_pad();

    unsigned int consumed_mask = 0;

    int remap = (buttons & REMAP_MENU_CHORD_MASK) == REMAP_MENU_CHORD_MASK &&
                (g_prev_buttons & REMAP_MENU_CHORD_MASK) != REMAP_MENU_CHORD_MASK;
    int fps = (buttons & FPS_CHORD_MASK) == FPS_CHORD_MASK &&
              (g_prev_buttons & FPS_CHORD_MASK) != FPS_CHORD_MASK;
    if (remap || fps) {
        release_virtual_slots(native_event);
        remap_menu_run(); // blocks (own gl_swap() loop) until the menu closes
        g_prev_buttons = read_pad(); // re-sync so held chord buttons don't fire taps
        return; // skip this frame's normal dispatch; next frame resumes as usual
    }

    // L+R without SELECT -- toggle hiding the on-screen touch-control
    // graphics (see TOGGLE_TOUCH_UI_CHORD_MASK above).
    if ((buttons & TOGGLE_TOUCH_UI_CHORD_MASK) == TOGGLE_TOUCH_UI_CHORD_MASK &&
        (buttons & SCE_CTRL_SELECT) == 0 &&
        (g_prev_buttons & TOGGLE_TOUCH_UI_CHORD_MASK) != TOGGLE_TOUCH_UI_CHORD_MASK) {
        setting_hud_hidden = !setting_hud_hidden;
        settings_save();
        osd_show(setting_hud_hidden ? "TOUCH CONTROLS: HIDDEN" : "TOUCH CONTROLS: SHOWN");
        consumed_mask |= TOGGLE_TOUCH_UI_CHORD_MASK;
    }

    if ((buttons & SCE_CTRL_CIRCLE) && !(g_prev_buttons & SCE_CTRL_CIRCLE))
        wr_circle_back(native_event);
    consumed_mask |= SCE_CTRL_CIRCLE; // CIRCLE is back-only, never a BUTTON_MAP tap

    int menu_mode = wr_touch_menu_cursor_mode();
    int in_menu_cursor_mode = (menu_mode != MENU_MODE_NONE);
    if (!in_menu_cursor_mode) {
        release_menu_confirm_slot(native_event);
    }

    for (size_t i = 0; i < WR_BUTTON_MAP_COUNT; i++) {
        const wr_button_map_t *m = &BUTTON_MAP[i];
        // setting_button_remap[i] == 0 means "use the compiled default";
        // m->button itself always identifies the ACTION slot (unaffected by
        // remapping), used below to tell movement/confirm apart regardless
        // of which physical button currently triggers them.
        unsigned int mapped_button = setting_button_remap[i] != 0 ? setting_button_remap[i] : m->button;

        // In menus the D-pad/X drive the selector, and the field
        // HUD taps (fixed coordinates) would only hit random menu items.
        int blocked = (mapped_button & consumed_mask) || in_menu_cursor_mode;

        int held = -1;
        for (int s = 0; s < WR_MAX_TOUCH_POINT; s++)
            if (slotHwId[s] == m->virtual_hw_id) { held = s; break; }
        int now = !blocked && (buttons & mapped_button) != 0;
        int before = (g_prev_buttons & mapped_button) != 0;

        // Release is level-based: a held slot is freed whenever its button is
        // up OR blocked (e.g. a dialogue opened menu-cursor mode while the
        // D-pad was held). Edge-only release used to leak the slot forever.
        if (held >= 0 && !now) {
            native_event(WR_TOUCH_UP, held + 1, makeword(slotX[held], slotY[held]), active_slot_count());
            slotHwId[held] = -1;
            continue;
        }
        if (!now || before || held >= 0) continue; // press only on a fresh edge

        {
            // Press -- ACTION_DOWN, same slot pool wr_process_touch() uses.
            int slot = -1;
            for (int s = 0; s < WR_MAX_TOUCH_POINT; s++) {
                if (slotHwId[s] == -1) { slot = s; break; }
            }
            if (slot == -1) {
                l_warn("wr_process_buttons: all %d touch slots busy -- dropping button 0x%x",
                       WR_MAX_TOUCH_POINT, mapped_button);
                continue;
            }
            slotHwId[slot] = m->virtual_hw_id;
            slotX[slot] = m->x;
            slotY[slot] = m->y;
            slotDragTime[slot] = 0;
            native_event(WR_TOUCH_DOWN, slot + 1, makeword(m->x, m->y), active_slot_count());
        }
    }

    if (in_menu_cursor_mode) {
        wr_touch_process_menu_cursor(menu_mode, buttons, g_prev_buttons, native_event);
    }

    g_prev_buttons = buttons;
}
