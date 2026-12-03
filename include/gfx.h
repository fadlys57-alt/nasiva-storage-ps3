#ifndef PS3FM_GFX_H
#define PS3FM_GFX_H

#include <stdint.h>

#define SCREEN_W 1280
#define SCREEN_H 720

/* Warna ARGB8888 (0xAARRGGBB) */
#define COL_BG          0xFF0F172A
#define COL_PANEL       0xFF1E293B
#define COL_PANEL_ACT   0xFF24344D
#define COL_BORDER      0xFF334155
#define COL_ACCENT      0xFF3B82F6
#define COL_SUCCESS     0xFF22C55E
#define COL_WARN        0xFFF59E0B
#define COL_DANGER      0xFFEF4444
#define COL_TEXT        0xFFF8FAFC
#define COL_MUTED       0xFF94A3B8
#define COL_SELECT      0xFF1D4ED8
#define COL_MARKED      0xFFFACC15
#define COL_BAR_BG      0xFF0B1120

int  gfx_init(void);
void gfx_shutdown(void);
void gfx_clear(uint32_t color);
void gfx_rect(int x, int y, int w, int h, uint32_t color);
void gfx_rect_outline(int x, int y, int w, int h, int thickness, uint32_t color);
void gfx_text(int x, int y, const char *str, uint32_t color, int scale);
void gfx_progress_bar(int x, int y, int w, int h, int percent, uint32_t fill_color);
void gfx_flip(void);

#endif /* PS3FM_GFX_H */
