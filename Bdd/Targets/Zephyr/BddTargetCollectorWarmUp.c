/* Finds the way to the collector before the target shows its prompt, on a
 * board that is cabled to a real network.
 *
 * Zephyr asks once for the hardware address of a datagram's next hop and
 * holds the datagram meanwhile. With no answer it drops the datagram and
 * tells nobody. A run sends as soon as it has a prompt, which follows the
 * link coming up, when the far end of the cable may not yet answer.
 *
 * A TCP connection is retried until its next hop answers, so one is made to
 * the collector and closed. An answer of any kind, a refusal included, means
 * the address is known. With none the target starts all the same. */
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/net/socket.h>

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>

enum
{
    COLLECTOR_PORT = 5514,
    WARM_UP_MILLISECONDS = 5000,
    WARM_UP_INTERVAL_MILLISECONDS = 100
};

static int FindTheCollector(void);
static bool CollectorAnswers(const struct net_sockaddr_in* collector);

/* Last at its level, after Zephyr's network configuration has given the
 * interface its address. Zephyr builds a section name from the priority, so
 * it is written as a number. */
SYS_INIT(FindTheCollector, APPLICATION, 99);

static int FindTheCollector(void)
{
    struct net_sockaddr_in collector = {.sin_family = NET_AF_INET, .sin_port = net_htons(COLLECTOR_PORT)};
    if (zsock_inet_pton(NET_AF_INET, BDD_TARGET_COLLECTOR_HOST, &collector.sin_addr) == 1)
    {
        int64_t deadline = k_uptime_get() + WARM_UP_MILLISECONDS;
        while (!CollectorAnswers(&collector) && (k_uptime_get() < deadline))
        {
            (void) k_msleep(WARM_UP_INTERVAL_MILLISECONDS);
        }
    }
    return 0;
}

static bool CollectorAnswers(const struct net_sockaddr_in* collector)
{
    bool answered = false;
    int fd = zsock_socket(NET_AF_INET, NET_SOCK_STREAM, NET_IPPROTO_TCP);
    if (fd >= 0)
    {
        int result = zsock_connect(fd, (const struct net_sockaddr*) collector, (net_socklen_t) sizeof(*collector));
        answered = (result == 0) || (errno == ECONNREFUSED);
        (void) zsock_close(fd);
    }
    return answered;
}
