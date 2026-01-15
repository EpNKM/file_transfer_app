#include <stdio.h>
#include <stddef.h>

void print_progress(size_t current, size_t total) {
    if (total == 0) return;
    int percent = (int)(100 * current / total);
    if (current == total) {
        printf("\r<transferred %zu bytes>/<total %zu bytes> (%d%%)\n", current, total, percent);
    } else {
        printf("\r<transferred %zu bytes>/<total %zu bytes> (%d%%)", current, total, percent);
    }
    fflush(stdout);
}