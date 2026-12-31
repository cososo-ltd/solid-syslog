/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogAddressChoice.h"
#include "SolidSyslogDatagram.h"
#include "SolidSyslogEndpoint.h"
#include "SolidSyslogEndpointHostPrivate.h"
#include "SolidSyslogError.h"
#include "SolidSyslogFormatter.h"
#include "SolidSyslogNullSender.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogResolver.h"
#include "SolidSyslogSenderCategories.h"
#include "SolidSyslogSenderDefinition.h"
#include "SolidSyslogSenderHealth.h"
#include "SolidSyslogTransport.h"
#include "SolidSyslogUdpPayload.h"
#include "SolidSyslogUdpSender.h"
#include "SolidSyslogUdpSenderErrors.h"
#include "SolidSyslogUdpSenderPrivate.h"

struct SolidSyslogFormatter;

const struct SolidSyslogErrorSource SolidSyslogUdpSenderErrorSource = {"UdpSender", SolidSyslogUdpSenderErrors_Name};

static bool UdpSender_Send(struct SolidSyslogSender* base, const void* buffer, size_t size);
static void UdpSender_Disconnect(struct SolidSyslogSender* base);

static inline struct SolidSyslogUdpSender* UdpSender_SelfFromBase(struct SolidSyslogSender* base);
static inline enum SolidSyslogDatagramSendResult UdpSender_Deliver(
    struct SolidSyslogUdpSender* self,
    const void* buffer,
    size_t size
);
static inline bool UdpSender_WasDiscarded(enum SolidSyslogDatagramSendResult outcome);
static inline void UdpSender_UpdateDeliveryHealth(struct SolidSyslogUdpSender* self, bool delivered);
static inline bool UdpSender_Reconcile(struct SolidSyslogUdpSender* self);
static inline void UdpSender_DisconnectIfStale(struct SolidSyslogUdpSender* self);
static inline bool UdpSender_EnsureConnected(struct SolidSyslogUdpSender* self);
static inline bool UdpSender_Connected(const struct SolidSyslogUdpSender* self);
static bool UdpSender_Connect(struct SolidSyslogUdpSender* self);
static inline uint16_t UdpSender_QueryEndpointPort(
    struct SolidSyslogUdpSender* self,
    struct SolidSyslogFormatter* hostFormatter
);
static inline bool UdpSender_OpenSocket(struct SolidSyslogUdpSender* self);
static bool UdpSender_ResolveDestination(struct SolidSyslogUdpSender* self, const char* host, uint16_t port);
static inline struct SolidSyslogAddress* UdpSender_Address(struct SolidSyslogUdpSender* self);
static inline void UdpSender_CloseSocket(struct SolidSyslogUdpSender* self);
static inline enum SolidSyslogDatagramSendResult UdpSender_TransmitDatagram(
    struct SolidSyslogUdpSender* self,
    const void* buffer,
    size_t size
);
static inline enum SolidSyslogDatagramSendResult UdpSender_SendTo(
    struct SolidSyslogUdpSender* self,
    const void* buffer,
    size_t size
);
static inline bool UdpSender_FailureWasOversize(struct SolidSyslogUdpSender* self, size_t size);
static inline enum SolidSyslogDatagramSendResult UdpSender_RetryAfterOversize(
    struct SolidSyslogUdpSender* self,
    const void* buffer,
    size_t size
);
static inline void UdpSender_ReportRecordTooLarge(struct SolidSyslogUdpSender* self);
static uint32_t UdpSender_NilEndpointVersion(void* context);

void SolidSyslogUdpSender_Initialise(struct SolidSyslogSender* base, const struct SolidSyslogUdpSenderConfig* config)
{
    struct SolidSyslogUdpSender* self = UdpSender_SelfFromBase(base);
    self->Base.Send = UdpSender_Send;
    self->Base.Disconnect = UdpSender_Disconnect;
    self->Config = *config;
    if (self->Config.EndpointVersion == NULL)
    {
        self->Config.EndpointVersion = UdpSender_NilEndpointVersion;
    }
    self->Connected = false;
    self->DeliveryHealthy = true;
    self->RecordTooLargeReported = false;
    self->LastEndpointVersion = 0;
}

void SolidSyslogUdpSender_Cleanup(struct SolidSyslogSender* base)
{
    /* Disconnect first so the live Config.Datagram is still reachable; then overwrite the
     * abstract base with the shared NullSender vtable so use-after-destroy is a safe
     * no-op rather than a NULL-fn-pointer crash. Derived fields are private to this TU
     * so the next SolidSyslogUdpSender_Initialise overwrites them; no need to wipe here. */
    UdpSender_Disconnect(base);
    *base = *SolidSyslogNullSender_Get();
}

