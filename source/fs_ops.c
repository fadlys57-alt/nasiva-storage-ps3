#include "fs_ops.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifndef HOST_TEST
#include <sys/file.h>
#include <sys/systime.h>
#endif

int calc_percent_u64(uint64_t copied, uint64_t total) {
    if (total == 0) return 100;
    if (copied >= total) return 100;
    /* Gunakan 64-bit atau floating point ganda agar tidak pernah overflow pada ISO > 4 GB */
    double pct = ((double)copied * 100.0) / (double)total;
    int ipct = (int)pct;
    if (ipct < 0) ipct = 0;
    if (ipct > 100) ipct = 100;
    return ipct;
}

void format_bytes_str(uint64_t bytes, char *out, size_t out_len) {
    const char *units[] = {"B", "KB", "MB", "GB", "TB"};
    double val = (double)bytes;
    int u = 0;
    while (val >= 1024.0 && u < 4) {
        val /= 1024.0;
        u++;
    }
    if (u == 0) {
        snprintf(out, out_len, "%llu B", (unsigned long long)bytes);
    } else {
        snprintf(out, out_len, "%.2f %s", val, units[u]);
    }
}

void format_eta_str(uint32_t seconds, char *out, size_t out_len) {
    if (seconds == 0 || seconds > 86400 * 7) {
        snprintf(out, out_len, "--:--");
        return;
    }
    uint32_t h = seconds / 3600;
    uint32_t m = (seconds % 3600) / 60;
    uint32_t s = seconds % 60;
    if (h > 0) {
        snprintf(out, out_len, "%uh %02um %02us", h, m, s);
    } else {
        snprintf(out, out_len, "%02um %02us", m, s);
    }
}

#ifndef HOST_TEST

static double get_time_sec(void) {
    uint64_t sec = 0, nsec = 0;
    sysGetCurrentTime(&sec, &nsec);
    return (double)sec + ((double)nsec / 1e9);
}

static int entry_cmp(const void *a, const void *b) {
    const FileEntry *ea = (const FileEntry *)a;
    const FileEntry *eb = (const FileEntry *)b;
    if (ea->is_dir != eb->is_dir) {
        return eb->is_dir - ea->is_dir; /* Folder di atas */
    }
    return strcasecmp(ea->name, eb->name);
}

int fs_list_dir(const char *path, FileEntry *entries, int max_entries) {
    int count = 0;

    /* Root virtual: daftar device PS3 yang tersedia */
    if (strcmp(path, "/") == 0) {
        const char *devs[] = {
            "dev_hdd0", "dev_usb000", "dev_usb001", "dev_usb002",
            "dev_usb003", "dev_usb006", "dev_usb007", "dev_bdvd"
        };
        int num_devs = (int)(sizeof(devs) / sizeof(devs[0]));
        for (int i = 0; i < num_devs && count < max_entries; i++) {
            char full[64];
            snprintf(full, sizeof(full), "/%s", devs[i]);
            sysFSStat st;
            if (sysFsStat(full, &st) == 0) {
                memset(&entries[count], 0, sizeof(FileEntry));
                strncpy(entries[count].name, devs[i], sizeof(entries[count].name) - 1);
                entries[count].is_dir = 1;
                entries[count].size   = 0;
                count++;
            }
        }
        return count;
    }

    s32 fd = -1;
    if (sysFsOpendir(path, &fd) != 0) {
        return 0;
    }

    sysFSDirent dent;
    u64 read_bytes = 0;
    while (count < max_entries && sysFsReaddir(fd, &dent, &read_bytes) == 0 && read_bytes > 0) {
        if (strcmp(dent.d_name, ".") == 0 || strcmp(dent.d_name, "..") == 0) {
            continue;
        }
        memset(&entries[count], 0, sizeof(FileEntry));
        strncpy(entries[count].name, dent.d_name, sizeof(entries[count].name) - 1);

        char full[MAX_PATH_LEN];
        snprintf(full, sizeof(full), "%s/%s", path, dent.d_name);
        sysFSStat st;
        if (sysFsStat(full, &st) == 0) {
            entries[count].is_dir = (st.st_mode & S_IFDIR) ? 1 : 0;
            entries[count].size   = (uint64_t)st.st_size;
        } else {
            entries[count].is_dir = (dent.d_type == DT_DIR) ? 1 : 0;
            entries[count].size   = 0;
        }
        count++;
    }
    sysFsClosedir(fd);

    if (count > 1) {
        qsort(entries, count, sizeof(FileEntry), entry_cmp);
    }
    return count;
}

