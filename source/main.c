#include "gfx.h"
#include "fs_ops.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <io/pad.h>
#include <sysutil/sysutil.h>

#define MAX_TASKS 4096
#define VISIBLE_ROWS 21

typedef struct {
    char      path[MAX_PATH_LEN];
    FileEntry entries[MAX_ENTRIES];
    int       count;
    int       cursor;
    int       scroll;
} Panel;

static volatile int g_running = 1;
static Panel g_panels[2];
static int   g_active = 0;
static char  g_status_msg[256] = "Siap. [Kotak]=Tandai Multi-ISO  [Segitiga]=Salin ke Panel Sebelah  [L1/R1]=Ganti Panel";

static void sysutil_cb(u64 status, u64 param, void *userdata) {
    (void)param;
    (void)userdata;
    if (status == SYSUTIL_EXIT_GAME) {
        g_running = 0;
    }
}

static void panel_reload(Panel *p) {
    p->count = fs_list_dir(p->path, p->entries, MAX_ENTRIES);
    if (p->cursor >= p->count) p->cursor = p->count > 0 ? p->count - 1 : 0;
    if (p->cursor < 0) p->cursor = 0;
    p->scroll = 0;
}

static void panel_enter_dir(Panel *p) {
    if (p->count == 0) return;
    FileEntry *e = &p->entries[p->cursor];
    if (!e->is_dir) return;

    char next[MAX_PATH_LEN];
    if (strcmp(p->path, "/") == 0) {
        snprintf(next, sizeof(next), "/%s", e->name);
    } else {
        snprintf(next, sizeof(next), "%s/%s", p->path, e->name);
    }
    strncpy(p->path, next, sizeof(p->path) - 1);
    p->path[sizeof(p->path) - 1] = '\0';
    p->cursor = 0;
    panel_reload(p);
}

static void panel_go_up(Panel *p) {
    if (strcmp(p->path, "/") == 0) return;
    char *slash = strrchr(p->path, '/');
    if (!slash || slash == p->path) {
        strcpy(p->path, "/");
    } else {
        *slash = '\0';
    }
    p->cursor = 0;
    panel_reload(p);
}

static void draw_panel(const Panel *p, int x, int y, int w, int h, int is_active, const char *label) {
    gfx_rect(x, y, w, h, is_active ? COL_PANEL_ACT : COL_PANEL);
    gfx_rect_outline(x, y, w, h, 2, is_active ? COL_ACCENT : COL_BORDER);

    /* Header panel */
    gfx_rect(x + 2, y + 2, w - 4, 34, is_active ? COL_ACCENT : COL_BORDER);
    char hdr[320];
    snprintf(hdr, sizeof(hdr), "%s: %.55s", label, p->path);
    gfx_text(x + 12, y + 11, hdr, COL_TEXT, 1);

    int list_y = y + 44;
    int row_h  = 24;

    if (p->count == 0) {
        gfx_text(x + 16, list_y + 10, "(Folder kosong / device belum terbaca)", COL_MUTED, 1);
        return;
    }

    for (int i = 0; i < VISIBLE_ROWS; i++) {
        int idx = p->scroll + i;
        if (idx >= p->count) break;

        const FileEntry *e = &p->entries[idx];
        int ry = list_y + i * row_h;

        if (is_active && idx == p->cursor) {
            gfx_rect(x + 6, ry - 2, w - 12, row_h - 2, COL_SELECT);
        }

        uint32_t col = e->selected ? COL_MARKED : (e->is_dir ? COL_TEXT : COL_MUTED);
        if (is_active && idx == p->cursor) col = e->selected ? COL_MARKED : COL_TEXT;

        char line[128];
        char sz[32];
        if (e->is_dir) {
            snprintf(sz, sizeof(sz), "<DIR>");
        } else {
            format_bytes_str(e->size, sz, sizeof(sz));
        }

        snprintf(line, sizeof(line), "%c %-42.42s %11s",
                 e->selected ? '*' : ' ', e->name, sz);
        gfx_text(x + 12, ry + 4, line, col, 1);
    }
}

static void draw_main_screen(void) {
    gfx_clear(COL_BG);

    /* Header atas */
    gfx_rect(0, 0, SCREEN_W, 56, COL_PANEL);
    gfx_rect(0, 54, SCREEN_W, 2, COL_ACCENT);
    gfx_text(24, 16, "NASIVA STORAGE", COL_TEXT, 2);
    gfx_text(1000, 20, "nasivabekasi.com", COL_ACCENT, 2);

    /* Dua panel kiri & kanan */
    draw_panel(&g_panels[0], 24,  70, 608, 566, g_active == 0, "KIRI");
    draw_panel(&g_panels[1], 648, 70, 608, 566, g_active == 1, "KANAN");

    /* Footer status & tombol */
    gfx_rect(24, 648, SCREEN_W - 48, 56, COL_PANEL);
    gfx_rect_outline(24, 648, SCREEN_W - 48, 56, 1, COL_BORDER);
    gfx_text(38, 658, g_status_msg, COL_SUCCESS, 1);
    gfx_text(38, 680, "[X] Buka  [O] Kembali  [Kotak] Tandai  [Segitiga] Copy  [R2] Hapus  [L1/R1] Panel  [START] Keluar", COL_MUTED, 1);
}

