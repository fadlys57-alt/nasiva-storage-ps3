#ifndef PS3FM_FS_OPS_H
#define PS3FM_FS_OPS_H

#include <stdint.h>
#include <stddef.h>

#define MAX_PATH_LEN    512
#define MAX_ENTRIES     1024
#define COPY_BUF_SIZE   (2 * 1024 * 1024) /* 2 MB buffer untuk kecepatan USB/HDD optimal */

typedef struct {
    char     name[256];
    uint64_t size;
    int      is_dir;
    int      selected;
} FileEntry;

typedef struct {
    char     src_path[MAX_PATH_LEN];
    char     dst_path[MAX_PATH_LEN];
    uint64_t file_size;
} CopyTask;

/*
 * State progres 64-bit (uint64_t) anti-overflow & anti-bug 100%:
 * - current_file_copied SELALU di-reset ke 0 setiap memulai file baru.
 * - total_copied diakumulasi di seluruh antrean.
 */
typedef struct {
    int      current_index;        /* Indeks file saat ini (1-based) */
    int      total_files;          /* Total file di antrean */
    char     current_name[256];    /* Nama file yang sedang disalin */

    uint64_t current_file_size;    /* Ukuran file saat ini (64-bit) */
    uint64_t current_file_copied;  /* Byte tersalin untuk file saat ini (di-reset tiap file!) */

    uint64_t total_bytes;          /* Total ukuran seluruh antrean (64-bit) */
    uint64_t total_copied;         /* Total byte tersalin di seluruh antrean (64-bit) */

    double   speed_mbps;           /* Kecepatan transfer MB/s */
    uint32_t eta_seconds;          /* Estimasi sisa waktu (detik) */
    int      cancelled;            /* 1 jika user menekan tombol O (Batal) */
} CopyProgress;

typedef void (*ProgressCallback)(const CopyProgress *prog, void *userdata);
typedef int  (*CancelCheckCallback)(void *userdata);

/* Perhitungan persentase 64-bit aman (tidak pernah overflow > 4GB) */
int  calc_percent_u64(uint64_t copied, uint64_t total);
void format_bytes_str(uint64_t bytes, char *out, size_t out_len);
void format_eta_str(uint32_t seconds, char *out, size_t out_len);

/* Operasi direktori & file PS3 (PSL1GHT sysFs) */
int  fs_list_dir(const char *path, FileEntry *entries, int max_entries);
int  fs_mkdir_p(const char *path);
int  fs_delete_recursive(const char *path);

/* Bangun antrean salin (mendukung multi-ISO & folder rekursif) */
int  fs_collect_copy_tasks(const char *src_path, const char *dst_path,
                           CopyTask *tasks, int *task_count, int max_tasks,
                           uint64_t *total_bytes_out);

/* Jalankan antrean salin dengan dual progress bar (per-file + total) */
int  fs_execute_copy_queue(const CopyTask *tasks, int task_count, uint64_t total_bytes,
                           ProgressCallback on_progress,
                           CancelCheckCallback check_cancel,
                           void *userdata);

#endif /* PS3FM_FS_OPS_H */