int fs_mkdir_p(const char *path) {
    char tmp[MAX_PATH_LEN];
    strncpy(tmp, path, sizeof(tmp) - 1);
    tmp[sizeof(tmp) - 1] = '\0';

    size_t len = strlen(tmp);
    if (len > 1 && tmp[len - 1] == '/') {
        tmp[len - 1] = '\0';
    }
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            sysFsMkdir(tmp, 0777);
            *p = '/';
        }
    }
    sysFsMkdir(tmp, 0777);
    return 0;
}

int fs_delete_recursive(const char *path) {
    sysFSStat st;
    if (sysFsStat(path, &st) != 0) return -1;

    if (!(st.st_mode & S_IFDIR)) {
        return sysFsUnlink(path);
    }

    s32 fd = -1;
    if (sysFsOpendir(path, &fd) != 0) return -1;

    sysFSDirent dent;
    u64 read_bytes = 0;
    while (sysFsReaddir(fd, &dent, &read_bytes) == 0 && read_bytes > 0) {
        if (strcmp(dent.d_name, ".") == 0 || strcmp(dent.d_name, "..") == 0) continue;
        char child[MAX_PATH_LEN];
        snprintf(child, sizeof(child), "%s/%s", path, dent.d_name);
        fs_delete_recursive(child);
    }
    sysFsClosedir(fd);
    return sysFsRmdir(path);
}

int fs_collect_copy_tasks(const char *src_path, const char *dst_path,
                          CopyTask *tasks, int *task_count, int max_tasks,
                          uint64_t *total_bytes_out) {
    sysFSStat st;
    if (sysFsStat(src_path, &st) != 0) return -1;

    if (!(st.st_mode & S_IFDIR)) {
        if (*task_count >= max_tasks) return -2;
        CopyTask *t = &tasks[*task_count];
        strncpy(t->src_path, src_path, MAX_PATH_LEN - 1);
        t->src_path[MAX_PATH_LEN - 1] = '\0';
        strncpy(t->dst_path, dst_path, MAX_PATH_LEN - 1);
        t->dst_path[MAX_PATH_LEN - 1] = '\0';
        t->file_size = (uint64_t)st.st_size;
        *total_bytes_out += t->file_size;
        (*task_count)++;
        return 0;
    }

    fs_mkdir_p(dst_path);

    s32 fd = -1;
    if (sysFsOpendir(src_path, &fd) != 0) return -1;

    sysFSDirent dent;
    u64 read_bytes = 0;
    while (sysFsReaddir(fd, &dent, &read_bytes) == 0 && read_bytes > 0) {
        if (strcmp(dent.d_name, ".") == 0 || strcmp(dent.d_name, "..") == 0) continue;
        char next_src[MAX_PATH_LEN];
        char next_dst[MAX_PATH_LEN];
        snprintf(next_src, sizeof(next_src), "%s/%s", src_path, dent.d_name);
        snprintf(next_dst, sizeof(next_dst), "%s/%s", dst_path, dent.d_name);
        fs_collect_copy_tasks(next_src, next_dst, tasks, task_count, max_tasks, total_bytes_out);
    }
    sysFsClosedir(fd);
    return 0;
}

