/* The Zephyr BDD target.
 *
 * The platform-independent pipeline - the SolidSyslog lifecycle, the SD set,
 * the interactive `set` handler, the Service thread and the console glue -
 * lives in Bdd/Targets/Common/BddTargetFreeRtosPipeline, which the RTOS
 * targets share. This file keeps what is Zephyr's: the sender over the Zephyr
 * pack, and the RFC 5424 HOSTNAME read from the network interface.
 *
 * Zephyr's network configuration library gives the interface its static
 * address before main() runs (prj.conf, and boards/ for the addresses), so
 * there is no network to bring up here.
 *
 * The sender is UDP or TCP, chosen at the prompt. The TLS slot holds the
 * sender that says TLS is not built in, and the target has no store. */
#include "BddTargetBoard.h"
#include "BddTargetFreeRtosPipeline.h"
#include "BddTargetOsPrimitives.h"
#include "BddTargetSwitchConfig.h"
#include "BddTargetTlsSender.h"

#include "SolidSyslogHeaderField.h"
#include "SolidSyslogStreamSender.h"
#include "SolidSyslogSwitchingSender.h"
#include "SolidSyslogUdpSender.h"
#include "SolidSyslogZephyrAddress.h"
#include "SolidSyslogZephyrDatagram.h"
#include "SolidSyslogZephyrResolver.h"
#include "SolidSyslogZephyrStream.h"

#include <zephyr/net/net_if.h>
#include <zephyr/net/net_ip.h>

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

enum
{
    IPV4_TEXT_BYTES = sizeof("255.255.255.255")
};

static struct SolidSyslogResolver* resolver = NULL;
static struct SolidSyslogDatagram* datagram = NULL;
static struct SolidSyslogStream* tcpStream = NULL;
static struct SolidSyslogAddress* udpAddress = NULL;
static struct SolidSyslogAddress* tcpAddress = NULL;
static struct SolidSyslogSender* udpSender = NULL;
static struct SolidSyslogSender* tcpSender = NULL;
static struct SolidSyslogSender* switchingSender = NULL;

static struct SolidSyslogSender* BuildSender(void);
static void GetHostname(struct SolidSyslogHeaderField* field, void* context);
static void TeardownNetwork(void);
static bool HasNoStore(void);
static void UnmountNothing(void);

/* The collector is addressed by its number, the peer address the board's
 * settings give, until the target resolves a name. */
static const struct BddTargetFreeRtosPipelineConfig pipelineConfig = {
    .DefaultHost = CONFIG_NET_CONFIG_PEER_IPV4_ADDR,
    .BuildSender = BuildSender,
    .GetHostname = GetHostname,
    .TeardownNetwork = TeardownNetwork,
    .MountStore = HasNoStore,
    .UnmountStore = UnmountNothing,
    .WipeStore = HasNoStore,
};

int main(void)
{
    BddTargetBoard_Init();
    BddTargetFreeRtosPipeline_SetConfig(&pipelineConfig);
    BddTargetOsPrimitives_InitialiseOs();
    if (!BddTargetOsPrimitives_Spawn(
            BddTargetFreeRtosPipeline_InteractiveTask,
            "interactive",
            BDD_TARGET_INTERACTIVE_STACK_BYTES
        ))
    {
        BddTargetBoard_Exit(1);
    }
    if (!BddTargetOsPrimitives_Spawn(BddTargetFreeRtosPipeline_ServiceTask, "service", BDD_TARGET_SERVICE_STACK_BYTES))
    {
        BddTargetBoard_Exit(1);
    }
    BddTargetOsPrimitives_StartScheduler();
    return 0;
}

/* The Zephyr SwitchingSender: UDP, octet-framed TCP, and a TLS slot filled so
 * that the selector always has a sender to name. Default transport UDP. */
static struct SolidSyslogSender* BuildSender(void)
{
    resolver = SolidSyslogZephyrResolver_Create();
    datagram = SolidSyslogZephyrDatagram_Create(NULL);
    udpAddress = SolidSyslogZephyrAddress_Create();
    struct SolidSyslogUdpSenderConfig udpConfig = {
        .Resolver = resolver,
        .Datagram = datagram,
        .Address = udpAddress,
        .Endpoint = BddTargetFreeRtosPipeline_GetEndpoint,
        .EndpointVersion = BddTargetFreeRtosPipeline_GetEndpointVersion,
    };
    udpSender = SolidSyslogUdpSender_Create(&udpConfig);

    /* A NULL config leaves the stream's deadline at the
     * SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS tunable. */
    tcpStream = SolidSyslogZephyrStream_Create(NULL);
    tcpAddress = SolidSyslogZephyrAddress_Create();
    struct SolidSyslogStreamSenderConfig tcpConfig = {
        .Resolver = resolver,
        .Stream = tcpStream,
        .Address = tcpAddress,
        .Endpoint = BddTargetFreeRtosPipeline_GetEndpoint,
        .EndpointVersion = BddTargetFreeRtosPipeline_GetEndpointVersion,
    };
    tcpSender = SolidSyslogStreamSender_Create(&tcpConfig);

    static struct SolidSyslogSender* inners[BDD_TARGET_SWITCH_COUNT];
    inners[BDD_TARGET_SWITCH_UDP] = udpSender;
    inners[BDD_TARGET_SWITCH_TCP] = tcpSender;
    inners[BDD_TARGET_SWITCH_TLS] = BddTargetTlsSender_Create(resolver, false);
    struct SolidSyslogSwitchingSenderConfig switchConfig = {
        .Senders = inners,
        .SenderCount = BDD_TARGET_SWITCH_COUNT,
        .Selector = BddTargetSwitchConfig_Selector,
    };
    BddTargetSwitchConfig_SetByName("udp");
    switchingSender = SolidSyslogSwitchingSender_Create(&switchConfig);
    return switchingSender;
}

static void GetHostname(struct SolidSyslogHeaderField* field, void* context)
{
    /* RFC 5424 section 6.2.4 rung 2 (static IP), read back from the interface. */
    char text[IPV4_TEXT_BYTES];
    const struct net_in_addr* address = net_if_ipv4_get_global_addr(net_if_get_default(), NET_ADDR_PREFERRED);
    (void) context;
    if ((address != NULL) && (net_addr_ntop(NET_AF_INET, address, text, sizeof(text)) != NULL))
    {
        SolidSyslogHeaderField_PrintUsAscii(field, text, strlen(text));
    }
}

static void TeardownNetwork(void)
{
    SolidSyslogSwitchingSender_Destroy(switchingSender);
    BddTargetTlsSender_Destroy();
    SolidSyslogUdpSender_Destroy(udpSender);
    SolidSyslogStreamSender_Destroy(tcpSender);
    SolidSyslogZephyrStream_Destroy(tcpStream);
    SolidSyslogZephyrAddress_Destroy(udpAddress);
    SolidSyslogZephyrAddress_Destroy(tcpAddress);
    SolidSyslogZephyrDatagram_Destroy(datagram);
    SolidSyslogZephyrResolver_Destroy(resolver);
}

static bool HasNoStore(void)
{
    return false;
}

static void UnmountNothing(void)
{
}
