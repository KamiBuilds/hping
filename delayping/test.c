#define UNIT_TEST
#include "delayping.c"
#include <assert.h>

int main(void)
{
    int f[2];
    assert(socketpair(AF_UNIX, SOCK_DGRAM, 0, f) == 0);
    struct icmphdr reply = { .type = ICMP_ECHOREPLY };
    double rtt, total;
    for (int i = 1; i <= 2; i++) {
        reply.un.echo.sequence = htons(i);
        assert(send(f[1], &reply, sizeof reply, 0) == sizeof reply);
        int result = probe(f[0], i, 25, i == 1 ? 1000 : 10, &rtt, &total);
        assert(result == (i == 1 ? RECEIVED : LATE));
        assert(total - rtt >= 24);
        struct icmphdr req;
        assert(recv(f[1], &req, sizeof req, 0) == sizeof req);
        assert(req.type == ICMP_ECHO && req.un.echo.sequence == htons(i));
    }
    assert(send(f[1], &reply, sizeof reply, 0) == sizeof reply);
    assert(probe(f[0], 3, 0, 10, &rtt, &total) == TIMEOUT);
    close(f[0]);
    close(f[1]);
    puts("Timing, late reply, stale sequence and timeout checks passed.");
}
