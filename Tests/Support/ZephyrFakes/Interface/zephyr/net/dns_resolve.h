/* A test stand-in for Zephyr's <zephyr/net/dns_resolve.h>.
 *
 * It supplies what the adapters under Platform/Zephyr/ call, spelt as Zephyr
 * 4.5 spells it, and depends on no SolidSyslog header. The subset can drift
 * from the real header; the Zephyr build of the BDD target compiles the same
 * adapters against the real one.
 */
#ifndef ZEPHYR_FAKES_ZEPHYR_NET_DNS_RESOLVE_H_
#define ZEPHYR_FAKES_ZEPHYR_NET_DNS_RESOLVE_H_

#ifdef __cplusplus
extern "C"
{
#endif

    enum dns_resolve_status
    {
        DNS_EAI_BADFLAGS = -1,
        DNS_EAI_NONAME = -2,
        DNS_EAI_AGAIN = -3,
        DNS_EAI_FAIL = -4,
        DNS_EAI_NODATA = -5,
        DNS_EAI_FAMILY = -6,
        DNS_EAI_SOCKTYPE = -7,
        DNS_EAI_SERVICE = -8,
        DNS_EAI_ADDRFAMILY = -9,
        DNS_EAI_MEMORY = -10,
        DNS_EAI_SYSTEM = -11,
        DNS_EAI_OVERFLOW = -12
    };

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_FAKES_ZEPHYR_NET_DNS_RESOLVE_H_ */