static bool UdpSender_Send(struct SolidSyslogSender* base, const void* buffer, size_t size)
{
    bool result = false;
    if (buffer == NULL)
    {
        UdpSender_Report(
            SOLIDSYSLOG_BAD_ARGUMENT_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_ARGUMENT,
            SOLIDSYSLOG_UDP_SENDER_ERROR_SEND_NULL_BUFFER
        );
    }
    else
    {
        struct SolidSyslogUdpSender* self = UdpSender_SelfFromBase(base);
        enum SolidSyslogDatagramSendResult outcome = UdpSender_Deliver(self, buffer, size);
        if (!UdpSender_WasDiscarded(outcome))
        {
            UdpSender_UpdateDeliveryHealth(self, outcome == SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT);
        }
        result = outcome != SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED;
    }
    return result;
}

static inline enum SolidSyslogDatagramSendResult UdpSender_Deliver(
    struct SolidSyslogUdpSender* self,
    const void* buffer,
    size_t size
)
{
    enum SolidSyslogDatagramSendResult outcome = SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED;
    if (UdpSender_Reconcile(self))
    {
        outcome = UdpSender_TransmitDatagram(self, buffer, size);
    }
    return outcome;
}

/* A record still refused for size once trimmed has been discarded: it reached
 * nobody, so it says nothing about delivery health either way. */
static inline bool UdpSender_WasDiscarded(enum SolidSyslogDatagramSendResult outcome)
{
    return outcome == SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE;
}

/* Driven only from the genuine delivery path - a NULL-buffer argument error
 * never touches the delivery-health edge. */
static inline void UdpSender_UpdateDeliveryHealth(struct SolidSyslogUdpSender* self, bool delivered)
{
    static const struct SolidSyslogSenderHealthReporter reporter = {
        .Source = &SolidSyslogUdpSenderErrorSource,
        .FailedDetail = (int32_t) SOLIDSYSLOG_UDP_SENDER_ERROR_DELIVERY_FAILED,
        .RestoredDetail = (int32_t) SOLIDSYSLOG_UDP_SENDER_ERROR_DELIVERY_RESTORED
    };
    SolidSyslogSenderHealth_Update(&self->DeliveryHealthy, delivered, &reporter);
}

static void UdpSender_Disconnect(struct SolidSyslogSender* base)
{
    struct SolidSyslogUdpSender* self = UdpSender_SelfFromBase(base);

    if (UdpSender_Connected(self))
    {
        UdpSender_CloseSocket(self);
    }
}

static inline struct SolidSyslogUdpSender* UdpSender_SelfFromBase(struct SolidSyslogSender* base)
{
    return (struct SolidSyslogUdpSender*) base;
}

static inline bool UdpSender_Reconcile(struct SolidSyslogUdpSender* self)
{
    UdpSender_DisconnectIfStale(self);
    return UdpSender_EnsureConnected(self);
}

static inline void UdpSender_DisconnectIfStale(struct SolidSyslogUdpSender* self)
{
    uint32_t version = self->Config.EndpointVersion(self->Config.EndpointContext);

    if (version != self->LastEndpointVersion)
    {
        UdpSender_Disconnect(&self->Base);
        self->LastEndpointVersion = version;
    }
}

static inline bool UdpSender_EnsureConnected(struct SolidSyslogUdpSender* self)
{
    return UdpSender_Connected(self) || UdpSender_Connect(self);
}

static inline bool UdpSender_Connected(const struct SolidSyslogUdpSender* self)
{
    return self->Connected;
}

static bool UdpSender_Connect(struct SolidSyslogUdpSender* self)
{
    SolidSyslogFormatterStorage hostStorage[SOLIDSYSLOG_FORMATTER_STORAGE_SIZE(SOLIDSYSLOG_MAX_HOST_SIZE)];
    struct SolidSyslogFormatter* hostFormatter = SolidSyslogFormatter_Create(hostStorage, SOLIDSYSLOG_MAX_HOST_SIZE);
    uint16_t port = UdpSender_QueryEndpointPort(self, hostFormatter);
    const char* host = SolidSyslogFormatter_AsFormattedBuffer(hostFormatter);

    if (UdpSender_OpenSocket(self) && UdpSender_ResolveDestination(self, host, port))
    {
        self->Connected = true;
    }
    else
    {
        UdpSender_CloseSocket(self);
    }
    return UdpSender_Connected(self);
}

static inline uint16_t UdpSender_QueryEndpointPort(
    struct SolidSyslogUdpSender* self,
    struct SolidSyslogFormatter* hostFormatter
)
{
    struct SolidSyslogEndpointHost hostSink;
    SolidSyslogEndpointHost_FromFormatter(&hostSink, hostFormatter);
    struct SolidSyslogEndpoint endpoint = {.Host = &hostSink, .Port = 0};
    self->Config.Endpoint(&endpoint, self->Config.EndpointContext);
    return endpoint.Port;
}

