// SPDX-License-Identifier: GPL-2.0-only
#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/ip_icmp.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static double now_ms(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) {
        perror("clock_gettime");
        exit(2);
    }
    return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
}

static void pause_ms(int ms)
{
    struct timespec t = {ms / 1000, (ms % 1000) * 1000000L};
    while (nanosleep(&t, &t) < 0) {
        if (errno == EINTR) continue;
        perror("nanosleep");
        exit(2);
    }
}

enum result { ERROR = -1, TIMEOUT, RECEIVED, LATE };

static int probe(int fd, int seq, int delay, int timeout, double *rtt, double *total)
{
    struct icmphdr req = { .type = ICMP_ECHO };
    req.un.echo.sequence = htons(seq);
    double start = now_ms();
    pause_ms(delay);
    double sent = now_ms();
    // Linux ping sockets supply the identifier and checksum.
    if (send(fd, &req, sizeof req, 0) != sizeof req) return ERROR;

    // Keep listening after the overall budget so a late reply is visible.
    struct pollfd p = { .fd = fd, .events = POLLIN };
    for (;;) {
        double left = sent + timeout - now_ms();
        if (left <= 0) return TIMEOUT;
        int n = poll(&p, 1, (int)left + 1);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) return ERROR;
        if (!n) return TIMEOUT;
        struct icmphdr reply;
        ssize_t size = recv(fd, &reply, sizeof reply, MSG_DONTWAIT);
        if (size < 0 && (errno == EINTR || errno == EAGAIN)) continue;
        if (size < 0) return ERROR;
        if (size < (ssize_t)sizeof reply || reply.type != ICMP_ECHOREPLY ||
            reply.code || reply.un.echo.sequence != req.un.echo.sequence) continue;
        double end = now_ms();
        *rtt = end - sent;
        *total = end - start;
        return *total <= timeout ? RECEIVED : LATE;
    }
}

#ifndef UNIT_TEST
static void usage(int status)
{
    fprintf(status ? stderr : stdout,
        "Usage: delayping --target IPv4 [--delay MS] [--count N] [--timeout MS]\n"
        "Defaults: local hold 0 ms, 4 probes, 2000 ms budget.\n");
    exit(status);
}

static int number(const char *s, int min, int max)
{
    if (!*s || strspn(s, "0123456789") != strlen(s)) usage(2);
    long v = strtol(s, NULL, 10);
    if (v < min || v > max) usage(2);
    return (int)v;
}

int main(int argc, char **argv)
{
    int delay = 0, count = 4, timeout = 2000;
    const char *target = NULL;
    for (int i = 1; i < argc; i += 2) {
        if (!strcmp(argv[i], "--help")) usage(0);
        if (i + 1 >= argc) usage(2);
        const char *v = argv[i+1];
        if (!strcmp(argv[i], "--target")) target = v;
        else if (!strcmp(argv[i], "--count")) count = number(v, 1, 100);
        else if (!strcmp(argv[i], "--delay")) delay = number(v, 0, 60000);
        else if (!strcmp(argv[i], "--timeout")) timeout = number(v, 1, 60000);
        else usage(2);
    }
    struct sockaddr_in dst = { .sin_family = AF_INET };
    if (!target || inet_pton(AF_INET, target, &dst.sin_addr) != 1) usage(2);
    unsigned int ip = ntohl(dst.sin_addr.s_addr);
    if (!(ip >> 24) || (ip >> 24) >= 224) usage(2);
    int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_ICMP);
    if (fd < 0) {
        perror("ICMP socket (check net.ipv4.ping_group_range)");
        return 2;
    }
    if (connect(fd, (struct sockaddr *)&dst, sizeof dst)) {
        perror("connect");
        return 2;
    }
    printf("%s | hold %d ms | budget %d ms\n", target, delay, timeout);
    int late = 0, missing = 0;
    for (int i = 1; i <= count; i++) {
        double rtt, total;
        int result = probe(fd, i, delay, timeout, &rtt, &total);
        if (result == ERROR) {
            perror("ICMP probe");
            return 2;
        }
        if (result == TIMEOUT) {
            printf("%3d | TIMEOUT\n", i);
            missing++;
        } else {
            late += result == LATE;
            printf("%3d | %-8s | RTT %.2f ms | total %.2f ms\n",
                   i, result == LATE ? "LATE" : "RECEIVED", rtt, total);
        }
        fflush(stdout);
        if (i < count) pause_ms(1000);
    }
    close(fd);
    printf("%d sent | %d replies (%d late) | %.1f%% unanswered\n",
           count, count - missing, late, 100.0 * missing / count);
    return (missing || late) ? 1 : 0;
}
#endif
