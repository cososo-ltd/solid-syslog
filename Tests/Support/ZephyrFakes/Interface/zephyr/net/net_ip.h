/* A test stand-in for Zephyr's <zephyr/net/net_ip.h>.
 *
 * It supplies what the adapters under Platform/Zephyr/ call, spelt as Zephyr
 * 4.5 spells it, and depends on no SolidSyslog header. The subset can drift
 * from the real header; the Zephyr build of the BDD target compiles the same
 * adapters against the real one.
 */
#ifndef ZEPHYR_FAKES_ZEPHYR_NET_NET_IP_H_
#define ZEPHYR_FAKES_ZEPHYR_NET_NET_IP_H_

#include <stdint.h>
#include <string.h>

#ifndef __cplusplus
#include <stdalign.h>
#endif

#ifdef __cplusplus
extern "C"
{
#endif

/* Macros because they are macros upstream. */
/* NOLINTBEGIN(cppcoreguidelines-macro-to-enum,modernize-macro-to-enum) */
#define NET_PF_UNSPEC 0
#define NET_PF_INET 1
#define NET_PF_INET6 2
#define NET_AF_UNSPEC NET_PF_UNSPEC
#define NET_AF_INET NET_PF_INET
#define NET_AF_INET6 NET_PF_INET6

    /* NOLINTEND(cppcoreguidelines-macro-to-enum,modernize-macro-to-enum) */

    enum net_ip_protocol
    {
        NET_IPPROTO_IP = 0,
        NET_IPPROTO_TCP = 6,
        NET_IPPROTO_UDP = 17,
        NET_IPPROTO_IPV6 = 41,
        NET_IPPROTO_TLS_1_2 = 258
    };

    enum net_sock_type
    {
        NET_SOCK_STREAM = 1,
        NET_SOCK_DGRAM
    };

    typedef unsigned short int net_sa_family_t;
    typedef uint32_t net_socklen_t;

    /* Upstream this is a union of views onto the same four bytes. The adapters
     * use the one member. */
    struct net_in_addr
    {
        uint32_t s_addr;
    };

    struct net_sockaddr_in
    {
        net_sa_family_t sin_family;
        uint16_t sin_port;
        struct net_in_addr sin_addr;
    };

    /* Upstream this too is a union of views, onto the same sixteen bytes. Its
     * widest view is of 32-bit words, which is what aligns the type and the
     * socket address that holds it. The adapters use the one view, so the
     * alignment is stated here in its place. */
    struct net_in6_addr
    {
        alignas(uint32_t) uint8_t s6_addr[16];
    };

    /* Declared in every configuration upstream, as here: a build without IPv6
     * still has the type. */
    struct net_sockaddr_in6
    {
        net_sa_family_t sin6_family;
        uint16_t sin6_port;
        struct net_in6_addr sin6_addr;
        uint8_t sin6_scope_id;
    };

    struct net_sockaddr
    {
        net_sa_family_t sa_family;
        char data[sizeof(struct net_sockaddr_in6) - sizeof(net_sa_family_t)];
    };

    static inline struct net_sockaddr_in* net_sin(const struct net_sockaddr* addr)
    {
        return (struct net_sockaddr_in*) addr;
    }

    static inline struct net_sockaddr_in6* net_sin6(const struct net_sockaddr* addr)
    {
        return (struct net_sockaddr_in6*) addr;
    }

    /* Byte-order macros upstream. Functions here, written so that they answer
     * the same on a host of either byte order. */
    static inline uint16_t net_htons(uint16_t host)
    {
        const uint8_t bytes[2] = {(uint8_t) (host >> 8), (uint8_t) (host & 0xFFU)};
        uint16_t network = 0;
        (void) memcpy(&network, bytes, sizeof(network));
        return network;
    }

    static inline uint32_t net_htonl(uint32_t host)
    {
        const uint8_t bytes[4] = {
            (uint8_t) (host >> 24),
            (uint8_t) ((host >> 16) & 0xFFU),
            (uint8_t) ((host >> 8) & 0xFFU),
            (uint8_t) (host & 0xFFU)
        };
        uint32_t network = 0;
        (void) memcpy(&network, bytes, sizeof(network));
        return network;
    }

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_FAKES_ZEPHYR_NET_NET_IP_H_ */
