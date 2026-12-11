/*
 * qnx-latency-tool — measurement client.
 *
 * QNX 8.0 path: the client opens the server with name_open(3),
 * attaches with ConnectAttach(), then measures round-trip time with
 * MsgSend() / MsgReply() round trips. Each message carries the send
 * timestamp (CLOCK_MONOTONIC) in its header; the server echoes the
 * message back unchanged, so RTT = receive time - send time.
 * Warmup iterations are discarded before the measured run.
 *
 * Linux path: SIMULATION ONLY — same protocol over a Unix-domain
 * socket. Never presented as a QNX run.
 *
 * SPDX-License-Identifier: MIT
 */
#include "common.h"

#include <errno.h>
#include <signal.h>
#include <time.h>

#ifdef __QNX__
#include <sys/neutrino.h>
#include <sys/netmgr.h>
#include <sys/dispatch.h>
#include <pthread.h>
#include <sched.h>
#else
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

static volatile sig_atomic_t g_stop = 0;
static void on_signal(int sig) { (void)sig; g_stop = 1; }

static int report_results(const LatencyConfig *cfg, uint64_t *samples,
                          size_t n)
{
    LatencyStats st;
    if (latency_compute_stats(samples, n, &st) != 0) {
        fprintf(stderr, "client: no samples to report\n");
        return 1;
    }
    FILE *csv = fopen(cfg->output_csv, "w");
    if (!csv) {
        fprintf(stderr, "client: cannot open %s: %s\n",
                cfg->output_csv, strerror(errno));
        return 1;
    }
    fprintf(csv, "seq,rtt_ns,rtt_us\n");
    for (size_t i = 0; i < n; i++)
        latency_csv_write(csv, (uint32_t)i, samples[i]);
    fclose(csv);

    if (latency_json_write(cfg->output_json, cfg, &st, cfg->output_csv) != 0) {
        fprintf(stderr, "client: cannot write %s\n", cfg->output_json);
        return 1;
    }

    printf("client: mode=%s server=%s payload=%u bytes iterations=%u\n",
           cfg->mode, cfg->server_name, cfg->payload_size, cfg->iterations);
    printf("client: latency (us)  min=%.3f  median=%.3f  mean=%.3f  "
           "p95=%.3f  p99=%.3f  max=%.3f\n",
           st.min_us, st.median_us, st.mean_us, st.p95_us, st.p99_us,
           st.max_us);
    printf("client: jitter=%.3f us  stddev=%.3f us\n",
           st.jitter_us, st.stddev_us);
    printf("client: wrote %s and %s\n", cfg->output_csv, cfg->output_json);
    return 0;
}

#ifdef __QNX__
static int qnx_set_priority(int prio)
{
    if (prio < 0)
        return 0;
    if (ThreadCtl(_NTO_TCTL_IO, 0) != 0)
        return -1;
    struct sched_param sp;
    sp.sched_priority = prio;
    return pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);
}

