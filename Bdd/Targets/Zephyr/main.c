/* Bring-up application for the Zephyr BDD target.
 *
 * It proves what every later story on this target stands on: Zephyr builds for
 * the board, the library builds and links as a Zephyr module, the console
 * works in both directions, and a datagram from Zephyr's own network stack
 * reaches the collector. It prints a banner, logs once to the Null sender and
 * echoes each line it receives; the line "send" is echoed like any other and
 * then sends one RFC 5424 message to the collector over UDP, which the
 * library has no part in. */

#include "BddTargetLineAssembler.h"
#include "SolidSyslog.h"
#include "SolidSyslogConfig.h"
#include "SolidSyslogError.h"
#include "SolidSyslogNullSender.h"
#include "SolidSyslogNullStore.h"
#include "SolidSyslogPassthroughBuffer.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/net/net_ip.h>
#include <zephyr/net/socket.h>
#include <zephyr/sys/printk.h>
#include <zephyr/version.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>

enum
{
    COLLECTOR_PORT = 5514,
    CONSOLE_POLL_MILLISECONDS = 1
};

/* TIMESTAMP, PROCID, MSGID and STRUCTURED-DATA are all NILVALUE. */
static const char MESSAGE[] = "<134>1 - zephyr-bringup SolidSyslogBddTarget - - - reached the collector from Zephyr";
static const char SEND_COMMAND[] = "send";

static const struct device* const console = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
static struct BddTargetLineAssembler line;
static uint32_t errorsReported;

static inline void LogToNullSender(void);
static void CountErrorReported(void* context, const struct SolidSyslogErrorEvent* event);
static inline void AnswerLinesReceived(void);
static inline void AnswerLine(void);
static inline bool SendMessageToCollector(void);
static inline bool SendMessageFrom(int udpSocket);

int main(void)
{
    BddTargetLineAssembler_Reset(&line);
    printk("SolidSyslog Zephyr bring-up, Zephyr %s on %s\n", KERNEL_VERSION_STRING, CONFIG_BOARD_TARGET);
    LogToNullSender();
    printk("logger: maximum message size %u\n", (unsigned int) SOLIDSYSLOG_MAX_MESSAGE_SIZE);
    for (;;)
    {
        AnswerLinesReceived();
        k_msleep(CONSOLE_POLL_MILLISECONDS);
    }
    return 0;
}

/* Whatever the library reports while the logger is made and used is counted,
 * so the line printed says more than that the calls returned. */
static inline void LogToNullSender(void)
{
    struct SolidSyslogConfig config = {0};
    struct SolidSyslogMessage message = {
        .Facility = SOLIDSYSLOG_FACILITY_LOCAL0,
        .Severity = SOLIDSYSLOG_SEVERITY_INFORMATIONAL,
        .MessageId = "BRINGUP",
        .Msg = "logged from Zephyr",
    };
    struct SolidSyslog* logger = NULL;

    SolidSyslog_SetErrorHandler(CountErrorReported, NULL);
    config.Sender = SolidSyslogNullSender_Get();
    config.Buffer = SolidSyslogPassthroughBuffer_Create(config.Sender);
    config.Store = SolidSyslogNullStore_Get();
    logger = SolidSyslog_Create(&config);
    SolidSyslog_Log(logger, &message);
    printk("logger: logged to the Null sender, %u errors reported\n", (unsigned int) errorsReported);
}

static void CountErrorReported(void* context, const struct SolidSyslogErrorEvent* event)
{
    (void) context;
    (void) event;
    errorsReported++;
}

/* The console is polled, as the other QEMU targets' are. QEMU holds a byte
 * back until the one before it has been read, so none is lost between polls. */
static inline void AnswerLinesReceived(void)
{
    unsigned char received = 0U;
    while (uart_poll_in(console, &received) == 0)
    {
        if (BddTargetLineAssembler_Accept(&line, (char) received))
        {
            AnswerLine();
        }
    }
}

static inline void AnswerLine(void)
{
    printk("echo: %s\n", line.Text);
    if (strcmp(line.Text, SEND_COMMAND) == 0)
    {
        printk("send: %s\n", SendMessageToCollector() ? "sent" : "failed");
    }
}

static inline bool SendMessageToCollector(void)
{
    bool sent = false;
    int udpSocket = zsock_socket(NET_AF_INET, NET_SOCK_DGRAM, NET_IPPROTO_UDP);
    if (udpSocket >= 0)
    {
        sent = SendMessageFrom(udpSocket);
        (void) zsock_close(udpSocket);
    }
    return sent;
}

static inline bool SendMessageFrom(int udpSocket)
{
    bool sent = false;
    struct net_sockaddr_in collector = {.sin_family = NET_AF_INET, .sin_port = net_htons(COLLECTOR_PORT)};
    if (net_addr_pton(NET_AF_INET, CONFIG_NET_CONFIG_PEER_IPV4_ADDR, &collector.sin_addr) == 0)
    {
        size_t length = sizeof(MESSAGE) - 1U;
        ssize_t written =
            zsock_sendto(udpSocket, MESSAGE, length, 0, (const struct net_sockaddr*) &collector, sizeof(collector));
        sent = (written == (ssize_t) length);
    }
    return sent;
}
