/* One console line for each change in the network link, so a pulled cable can
 * be told from a fault. Zephyr raises the interface up and down as the
 * Ethernet driver reports the carrier.
 *
 * The line is written whole under the console lock and not through stdio,
 * which belongs to the interactive thread; this runs on Zephyr's network
 * management thread. */
#include <zephyr/init.h>
#include <zephyr/net/net_event.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/net_mgmt.h>

#include <stdint.h>
#include <string.h>
#include <unistd.h>

static struct net_mgmt_event_callback linkCallback;

static int WatchTheLink(void);
static void ReportLinkChange(struct net_mgmt_event_callback* callback, uint64_t event, struct net_if* interface);

/* First at its level, ahead of Zephyr's network configuration, so the first
 * link is seen. Zephyr builds a section name from the priority, so it is
 * written as a number. */
SYS_INIT(WatchTheLink, APPLICATION, 0);

static int WatchTheLink(void)
{
    net_mgmt_init_event_callback(&linkCallback, ReportLinkChange, NET_EVENT_IF_UP | NET_EVENT_IF_DOWN);
    net_mgmt_add_event_callback(&linkCallback);
    return 0;
}

static void ReportLinkChange(struct net_mgmt_event_callback* callback, uint64_t event, struct net_if* interface)
{
    static const char LINK_UP[] = "[board] link up\n";
    static const char LINK_DOWN[] = "[board] link down\n";
    (void) callback;
    (void) interface;
    const char* line = (event == NET_EVENT_IF_UP) ? LINK_UP : LINK_DOWN;
    (void) write(STDOUT_FILENO, line, strlen(line));
}
