/*
 * qnx-latency-tool — common definitions
 *
 * QNX 8.0 native path (compiled with qcc when __QNX__ is defined):
 *   client <-> server communicate with QNX native message passing:
 *   ChannelCreate / ConnectAttach / MsgSend / MsgReceive / MsgReply,
 *   with the server published under a global name via name_attach(3).
 *
 * Linux host path (compiled with gcc when __QNX__ is NOT defined):
 *   SIMULATION ONLY. The same wire format and the same statistics are
 *   carried over a Unix-domain socket, so the measurement logic, the
 *   CSV/JSON output and the host analyser can be verified on a Linux
 *   host without QNX. It is NOT a QNX run and must never be presented
 *   as one. The QNX path is the real submission path.
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef QNX_LATENCY_COMMON_H
#define QNX_LATENCY_COMMON_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#define QNX_LATENCY_NAME      "qnx_latency"
#define QNX_LATENCY_VERSION   "0.1.0"
#define QNX_LATENCY_MAX_PAYLOAD 65536u
#define QNX_LATENCY_HDR_SIZE  (sizeof(uint32_t) + sizeof(uint32_t) + sizeof(uint64_t))
#define QNX_LATENCY_TERM_SEQ  0xFFFFFFFFu

/* Wire format, identical on QNX and in the Linux simulation. */
typedef struct {
    uint32_t seq;           /* iteration number, or QNX_LATENCY_TERM_SEQ */
    uint32_t payload_size;  /* bytes of payload[] that are valid */
    uint64_t send_ns;       /* CLOCK_MONOTONIC timestamp at send time */
    char     payload[];     /* payload_size bytes */
} LatencyMsg;

typedef struct {
    char     mode[16];      /* "qnx" or "linux-sim" */
    char     server_name[64];
    uint32_t payload_size;  /* bytes per message */
    uint32_t iterations;    /* measured iterations (warmup excluded) */
    uint32_t warmup;        /* warmup iterations, not measured */
    int      client_priority; /* -1 = leave unchanged */
    int      server_priority; /* -1 = leave unchanged */
    char     output_csv[256];
    char     output_json[256];
    bool     server_mode;
    bool     verbose;
} LatencyConfig;

typedef struct {
    uint64_t n;
    double   min_us;
    double   max_us;
    double   mean_us;
    double   median_us;
    double   p95_us;
    double   p99_us;
    double   stddev_us;
    double   jitter_us;     /* mean |rtt[i] - rtt[i-1]|, in us */
} LatencyStats;

/* Monotonic timestamp, nanoseconds. QNX: clock_gettime(CLOCK_MONOTONIC)
 * is available on QNX Neutrino 8.0 as well as on Linux. */
uint64_t latency_now_ns(void);

/* Compute statistics over an array of RTT samples in nanoseconds.
 * Returns 0 on success, -1 when n == 0. */
int latency_compute_stats(const uint64_t *samples, size_t n,
                          LatencyStats *out);

/* Write one measured sample (seq, rtt_ns) as a CSV row. */
int latency_csv_write(FILE *fp, uint32_t seq, uint64_t rtt_ns);

/* Write the full result (config + stats + per-sample file name) as JSON. */
int latency_json_write(const char *path, const LatencyConfig *cfg,
                       const LatencyStats *st, const char *csv_path);

/* Parse command-line arguments into cfg. Returns 0, or -1 + usage. */
int latency_parse_args(int argc, char **argv, LatencyConfig *cfg);
void latency_print_usage(const char *prog);

#ifdef __cplusplus
}
#endif

#endif /* QNX_LATENCY_COMMON_H */
