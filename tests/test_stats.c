/*
 * Unit test for latency_compute_stats() — host only, no QNX needed.
 * Build:  gcc -I../src -o test_stats test_stats.c ../src/common.c -lm
 * Run:    ./test_stats
 */
#include "common.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

int main(void)
{
    /* 100 samples, 1000..109900 ns in steps of 1000 ns (1..109.9 us). */
    uint64_t s[100];
    for (int i = 0; i < 100; i++)
        s[i] = (uint64_t)(i + 1) * 1000ull;
    LatencyStats st;
    assert(latency_compute_stats(s, 100, &st) == 0);
    assert(fabs(st.min_us - 1.0) < 1e-9);
    assert(fabs(st.max_us - 100.0) < 1e-9);
    assert(fabs(st.mean_us - 50.5) < 1e-9);
    /* median = sorted[50] = 51 us (0-based index n/2). */
    assert(fabs(st.median_us - 51.0) < 1e-9);
    assert(fabs(st.p95_us - 95.0) < 1e-9);
    assert(fabs(st.p99_us - 99.0) < 1e-9);
    /* Successive diffs are all 1000 ns, so jitter = 1 us. */
    assert(fabs(st.jitter_us - 1.0) < 1e-9);

    LatencyStats empty;
    assert(latency_compute_stats(s, 0, &empty) == -1);
    printf("test_stats: all assertions passed\n");
    return 0;
}
