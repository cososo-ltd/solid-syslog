/* A test stand-in for Zephyr's <zephyr/net/socket.h>.
 *
 * It supplies what the adapters under Platform/Zephyr/ call, spelt as Zephyr
 * 4.5 spells it, and depends on no SolidSyslog header. The subset can drift
 * from the real header; the Zephyr build of the BDD target compiles the same
 * adapters against the real one.
 */
#ifndef ZEPHYR_FAKES_ZEPHYR_NET_SOCKET_H_
#define ZEPHYR_FAKES_ZEPHYR_NET_SOCKET_H_

#include <stddef.h>

#include <zephyr/kernel.h>
#include <zephyr/net/dns_resolve.h>
#include <zephyr/net/net_ip.h>
#include <zephyr/sys/fdtable.h>

/* Zephyr takes ssize_t from the C library, and one host compiler has none. */
#if defined(_MSC_VER)
#include <stdint.h>
typedef intptr_t ssize_t;
#else
#include <sys/types.h>
#endif

#ifdef __cplusplus
extern "C"
{
#endif

#define ZSOCK_MSG_DONTWAIT 0x40
#define ZSOCK_AI_NUMERICHOST 0x4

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

    int zsock_socket(int family, int type, int proto);
    int zsock_close(int sock);
    ssize_t zsock_sendto(
        int sock,
        const void* buf,
        size_t len,
        int flags,
        const struct net_sockaddr* dest_addr,
        net_socklen_t addrlen
    );

    int zsock_getaddrinfo(
        const char* host,
        const char* service,
        const struct zsock_addrinfo* hints,
        struct zsock_addrinfo** res
    );
    void zsock_freeaddrinfo(struct zsock_addrinfo* ai);

    int zsock_connect(int sock, const struct net_sockaddr* addr, net_socklen_t addrlen);

    /* Upstream this is a macro over a variadic wrapper, called with one int. */
    int zsock_fcntl(int sock, int cmd, int flags);

#define ZSOCK_POLLIN 1
#define ZSOCK_POLLOUT 4
#define ZSOCK_POLLERR 8
#define ZSOCK_POLLHUP 0x10
#define ZSOCK_POLLNVAL 0x20

    struct zsock_pollfd
    {
        int fd;
        short events;
        short revents;
    };

    int zsock_poll(struct zsock_pollfd* fds, int nfds, int timeout);

#define ZSOCK_SOL_SOCKET 1
#define ZSOCK_SO_ERROR 4

    int zsock_getsockopt(int sock, int level, int optname, void* optval, net_socklen_t* optlen);

    ssize_t zsock_recv(int sock, void* buf, size_t max_len, int flags);

#define ZSOCK_SO_KEEPALIVE 9

#define ZSOCK_IP_MTU 14

#define ZSOCK_IPV6_MTU 24

#define ZSOCK_TCP_NODELAY 1
#define ZSOCK_TCP_KEEPIDLE 2
#define ZSOCK_TCP_KEEPINTVL 3
#define ZSOCK_TCP_KEEPCNT 4

    int zsock_setsockopt(int sock, int level, int optname, const void* optval, net_socklen_t optlen);

#define ZSOCK_SOL_TLS 282

#define ZSOCK_TLS_SEC_TAG_LIST 1
#define ZSOCK_TLS_HOSTNAME 2
#define ZSOCK_TLS_PEER_VERIFY 5
#define ZSOCK_TLS_CERT_VERIFY_CALLBACK 20

#define ZSOCK_TLS_PEER_VERIFY_OPTIONAL 1
#define ZSOCK_TLS_PEER_VERIFY_REQUIRED 2

    struct zsock_tls_cert_verify_cb
    {
        void* cb;
        void* ctx;
    };

    int zsock_send_all(int sock, const void* buf, size_t len, int flags, k_timeout_t timeout, size_t* sent_len);

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_FAKES_ZEPHYR_NET_SOCKET_H_ */