static void render_copy_overlay(const CopyProgress *prog, void *userdata) {
    (void)userdata;
    sysUtilCheckCallback();
    draw_main_screen();

    int ox = 220, oy = 180, ow = 840, oh = 340;
    gfx_rect(ox, oy, ow, oh, COL_PANEL);
    gfx_rect_outline(ox, oy, ow, oh, 3, COL_ACCENT);

    gfx_rect(ox + 3, oy + 3, ow - 6, 44, COL_ACCENT);
    char title[128];
    snprintf(title, sizeof(title), "NASIVA STORAGE - SALIN (%d / %d)", prog->current_index, prog->total_files);
    gfx_text(ox + 20, oy + 14, title, COL_TEXT, 2);

    /* Bar 1: Progress File Saat Ini (selalu di-reset 0% tiap file baru) */
    int file_pct = calc_percent_u64(prog->current_file_copied, prog->current_file_size);
    char s_cur[32], s_fsize[32], line1[256];
    format_bytes_str(prog->current_file_copied, s_cur, sizeof(s_cur));
    format_bytes_str(prog->current_file_size, s_fsize, sizeof(s_fsize));

    snprintf(line1, sizeof(line1), "File Aktif: %.58s", prog->current_name);
    gfx_text(ox + 24, oy + 68, line1, COL_TEXT, 1);

    snprintf(line1, sizeof(line1), "Progres File: %3d%%  (%s / %s)", file_pct, s_cur, s_fsize);
    gfx_text(ox + 24, oy + 92, line1, COL_SUCCESS, 1);
    gfx_progress_bar(ox + 24, oy + 112, ow - 48, 28, file_pct, COL_SUCCESS);

    /* Bar 2: Progress Total Seluruh Antrean */
    int tot_pct = calc_percent_u64(prog->total_copied, prog->total_bytes);
    char s_tc[32], s_tt[32], line2[256];
    format_bytes_str(prog->total_copied, s_tc, sizeof(s_tc));
    format_bytes_str(prog->total_bytes, s_tt, sizeof(s_tt));

    snprintf(line2, sizeof(line2), "Progres Total: %3d%%  (%s / %s)", tot_pct, s_tc, s_tt);
    gfx_text(ox + 24, oy + 162, line2, COL_ACCENT, 1);
    gfx_progress_bar(ox + 24, oy + 182, ow - 48, 28, tot_pct, COL_ACCENT);

    /* Info kecepatan & ETA */
    char eta_str[32], stats[160];
    format_eta_str(prog->eta_seconds, eta_str, sizeof(eta_str));
    snprintf(stats, sizeof(stats), "Kecepatan: %.2f MB/s   |   Estimasi Sisa: %s",
             prog->speed_mbps, eta_str);
    gfx_text(ox + 24, oy + 234, stats, COL_TEXT, 2);

    gfx_text(ox + 24, oy + 292, "Tekan [O] untuk batal dengan aman", COL_WARN, 1);
    gfx_text(ox + ow - 160, oy + 292, "nasivabekasi.com", COL_MUTED, 1);
    gfx_flip();
}

static int check_pad_cancel(void *userdata) {
    (void)userdata;
    padInfo padinfo;
    padData paddata;
    ioPadGetInfo(&padinfo);
    if (padinfo.status[0]) {
        ioPadGetData(0, &paddata);
        if (paddata.BTN_CIRCLE) return 1;
    }
    return !g_running;
}

