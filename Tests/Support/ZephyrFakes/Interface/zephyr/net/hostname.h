/* A test stand-in for Zephyr's <zephyr/net/hostname.h>.
 *
 * It supplies what the adapters under Platform/Zephyr/ call, spelt as Zephyr
 * 4.5 spells it, and depends on no SolidSyslog header. The subset can drift
 * from the real header; the Zephyr build of the BDD target compiles the same
 * adapters against the real one.
 */
#ifndef ZEPHYR_FAKES_ZEPHYR_NET_HOSTNAME_H_
#define ZEPHYR_FAKES_ZEPHYR_NET_HOSTNAME_H_

#ifdef __cplusplus
extern "C"
{
#endif

    /* Upstream's is a macro worked out from the build's configuration. The
     * stand-in takes the length CONFIG_NET_HOSTNAME_MAX_LEN defaults to. */
    enum
    {
        NET_HOSTNAME_MAX_LEN = 63
    };

    const char* net_hostname_get(void);

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_FAKES_ZEPHYR_NET_HOSTNAME_H_ */
