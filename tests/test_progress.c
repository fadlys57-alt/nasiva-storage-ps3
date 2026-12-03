#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../include/fs_ops.h"

int main(void) {
    /* Simulasi 3 game ISO besar: 8 GB, 12 GB, 6 GB (total 26 GB > batas 4 GB uint32_t) */
    uint64_t sizes[3] = {
        8ULL  * 1024ULL * 1024ULL * 1024ULL,
        12ULL * 1024ULL * 1024ULL * 1024ULL,
        6ULL  * 1024ULL * 1024ULL * 1024ULL
    };
    uint64_t total_bytes = sizes[0] + sizes[1] + sizes[2];
    uint64_t total_copied = 0;

    for (int i = 0; i < 3; i++) {
        uint64_t file_copied = 0; /* Reset tiap file! */
        assert(calc_percent_u64(file_copied, sizes[i]) == 0);

        /* 50% file saat ini */
        file_copied = sizes[i] / 2;
        total_copied += sizes[i] / 2;
        assert(calc_percent_u64(file_copied, sizes[i]) == 50);

        /* 100% file saat ini */
        file_copied = sizes[i];
        total_copied += sizes[i] - (sizes[i] / 2);
        assert(calc_percent_u64(file_copied, sizes[i]) == 100);
    }

    assert(total_copied == total_bytes);
    assert(calc_percent_u64(total_copied, total_bytes) == 100);

    char buf[64];
    format_bytes_str(total_bytes, buf, sizeof(buf));
    assert(strcmp(buf, "26.00 GB") == 0);

    format_eta_str(3665, buf, sizeof(buf));
    assert(strcmp(buf, "1h 01m 05s") == 0);

    printf("C_PROGRESS_UNIT_TEST_PASSED (26.00 GB 3-ISO simulation)\n");
    return 0;
}