static void start_copy_action(void) {
    Panel *src = &g_panels[g_active];
    Panel *dst = &g_panels[g_active ^ 1];

    if (strcmp(src->path, "/") == 0 || strcmp(dst->path, "/") == 0) {
        snprintf(g_status_msg, sizeof(g_status_msg), "Buka folder sumber & tujuan dulu (bukan root /).");
        return;
    }
    if (src->count == 0) return;

    CopyTask *tasks = (CopyTask *)calloc(MAX_TASKS, sizeof(CopyTask));
    if (!tasks) return;

    int task_count = 0;
    uint64_t total_bytes = 0;
    int any_selected = 0;

    for (int i = 0; i < src->count; i++) {
        if (src->entries[i].selected) {
            any_selected = 1;
            break;
        }
    }

    for (int i = 0; i < src->count; i++) {
        if (any_selected ? src->entries[i].selected : (i == src->cursor)) {
            char sp[MAX_PATH_LEN], dp[MAX_PATH_LEN];
            snprintf(sp, sizeof(sp), "%s/%s", src->path, src->entries[i].name);
            snprintf(dp, sizeof(dp), "%s/%s", dst->path, src->entries[i].name);
            fs_collect_copy_tasks(sp, dp, tasks, &task_count, MAX_TASKS, &total_bytes);
            src->entries[i].selected = 0;
        }
    }

    if (task_count == 0) {
        snprintf(g_status_msg, sizeof(g_status_msg), "Tidak ada file yang ditemukan untuk disalin.");
        free(tasks);
        return;
    }

    int rc = fs_execute_copy_queue(tasks, task_count, total_bytes,
                                   render_copy_overlay, check_pad_cancel, NULL);
    free(tasks);

    if (rc == 0) {
        char sz[32];
        format_bytes_str(total_bytes, sz, sizeof(sz));
        snprintf(g_status_msg, sizeof(g_status_msg), "Selesai! %d file (%s) berhasil disalin ke %s",
                 task_count, sz, dst->path);
    } else if (rc == 1) {
        snprintf(g_status_msg, sizeof(g_status_msg), "Penyalinan dibatalkan oleh pengguna.");
    } else {
        snprintf(g_status_msg, sizeof(g_status_msg), "Gagal menyalin (kode error %d). Cek ruang kosong HDD.", rc);
    }

    panel_reload(dst);
}

int main(int argc, char *argv[]) {
    (void)argc;
    (void)argv;

    sysUtilRegisterCallback(0, sysutil_cb, NULL);
    ioPadInit(7);
    if (gfx_init() != 0) {
        return 1;
    }

    strcpy(g_panels[0].path, "/");
    strcpy(g_panels[1].path, "/dev_hdd0");
    panel_reload(&g_panels[0]);
    panel_reload(&g_panels[1]);

    padInfo padinfo;
    padData paddata;
    uint32_t prev_btn = 0;

    while (g_running) {
        sysUtilCheckCallback();
        ioPadGetInfo(&padinfo);

        if (padinfo.status[0]) {
            ioPadGetData(0, &paddata);
            uint32_t btn = 0;
            if (paddata.BTN_UP)       btn |= (1 << 0);
            if (paddata.BTN_DOWN)     btn |= (1 << 1);
            if (paddata.BTN_CROSS)    btn |= (1 << 2);
            if (paddata.BTN_CIRCLE)   btn |= (1 << 3);
            if (paddata.BTN_SQUARE)   btn |= (1 << 4);
            if (paddata.BTN_TRIANGLE) btn |= (1 << 5);
            if (paddata.BTN_L1)       btn |= (1 << 6);
            if (paddata.BTN_R1)       btn |= (1 << 7);
            if (paddata.BTN_R2)       btn |= (1 << 8);
            if (paddata.BTN_START)    btn |= (1 << 9);

            uint32_t pressed = btn & ~prev_btn;
            prev_btn = btn;

            Panel *p = &g_panels[g_active];

            if (pressed & (1 << 0)) { /* UP */
                if (p->cursor > 0) p->cursor--;
                if (p->cursor < p->scroll) p->scroll = p->cursor;
            }
            if (pressed & (1 << 1)) { /* DOWN */
                if (p->cursor + 1 < p->count) p->cursor++;
                if (p->cursor >= p->scroll + VISIBLE_ROWS) p->scroll = p->cursor - VISIBLE_ROWS + 1;
            }
            if (pressed & (1 << 2)) panel_enter_dir(p); /* CROSS */
            if (pressed & (1 << 3)) panel_go_up(p);     /* CIRCLE */
            if (pressed & (1 << 4)) {                   /* SQUARE: Toggle multi-select */
                if (p->count > 0 && strcmp(p->path, "/") != 0) {
                    p->entries[p->cursor].selected ^= 1;
                    if (p->cursor + 1 < p->count) p->cursor++;
                    if (p->cursor >= p->scroll + VISIBLE_ROWS) p->scroll = p->cursor - VISIBLE_ROWS + 1;
                }
            }
            if (pressed & (1 << 5)) start_copy_action(); /* TRIANGLE: Copy */
            if (pressed & (1 << 6)) g_active = 0;        /* L1 */
            if (pressed & (1 << 7)) g_active = 1;        /* R1 */
            if (pressed & (1 << 8)) {                    /* R2: Delete */
                if (p->count > 0 && strcmp(p->path, "/") != 0) {
                    char target[MAX_PATH_LEN];
                    snprintf(target, sizeof(target), "%s/%s", p->path, p->entries[p->cursor].name);
                    fs_delete_recursive(target);
                    snprintf(g_status_msg, sizeof(g_status_msg), "Dihapus: %s", p->entries[p->cursor].name);
                    panel_reload(p);
                }
            }
            if (pressed & (1 << 9)) g_running = 0;       /* START */
        }

        draw_main_screen();
        gfx_flip();
        usleep(16000);
    }

    gfx_shutdown();
    ioPadEnd();
    return 0;
}
