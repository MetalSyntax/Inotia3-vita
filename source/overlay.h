/*
 * @file  overlay.h
 * @brief Loader-drawn overlays (menu selector brackets, OSD toast) in 960x544
 *        device pixels, drawn right before gl_swap() with their own GL state.
 */
#ifndef INOTIA3_OVERLAY_H
#define INOTIA3_OVERLAY_H

#include <stdint.h>

void overlay_begin(void);
void overlay_end(void);
// Cyan corner brackets around [x0,x1]x[y0,y1] (between begin/end).
void overlay_brackets(float x0, float y0, float x1, float y1);
void overlay_brackets_color(float x0, float y0, float x1, float y1,
                            uint8_t r, uint8_t g, uint8_t b, uint8_t a,
                            uint8_t out_r, uint8_t out_g, uint8_t out_b, uint8_t out_a);
// Drawing helpers for in-game menus/counters (between begin/end).
void overlay_rect(float x, float y, float w, float h, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
void overlay_text(float x, float y, float scale, uint8_t r, uint8_t g, uint8_t b, uint8_t a, const char *s);

// Zenonia 4-style toast at the top of the screen, fades out after ~2s.
void osd_show(const char *msg);
void osd_draw(void);

// FPS counter top-left when setting_show_fps is enabled.
void overlay_draw_fps(void);

#endif