static inline bool UdpSender_OpenSocket(struct SolidSyslogUdpSender* self)
{
    return SolidSyslogDatagram_Open(self->Config.Datagram);
}

/* Always the first address a lookup gives: a datagram has no dependable sign
 * that an address failed, so there is nothing to move on from. */
static bool UdpSender_ResolveDestination(struct SolidSyslogUdpSender* self, const char* host, uint16_t port)
{
    return SolidSyslogResolver_Resolve(
        self->Config.Resolver,
        SOLIDSYSLOG_TRANSPORT_UDP,
        host,
        port,
        SOLIDSYSLOG_ADDRESS_CHOICE_FIRST,
        UdpSender_Address(self)
    );
}

static inline struct SolidSyslogAddress* UdpSender_Address(struct SolidSyslogUdpSender* self)
{
    return self->Config.Address;
}

static inline void UdpSender_CloseSocket(struct SolidSyslogUdpSender* self)
{
    SolidSyslogDatagram_Close(self->Config.Datagram);
    self->Connected = false;
}

/* SENT and FAILED as the datagram answered; OVERSIZE only for a record that
 * could not be sent even trimmed, and has been discarded. */
static inline enum SolidSyslogDatagramSendResult UdpSender_TransmitDatagram(
    struct SolidSyslogUdpSender* self,
    const void* buffer,
    size_t size
)
{
    enum SolidSyslogDatagramSendResult result = UdpSender_SendTo(self, buffer, size);
    if ((result == SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED) && UdpSender_FailureWasOversize(self, size))
    {
        result = SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE;
    }
    if (result == SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE)
    {
        result = UdpSender_RetryAfterOversize(self, buffer, size);
    }
    return result;
}

/* A datagram handed to the network, whole or trimmed, ends a run of records
 * too large to send. */
static inline enum SolidSyslogDatagramSendResult UdpSender_SendTo(
    struct SolidSyslogUdpSender* self,
    const void* buffer,
    size_t size
)
{
    enum SolidSyslogDatagramSendResult result =
        SolidSyslogDatagram_SendTo(self->Config.Datagram, buffer, size, UdpSender_Address(self));
    if (result == SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT)
    {
        self->RecordTooLargeReported = false;
    }
    return result;
}

/* An implementation that cannot distinguish an over-large datagram reports
 * FAILED for one, which SolidSyslogDatagram.h permits, so a failure is
 * reclassified as OVERSIZE where the record could not have fitted. Asking
 * MaxPayload only once a send has failed keeps the query off the success
 * path, and the size test leaves a genuine failure on a record that does fit
 * to be retried whole. Zero says the implementation cannot report what the
 * path carries, so nothing is inferred from it. */
static inline bool UdpSender_FailureWasOversize(struct SolidSyslogUdpSender* self, size_t size)
{
    size_t maxPayload = SolidSyslogDatagram_MaxPayload(self->Config.Datagram);
    return (maxPayload > 0U) && (size > maxPayload);
}

static inline enum SolidSyslogDatagramSendResult UdpSender_RetryAfterOversize(
    struct SolidSyslogUdpSender* self,
    const void* buffer,
    size_t size
)
{
    size_t maxPayload = SolidSyslogDatagram_MaxPayload(self->Config.Datagram);
    size_t clipLimit = (size < maxPayload) ? size : maxPayload;
    size_t trimmed = SolidSyslogUdpPayload_TrimToCodepointBoundary((const uint8_t*) buffer, clipLimit);
    /* A trim that leaves nothing stands for a refusal: the path cannot carry
     * the record at all. */
    enum SolidSyslogDatagramSendResult result = SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE;
    if (trimmed > 0U)
    {
        result = UdpSender_SendTo(self, buffer, trimmed);
    }
    if (result == SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE)
    {
        /* Still refused for size, so trying again cannot help: the record is
         * discarded, so Service does not loop on an undeliverable, and the
         * loss is reported. */
        UdpSender_ReportRecordTooLarge(self);
    }
    return result;
}

/* One report stands for a run of records the path would not carry. */
static inline void UdpSender_ReportRecordTooLarge(struct SolidSyslogUdpSender* self)
{
    if (!self->RecordTooLargeReported)
    {
        UdpSender_Report(
            SOLIDSYSLOG_SEVERITY_ERROR,
            SOLIDSYSLOG_CAT_SENDER_RECORDS_LOST,
            SOLIDSYSLOG_UDP_SENDER_ERROR_RECORD_TOO_LARGE
        );
        self->RecordTooLargeReported = true;
    }
}

static uint32_t UdpSender_NilEndpointVersion(void* context)
{
    (void) context;
    return 0;
}
