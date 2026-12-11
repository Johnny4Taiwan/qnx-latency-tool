/*
 * qnx-latency-tool — shared helpers: timing, statistics, output.
 * SPDX-License-Identifier: MIT
 */
#include "common.h"

#include <errno.h>
#include <math.h>
#include <time.h>
#include <unistd.h>

uint64_t latency_now_ns(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
        return 0;
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static int cmp_u64(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a;
    uint64_t y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

int latency_compute_stats(const uint64_t *samples, size_t n,
                          LatencyStats *out)
{
    if (!samples || n == 0 || !out)
        return -1;
    uint64_t *sorted = malloc(n * sizeof(uint64_t));
    if (!sorted)
        return -1;
    memcpy(sorted, samples, n * sizeof(uint64_t));
    qsort(sorted, n, sizeof(uint64_t), cmp_u64);

    double sum = 0.0;
    for (size_t i = 0; i < n; i++)
        sum += (double)sorted[i];
    double mean = sum / (double)n;

    double var = 0.0;
    for (size_t i = 0; i < n; i++) {
        double d = (double)sorted[i] - mean;
        var += d * d;
    }
    var /= (double)n;

    double jitter = 0.0;
    if (n > 1) {
        double js = 0.0;
        for (size_t i = 1; i < n; i++)
            js += fabs((double)samples[i] - (double)samples[i - 1]);
        jitter = js / (double)(n - 1);
    }

    /* Nearest-rank percentiles on the sorted array. */
    size_t p95_idx = (size_t)ceil(0.95 * (double)n) - 1;
    size_t p99_idx = (size_t)ceil(0.99 * (double)n) - 1;
    if (p95_idx >= n) p95_idx = n - 1;
    if (p99_idx >= n) p99_idx = n - 1;

    out->n         = (uint64_t)n;
    out->min_us    = (double)sorted[0] / 1000.0;
    out->max_us    = (double)sorted[n - 1] / 1000.0;
    out->mean_us   = mean / 1000.0;
    out->median_us = (double)sorted[n / 2] / 1000.0;
    out->p95_us    = (double)sorted[p95_idx] / 1000.0;
    out->p99_us    = (double)sorted[p99_idx] / 1000.0;
    out->stddev_us = sqrt(var) / 1000.0;
    out->jitter_us = jitter / 1000.0;

    free(sorted);
    return 0;
}

int latency_csv_write(FILE *fp, uint32_t seq, uint64_t rtt_ns)
{
    if (!fp)
        return -1;
    return fprintf(fp, "%u,%llu,%.3f\n", seq,
                   (unsigned long long)rtt_ns,
                   (double)rtt_ns / 1000.0) < 0 ? -1 : 0;
}

int latency_json_write(const char *path, const LatencyConfig *cfg,
                       const LatencyStats *st, const char *csv_path)
{
    if (!path || !cfg || !st)
        return -1;
    FILE *fp = fopen(path, "w");
    if (!fp)
        return -1;
    fprintf(fp,
        "{\n"
        "  \"tool\": \"qnx-latency-tool\",\n"
        "  \"version\": \"%s\",\n"
        "  \"mode\": \"%s\",\n"
        "  \"qnx_version\": \"8.0\",\n"
        "  \"target\": \"QEMU x86_64 (QNX) / Linux host (simulation)\",\n"
        "  \"server_name\": \"%s\",\n"
        "  \"payload_size_bytes\": %u,\n"
        "  \"iterations\": %u,\n"
        "  \"warmup\": %u,\n"
        "  \"client_priority\": %d,\n"
        "  \"server_priority\": %d,\n"
        "  \"csv\": \"%s\",\n"
        "  \"samples\": %llu,\n"
        "  \"latency_us\": {\n"
        "    \"min\": %.3f,\n"
        "    \"median\": %.3f,\n"
        "    \"mean\": %.3f,\n"
        "    \"p95\": %.3f,\n"
        "    \"p99\": %.3f,\n"
        "    \"max\": %.3f,\n"
        "    \"stddev\": %.3f,\n"
        "    \"jitter\": %.3f\n"
        "  }\n"
        "}\n",
        QNX_LATENCY_VERSION, cfg->mode, cfg->server_name,
        cfg->payload_size, cfg->iterations, cfg->warmup,
        cfg->client_priority, cfg->server_priority,
        csv_path ? csv_path : "",
        (unsigned long long)st->n,
        st->min_us, st->median_us, st->mean_us, st->p95_us, st->p99_us,
        st->max_us, st->stddev_us, st->jitter_us);
    fclose(fp);
    return 0;
}

void latency_print_usage(const char *prog)
{
    fprintf(stderr,
        "Usage: %s --server | --client [options]\n"
        "\n"
        "QNX real-time message-passing latency probe (QNX SDP 8.0, QEMU x86_64).\n"
        "\n"
        "Options:\n"
        "  --server                 Run as the echo server (QNX name_attach).\n"
        "  --client                 Run as the measurement client.\n"
        "  --name NAME              Server name (default: qnx_latency).\n"
        "  --size BYTES             Payload bytes per message (default 64, max 65536).\n"
        "  --iterations N           Measured iterations (default 1000).\n"
        "  --warmup N               Warmup iterations, not measured (default 100).\n"
        "  --client-priority N      Client thread priority (-1 = unchanged).\n"
        "  --server-priority N      Server thread priority (-1 = unchanged).\n"
        "  --csv FILE               Write per-sample CSV (client only).\n"
        "  --json FILE              Write summary JSON (client only).\n"
        "  --verbose                Verbose output.\n"
        "  -h, --help               Show this help.\n"
        "\n"
        "QNX example (on the QNX target):\n"
        "  qnx_latency --server --server-priority 20 &\n"
        "  qnx_latency --client --size 256 --iterations 5000 --csv out.csv --json out.json\n"
        "\n"
        "On a Linux host the same binary runs in clearly-marked simulation\n"
        "mode (Unix-domain socket instead of QNX message passing) so the\n"
        "measurement and reporting logic can be verified without QNX.\n",
        prog);
}

int latency_parse_args(int argc, char **argv, LatencyConfig *cfg)
{
    memset(cfg, 0, sizeof(*cfg));
    snprintf(cfg->mode, sizeof(cfg->mode), "%s",
#ifdef __QNX__
             "qnx"
#else
             "linux-sim"
#endif
    );
    snprintf(cfg->server_name, sizeof(cfg->server_name), "%s",
             QNX_LATENCY_NAME);
    cfg->payload_size = 64;
    cfg->iterations = 1000;
    cfg->warmup = 100;
    cfg->client_priority = -1;
    cfg->server_priority = -1;
    snprintf(cfg->output_csv, sizeof(cfg->output_csv), "latency.csv");
    snprintf(cfg->output_json, sizeof(cfg->output_json), "latency.json");

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--server") == 0) cfg->server_mode = true;
        else if (strcmp(argv[i], "--client") == 0) cfg->server_mode = false;
        else if (strcmp(argv[i], "--name") == 0 && i + 1 < argc)
            snprintf(cfg->server_name, sizeof(cfg->server_name), "%s", argv[++i]);
        else if (strcmp(argv[i], "--size") == 0 && i + 1 < argc)
            cfg->payload_size = (uint32_t)strtoul(argv[++i], NULL, 10);
        else if (strcmp(argv[i], "--iterations") == 0 && i + 1 < argc)
            cfg->iterations = (uint32_t)strtoul(argv[++i], NULL, 10);
        else if (strcmp(argv[i], "--warmup") == 0 && i + 1 < argc)
            cfg->warmup = (uint32_t)strtoul(argv[++i], NULL, 10);
        else if (strcmp(argv[i], "--client-priority") == 0 && i + 1 < argc)
            cfg->client_priority = atoi(argv[++i]);
        else if (strcmp(argv[i], "--server-priority") == 0 && i + 1 < argc)
            cfg->server_priority = atoi(argv[++i]);
        else if (strcmp(argv[i], "--csv") == 0 && i + 1 < argc)
            snprintf(cfg->output_csv, sizeof(cfg->output_csv), "%s", argv[++i]);
        else if (strcmp(argv[i], "--json") == 0 && i + 1 < argc)
            snprintf(cfg->output_json, sizeof(cfg->output_json), "%s", argv[++i]);
        else if (strcmp(argv[i], "--verbose") == 0) cfg->verbose = true;
        else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0)
            return -1;
        else {
            fprintf(stderr, "qnx_latency: unknown argument: %s\n", argv[i]);
            return -1;
        }
    }
    if (cfg->payload_size == 0 || cfg->payload_size > QNX_LATENCY_MAX_PAYLOAD) {
        fprintf(stderr, "qnx_latency: --size must be 1..%u\n",
                QNX_LATENCY_MAX_PAYLOAD);
        return -1;
    }
    if (cfg->iterations == 0) {
        fprintf(stderr, "qnx_latency: --iterations must be > 0\n");
        return -1;
    }
    return 0;
}
