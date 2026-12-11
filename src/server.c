/*
 * qnx-latency-tool — echo server.
 *
 * QNX 8.0 path: the server creates a channel and publishes it under a
 * global name with name_attach(3). Clients connect with name_open(3)
 * and use MsgSend(); the server replies with MsgReply(). This exercises
 * QNX native message passing, the microkernel IPC primitive, plus
 * QNX priority handling (the server runs at the requested priority so
 * a high-priority client is not delayed by lower-priority work).
 *
 * Linux path: SIMULATION ONLY — same echo protocol over a Unix-domain
 * socket at /tmp/qnx_latency.sock. Never presented as a QNX run.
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

#ifdef __QNX__
static int qnx_set_priority(int prio)
{
    if (prio < 0)
        return 0;
    /* Raise this thread's priority (requires _NTO_TCTL_IO on QNX). */
    if (ThreadCtl(_NTO_TCTL_IO, 0) != 0)
        return -1;
    struct sched_param sp;
    sp.sched_priority = prio;
    return pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);
}

static int run_qnx_server(const LatencyConfig *cfg)
{
    if (qnx_set_priority(cfg->server_priority) != 0 && cfg->verbose)
        fprintf(stderr, "server: could not set priority %d: %s\n",
                cfg->server_priority, strerror(errno));

    /* Publish the channel under a global name so clients can find it
     * with name_open() without knowing the channel id. */
    name_attach_t *attach = name_attach(NULL, cfg->server_name, 0);
    if (!attach) {
        fprintf(stderr, "server: name_attach(%s) failed: %s\n",
                cfg->server_name, strerror(errno));
        return 1;
    }
    int chid = attach->chid;
    printf("server: QNX message-passing server up, name='%s' chid=%d\n",
           cfg->server_name, chid);
    fflush(stdout);

    /* Allocate for the largest possible message, not just the server's
     * configured --size: a client may send a larger payload, and
     * MsgReceive() must not truncate it. */
    size_t buf_size = QNX_LATENCY_HDR_SIZE + QNX_LATENCY_MAX_PAYLOAD;
    char *buf = malloc(buf_size);
    if (!buf)
        return 1;

    uint64_t received = 0;
    while (!g_stop) {
        struct _msg_info info;
        int rcvid = MsgReceive(chid, buf, (int)buf_size, &info);
        if (rcvid == -1) {
            if (errno == EINTR)
                continue;
            fprintf(stderr, "server: MsgReceive failed: %s\n",
                    strerror(errno));
            break;
        }
        if (rcvid == 0) {
            /* Pulse, not a message. Ignore. */
            continue;
        }
        LatencyMsg *msg = (LatencyMsg *)buf;
        received++;
        if (msg->seq == QNX_LATENCY_TERM_SEQ) {
            printf("server: termination received after %llu messages\n",
                   (unsigned long long)received);
            MsgReply(rcvid, EOK, buf, (int)QNX_LATENCY_HDR_SIZE);
            break;
        }
        /* Echo the message back unchanged (same payload, same seq). */
        if (MsgReply(rcvid, EOK, buf,
                     (int)(QNX_LATENCY_HDR_SIZE + msg->payload_size)) == -1) {
            fprintf(stderr, "server: MsgReply failed: %s\n",
                    strerror(errno));
            break;
        }
    }
    free(buf);
    name_detach(attach, 0);
    printf("server: exiting, %llu messages echoed\n",
           (unsigned long long)received);
    return 0;
}
#else /* Linux simulation */
static ssize_t recv_exact(int fd, char *buf, size_t len)
{
    size_t got = 0;
    while (got < len) {
        ssize_t n = recv(fd, buf + got, len - got, 0);
        if (n <= 0)
            return n;
        got += (size_t)n;
    }
    return (ssize_t)got;
}

static int run_linux_server(const LatencyConfig *cfg)
{
    char sock_path[128];
    snprintf(sock_path, sizeof(sock_path), "/tmp/%s.sock", cfg->server_name);
    unlink(sock_path);

    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        perror("server: socket");
        return 1;
    }
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    if (strlen(sock_path) >= sizeof(addr.sun_path)) {
        fprintf(stderr, "server: socket path too long\n");
        close(fd);
        return 1;
    }
    memcpy(addr.sun_path, sock_path, strlen(sock_path) + 1);
    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        perror("server: bind");
        close(fd);
        return 1;
    }
    if (listen(fd, 4) != 0) {
        perror("server: listen");
        close(fd);
        return 1;
    }
    printf("server: [LINUX SIMULATION] echo server up, socket=%s\n",
           sock_path);
    fflush(stdout);

    /* Allocate for the largest possible message (see QNX branch). */
    size_t buf_size = QNX_LATENCY_HDR_SIZE + QNX_LATENCY_MAX_PAYLOAD;
    char *buf = malloc(buf_size);
    if (!buf)
        return 1;

    uint64_t received = 0;
    while (!g_stop) {
        int conn = accept(fd, NULL, NULL);
        if (conn < 0) {
            if (errno == EINTR)
                continue;
            perror("server: accept");
            break;
        }
        while (!g_stop) {
            /* Read the header first: it tells us the payload size,
             * so a client sending a larger payload than the server's
             * configured --size cannot desynchronise the stream. */
            if (recv_exact(conn, buf, QNX_LATENCY_HDR_SIZE) <= 0)
                break;
            LatencyMsg *msg = (LatencyMsg *)buf;
            if (msg->payload_size > QNX_LATENCY_MAX_PAYLOAD)
                break;
            if (msg->payload_size > 0 &&
                recv_exact(conn, buf + QNX_LATENCY_HDR_SIZE,
                           msg->payload_size) <= 0)
                break;
            received++;
            size_t reply_len = QNX_LATENCY_HDR_SIZE + msg->payload_size;
            if (msg->seq == QNX_LATENCY_TERM_SEQ)
                reply_len = QNX_LATENCY_HDR_SIZE;
            size_t sent = 0;
            while (sent < reply_len) {
                ssize_t n = send(conn, buf + sent, reply_len - sent, 0);
                if (n <= 0)
                    goto conn_done;
                sent += (size_t)n;
            }
            if (msg->seq == QNX_LATENCY_TERM_SEQ) {
                printf("server: termination received after %llu messages\n",
                       (unsigned long long)received);
                goto done;
            }
        }
    conn_done:
        close(conn);
    }
done:
    free(buf);
    close(fd);
    unlink(sock_path);
    printf("server: exiting, %llu messages echoed\n",
           (unsigned long long)received);
    return 0;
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
    (void)cfg; /* server priority is in cfg.server_priority */
#ifdef __QNX__
    return run_qnx_server(&cfg);
#else
    return run_linux_server(&cfg);
#endif
}
