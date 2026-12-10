/* The Zephyr BDD target.
 *
 * The platform-independent pipeline - the SolidSyslog lifecycle, the SD set,
 * the interactive `set` handler, the Service thread and the console glue -
 * lives in Bdd/Targets/Common/BddTargetRtosPipeline, which the RTOS
 * targets share. This file keeps what is Zephyr's: the sender over the Zephyr
 * pack, and the pack's callback for the RFC 5424 HOSTNAME.
 *
 * Zephyr's network configuration library gives the interface its static
 * address before main() runs (prj.conf, and boards/ for the addresses), so
 * there is no network to bring up here.
 *
 * The sender is UDP or TCP, chosen at the prompt. The TLS slot holds the
 * sender that says TLS is not built in. The store is where BddTargetStore
 * keeps it. */
#include "BddTargetBoard.h"
#include "BddTargetCountingNorFlash.h"
#include "BddTargetIsolatedCaller.h"
#include "BddTargetMtlsConfig.h"
#include "BddTargetRtosPipeline.h"
#include "BddTargetOsPrimitives.h"
#include "BddTargetStore.h"
#include "BddTargetSwitchConfig.h"
#include "BddTargetTlsConfig.h"
#include "BddTargetTlsSender.h"

#include "SolidSyslogStreamSender.h"
#include "SolidSyslogSwitchingSender.h"
#include "SolidSyslogUdpSender.h"
#include "SolidSyslogZephyrAddress.h"
#include "SolidSyslogZephyrDatagram.h"
#include "SolidSyslogZephyrHostname.h"
#include "SolidSyslogZephyrResolver.h"
#include "SolidSyslogZephyrStream.h"

#include <stdbool.h>
#include <stddef.h>

static struct SolidSyslogResolver* resolver = NULL;
static struct SolidSyslogDatagram* datagram = NULL;
static struct SolidSyslogStream* tcpStream = NULL;
static struct SolidSyslogAddress* udpAddress = NULL;
static struct SolidSyslogAddress* tcpAddress = NULL;
static struct SolidSyslogSender* udpSender = NULL;
static struct SolidSyslogSender* tcpSender = NULL;
static struct SolidSyslogSender* switchingSender = NULL;

static struct SolidSyslogSender* BuildSender(void);
static void TeardownNetwork(void);

/* The collector is addressed as the build says: by the name the harness gives
 * it where the board has a DNS server to ask, and by its address otherwise. */
static const struct BddTargetRtosPipelineConfig pipelineConfig = {
    .DefaultHost = BDD_TARGET_COLLECTOR_HOST,
    .BuildSender = BuildSender,
    .GetHostname = SolidSyslogZephyr_GetHostname,
    .TeardownNetwork = TeardownNetwork,
    .MountStore = BddTargetStore_Mount,
    .UnmountStore = BddTargetStore_Unmount,
    .WipeStore = BddTargetStore_Wipe,
    .CreateStoreBlockDevice = BddTargetStore_CreateBlockDevice,
    .DestroyStoreBlockDevice = BddTargetStore_DestroyBlockDevice,
    .DescribeStoreMedium = BddTargetCountingNorFlash_Describe,
    .RunIsolatedCaller = BddTargetIsolatedCaller_Run,
};

int main(void)
{
    BddTargetBoard_Init();
    BddTargetRtosPipeline_SetConfig(&pipelineConfig);
    BddTargetTlsConfig_SetHost(BDD_TARGET_COLLECTOR_HOST);
    BddTargetMtlsConfig_SetHost(BDD_TARGET_COLLECTOR_HOST);
    BddTargetOsPrimitives_InitialiseOs();
    if (!BddTargetOsPrimitives_Spawn(
            BddTargetRtosPipeline_InteractiveTask,
            "interactive",
            BDD_TARGET_INTERACTIVE_STACK_BYTES
        ))
    {
        BddTargetBoard_Exit(1);
    }
    if (!BddTargetOsPrimitives_Spawn(BddTargetRtosPipeline_ServiceTask, "service", BDD_TARGET_SERVICE_STACK_BYTES))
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
        .Endpoint = BddTargetRtosPipeline_GetEndpoint,
        .EndpointVersion = BddTargetRtosPipeline_GetEndpointVersion,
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
        .Endpoint = BddTargetRtosPipeline_GetEndpoint,
        .EndpointVersion = BddTargetRtosPipeline_GetEndpointVersion,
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
