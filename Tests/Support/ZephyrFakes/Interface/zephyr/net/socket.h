/* A test stand-in for Zephyr's <zephyr/net/socket.h>.
 *
 * It supplies what the adapters under Platform/Zephyr/ call, spelt as Zephyr
 * 4.5 spells it, and depends on no SolidSyslog header. The subset can drift
 * from the real header; the Zephyr build of the BDD target compiles the same
 * adapters against the real one.
 */
#ifndef ZEPHYR_FAKES_ZEPHYR_NET_SOCKET_H_
#define ZEPHYR_FAKES_ZEPHYR_NET_SOCKET_H_

#include <zephyr/net/dns_resolve.h>
#include <zephyr/net/net_ip.h>

#ifdef __cplusplus
extern "C"
{
#endif

    /* Upstream the structure also carries the storage its pointers refer to.
     * The adapters read only the members below. */
    struct zsock_addrinfo
    {
        struct zsock_addrinfo* ai_next;
        int ai_flags;
        int ai_family;
        int ai_socktype;
        int ai_protocol;
        int ai_eflags;
        net_socklen_t ai_addrlen;
        struct net_sockaddr* ai_addr;
        char* ai_canonname;
    };

    int zsock_getaddrinfo(
        const char* host,
        const char* service,
        const struct zsock_addrinfo* hints,
        struct zsock_addrinfo** res
    );
    void zsock_freeaddrinfo(struct zsock_addrinfo* ai);

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_FAKES_ZEPHYR_NET_SOCKET_H_ */
