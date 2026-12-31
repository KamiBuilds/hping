# hping3 with delayping

This fork adds a standalone Linux IPv4 ICMP echo utility in [delayping](delayping/).
The original hping3 command and [upstream instructions](README) are unchanged.

## Build and try it on Fedora

```bash
sudo dnf install gcc make git
git clone https://github.com/KamiBuilds/hping.git
cd hping/delayping
make check
./delayping --target 127.0.0.1 --delay 500 --count 3 --timeout 2000
```

Replace the loopback address with a device in your lab. Try the same test with
`--timeout 250` to see replies marked LATE even on a fast connection.

## Read the results

Each probe waits locally before sending. The program measures total time from
the start of that wait and RTT from the send call. It leaves network settings
and other traffic alone. For example, a 500 ms hold and a 3 ms RTT take
roughly 503 ms total. This models a sender queue. It cannot simulate a packet
spending 500 ms inside a router.

| Option | Meaning | Range | Default |
| --- | --- | --- | --- |
| --target | One IPv4 address | Unicast | Required |
| --delay | Local hold before each send, ms | 0–60000 | 0 |
| --count | Number of probes | 1–100 | 4 |
| --timeout | Total budget and post-send observation window, ms | 1–60000 | 2000 |

- RECEIVED means the reply arrived within the total budget.
- LATE means the reply arrived after the budget. It counts as a reply.
- TIMEOUT means no matching reply was observed within the full timeout after sending.
  The extra listening time allows late replies to be detected even when the hold
  exceeds the budget. A timeout alone cannot tell you whether the request reached the host.

Probes run sequentially with a one-second pause between attempts.
Exit status is 0 for all on time, 1 for late or unanswered probes, and 2 for
invalid input or a system error.

The kernel must allow ICMP datagram sockets for your group. If access is
denied, compare `id -G` with `sysctl net.ipv4.ping_group_range`.
The offline tests use local datagram sockets and require no network access.

New code uses GPL-2.0-only. See [COPYING](COPYING) for upstream licensing.