int fs_execute_copy_queue(const CopyTask *tasks, int task_count, uint64_t total_bytes,
                          ProgressCallback on_progress,
                          CancelCheckCallback check_cancel,
                          void *userdata) {
    uint8_t *buf = (uint8_t *)malloc(COPY_BUF_SIZE);
    if (!buf) return -1;

    CopyProgress prog;
    memset(&prog, 0, sizeof(prog));
    prog.total_files = task_count;
    prog.total_bytes = total_bytes;

    double start_time = get_time_sec();
    double last_ui_time = 0.0;
    int result = 0;

    for (int i = 0; i < task_count; i++) {
        const CopyTask *task = &tasks[i];

        /*
         * FIX UTAMA BUG PROGRESS 100% PADA GAME KE-2 / KE-3:
         * Selalu reset current_file_copied ke 0 dan perbarui current_file_size
         * tepat sebelum membuka setiap file baru di dalam antrean!
         */
        prog.current_index       = i + 1;
        prog.current_file_size   = task->file_size;
        prog.current_file_copied = 0;

        const char *slash = strrchr(task->src_path, '/');
        strncpy(prog.current_name, slash ? (slash + 1) : task->src_path, sizeof(prog.current_name) - 1);
        prog.current_name[sizeof(prog.current_name) - 1] = '\0';

        /* Pastikan folder tujuan ada */
        char dst_parent[MAX_PATH_LEN];
        strncpy(dst_parent, task->dst_path, sizeof(dst_parent) - 1);
        dst_parent[sizeof(dst_parent) - 1] = '\0';
        char *last_sl = strrchr(dst_parent, '/');
        if (last_sl && last_sl != dst_parent) {
            *last_sl = '\0';
            fs_mkdir_p(dst_parent);
        }

        /* Render segera di 0% untuk file baru */
        if (on_progress) on_progress(&prog, userdata);

        s32 f_in = -1, f_out = -1;
        if (sysFsOpen(task->src_path, SYS_O_RDONLY, &f_in, NULL, 0) != 0) {
            result = -2;
            break;
        }
        if (sysFsOpen(task->dst_path, SYS_O_WRONLY | SYS_O_CREAT | SYS_O_TRUNC, &f_out, NULL, 0) != 0) {
            sysFsClose(f_in);
            result = -3;
            break;
        }

        u64 nread = 0, nwritten = 0;
        while (sysFsRead(f_in, buf, COPY_BUF_SIZE, &nread) == 0 && nread > 0) {
            if (check_cancel && check_cancel(userdata)) {
                prog.cancelled = 1;
                result = 1;
                break;
            }

            if (sysFsWrite(f_out, buf, nread, &nwritten) != 0 || nwritten != nread) {
                result = -4;
                break;
            }

            prog.current_file_copied += (uint64_t)nwritten;
            prog.total_copied        += (uint64_t)nwritten;

            double now = get_time_sec();
            if ((now - last_ui_time) >= 0.12 || prog.current_file_copied >= prog.current_file_size) {
                double elapsed = now - start_time;
                if (elapsed < 0.05) elapsed = 0.05;
                double bps = (double)prog.total_copied / elapsed;
                prog.speed_mbps = bps / (1024.0 * 1024.0);
                if (bps > 1.0 && prog.total_bytes > prog.total_copied) {
                    prog.eta_seconds = (uint32_t)((double)(prog.total_bytes - prog.total_copied) / bps);
                } else {
                    prog.eta_seconds = 0;
                }
                if (on_progress) on_progress(&prog, userdata);
                last_ui_time = now;
            }
        }

        sysFsClose(f_out);
        sysFsClose(f_in);

        if (prog.cancelled) {
            /* Hapus file parsial yang dibatalkan agar tidak korup */
            sysFsUnlink(task->dst_path);
            break;
        }
        if (result != 0) break;
    }

    if (result == 0 && on_progress) {
        on_progress(&prog, userdata);
    }

    free(buf);
    return result;
}

#endif /* HOST_TEST */