static int run_qnx_client(const LatencyConfig *cfg)
{
    if (qnx_set_priority(cfg->client_priority) != 0 && cfg->verbose)
        fprintf(stderr, "client: could not set priority %d: %s\n",
                cfg->client_priority, strerror(errno));

    /* name_open() resolves the server's channel; ConnectAttach()
     * gives us a connection id for MsgSend(). Retry briefly: at
     * boot the client may start a moment before the server has
     * published its name. */
    int coid = -1;
    for (int attempt = 0; attempt < 50 && coid == -1; attempt++) {
        coid = name_open(cfg->server_name, 0);
        if (coid == -1) {
            struct timespec ts = { 0, 100 * 1000 * 1000 };
            nanosleep(&ts, NULL);
        }
    }
    if (coid == -1) {
        fprintf(stderr, "client: name_open(%s) failed: %s "
                        "(is the server running?)\n",
                cfg->server_name, strerror(errno));
        return 1;
    }

    size_t buf_size = QNX_LATENCY_HDR_SIZE + cfg->payload_size;
    char *send_buf = malloc(buf_size);
    char *recv_buf = malloc(buf_size);
    if (!send_buf || !recv_buf)
        return 1;
    memset(send_buf, 0xA5, buf_size);

    uint32_t total = cfg->warmup + cfg->iterations;
    uint64_t *samples = malloc(cfg->iterations * sizeof(uint64_t));
    if (!samples)
        return 1;
    size_t got = 0;

    for (uint32_t i = 0; i < total && !g_stop; i++) {
        LatencyMsg *msg = (LatencyMsg *)send_buf;
        msg->seq = i;
        msg->payload_size = cfg->payload_size;
        msg->send_ns = latency_now_ns();
        uint64_t t0 = msg->send_ns;
        /* MsgSend blocks until the server replies (MsgReply). */
        if (MsgSend(coid, send_buf, (int)buf_size, recv_buf,
                    (int)buf_size) == -1) {
            fprintf(stderr, "client: MsgSend failed at seq %u: %s\n",
                    i, strerror(errno));
            break;
        }
        uint64_t rtt = latency_now_ns() - t0;
        if (i >= cfg->warmup && got < cfg->iterations)
            samples[got++] = rtt;
        if (cfg->verbose && (i % 1000 == 0))
            printf("client: seq %u rtt %.3f us\n", i, (double)rtt / 1000.0);
    }

    /* Tell the server to shut down cleanly. */
    LatencyMsg *term = (LatencyMsg *)send_buf;
    term->seq = QNX_LATENCY_TERM_SEQ;
    term->payload_size = 0;
    term->send_ns = latency_now_ns();
    MsgSend(coid, send_buf, (int)QNX_LATENCY_HDR_SIZE, recv_buf,
            (int)QNX_LATENCY_HDR_SIZE);

    ConnectDetach(coid);
    int rc = report_results(cfg, samples, got);
    free(send_buf);
    free(recv_buf);
    free(samples);
    return rc;
}
#else /* Linux simulation */
static int run_linux_client(const LatencyConfig *cfg)
{
    char sock_path[128];
    snprintf(sock_path, sizeof(sock_path), "/tmp/%s.sock", cfg->server_name);
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        perror("client: socket");
        return 1;
    }
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    if (strlen(sock_path) >= sizeof(addr.sun_path)) {
        fprintf(stderr, "client: socket path too long\n");
        close(fd);
        return 1;
    }
    memcpy(addr.sun_path, sock_path, strlen(sock_path) + 1);
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        fprintf(stderr, "client: connect(%s) failed: %s "
                        "(is the server running?)\n",
                sock_path, strerror(errno));
        close(fd);
        return 1;
    }

    size_t buf_size = QNX_LATENCY_HDR_SIZE + cfg->payload_size;
    char *send_buf = malloc(buf_size);
    char *recv_buf = malloc(buf_size);
    if (!send_buf || !recv_buf)
        return 1;
    memset(send_buf, 0xA5, buf_size);

    uint32_t total = cfg->warmup + cfg->iterations;
    uint64_t *samples = malloc(cfg->iterations * sizeof(uint64_t));
    if (!samples)
        return 1;
    size_t got = 0;

    for (uint32_t i = 0; i < total && !g_stop; i++) {
        LatencyMsg *msg = (LatencyMsg *)send_buf;
        msg->seq = i;
        msg->payload_size = cfg->payload_size;
        msg->send_ns = latency_now_ns();
        uint64_t t0 = msg->send_ns;
        if (send(fd, send_buf, buf_size, 0) < 0) {
            perror("client: send");
            break;
        }
        ssize_t n = recv(fd, recv_buf, buf_size, MSG_WAITALL);
        if (n <= 0) {
            fprintf(stderr, "client: recv failed at seq %u\n", i);
            break;
        }
        uint64_t rtt = latency_now_ns() - t0;
        if (i >= cfg->warmup && got < cfg->iterations)
            samples[got++] = rtt;
    }

    LatencyMsg *term = (LatencyMsg *)send_buf;
    term->seq = QNX_LATENCY_TERM_SEQ;
    term->payload_size = 0;
    term->send_ns = latency_now_ns();
    send(fd, send_buf, QNX_LATENCY_HDR_SIZE, 0);
    recv(fd, recv_buf, QNX_LATENCY_HDR_SIZE, MSG_WAITALL);

    close(fd);
    int rc = report_results(cfg, samples, got);
    free(send_buf);
    free(recv_buf);
    free(samples);
    return rc;
}
#endif

int main(int argc, char **argv)
{
    LatencyConfig cfg;
    if (latency_parse_args(argc, argv, &cfg) != 0) {
        latency_print_usage(argv[0]);
        return 1;
    }
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
#ifdef __QNX__
    return run_qnx_client(&cfg);
#else
    return run_linux_client(&cfg);
#endif
}
