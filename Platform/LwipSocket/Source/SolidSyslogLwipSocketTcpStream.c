/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "lwip/opt.h"

#if LWIP_SOCKET && LWIP_TCP && LWIP_SOCKET_SELECT

#include "lwip/errno.h"
#include "lwip/sockets.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogLwipSocketAddressPrivate.h"
#include "SolidSyslogLwipSocketTcpStreamErrors.h"
#include "SolidSyslogLwipSocketTcpStreamPrivate.h"
#include "SolidSyslogNullStream.h"
#include "SolidSyslogStreamCategories.h"
#include "SolidSyslogTunables.h"

const struct SolidSyslogErrorSource SolidSyslogLwipSocketTcpStreamErrorSource = {
    "LwipSocketTcpStream",
    SolidSyslogTcpStreamErrors_Name
};

struct SolidSyslogAddress;

enum
{
    INVALID_SOCKET = -1,
    MICROSECONDS_PER_MILLISECOND = 1000
};

static uint32_t LwipSocketTcpStream_NullConnectTimeoutGetter(void* context);
static inline bool LwipSocketTcpStream_ConfigProvidesGetter(const struct SolidSyslogLwipSocketTcpStreamConfig* config);

static bool LwipSocketTcpStream_Open(struct SolidSyslogStream* base, const struct SolidSyslogAddress* addr);
static bool LwipSocketTcpStream_TakeSocketAndConnect(
    struct SolidSyslogLwipSocketTcpStream* self,
    const struct SolidSyslogAddress* addr
);
static void LwipSocketTcpStream_OpenAbandoned(struct SolidSyslogStream* base);
static bool LwipSocketTcpStream_Send(struct SolidSyslogStream* base, const void* buffer, size_t size);
static SolidSyslogSsize LwipSocketTcpStream_Read(struct SolidSyslogStream* base, void* buffer, size_t size);
static SolidSyslogSsize LwipSocketTcpStream_Receive(
    struct SolidSyslogLwipSocketTcpStream* self,
    void* buffer,
    size_t size
);
static void LwipSocketTcpStream_Close(struct SolidSyslogStream* base);
static uint32_t LwipSocketTcpStream_Version(struct SolidSyslogStream* base);
static void LwipSocketTcpStream_CloseSocket(struct SolidSyslogLwipSocketTcpStream* self);
static bool LwipSocketTcpStream_PeerIsStillThere(struct SolidSyslogLwipSocketTcpStream* self);
static bool LwipSocketTcpStream_WroteAllBytes(ssize_t sent, size_t expected);
static inline bool LwipSocketTcpStream_WouldBlock(int err);

static inline struct SolidSyslogLwipSocketTcpStream* LwipSocketTcpStream_SelfFromBase(struct SolidSyslogStream* base);
static void LwipSocketTcpStream_TakeSocket(struct SolidSyslogLwipSocketTcpStream* self, int family);
static void LwipSocketTcpStream_ApplySocketOptions(int fd);
static void LwipSocketTcpStream_ReportOptionRefused(void);
static inline bool LwipSocketTcpStream_IsSocketValid(int fd);
static bool LwipSocketTcpStream_ConnectOrCloseOnFailure(
    struct SolidSyslogLwipSocketTcpStream* self,
    const struct SolidSyslogAddress* addr
);
static bool LwipSocketTcpStream_Connect(
    struct SolidSyslogLwipSocketTcpStream* self,
    const struct SolidSyslogAddress* addr
);
static bool LwipSocketTcpStream_WaitForConnectCompletion(
    struct SolidSyslogLwipSocketTcpStream* self,
    long timeoutMicros
);
static long LwipSocketTcpStream_ResolveConnectTimeoutMicros(struct SolidSyslogLwipSocketTcpStream* self);
static bool LwipSocketTcpStream_ReadDeferredConnectError(struct SolidSyslogLwipSocketTcpStream* self);
static bool LwipSocketTcpStream_ReadSocketError(int fd, int* code);
static void LwipSocketTcpStream_ReportConnectFailure(
    struct SolidSyslogLwipSocketTcpStream* self,
    enum SolidSyslogSeverity severity,
    enum SolidSyslogTcpStreamErrors detail
);
static void LwipSocketTcpStream_ReportConnectFailureWithErrno(
    struct SolidSyslogLwipSocketTcpStream* self,
    enum SolidSyslogSeverity severity,
    enum SolidSyslogTcpStreamErrors detail,
    int nativeErrno
);
static void LwipSocketTcpStream_ReportUnfinishedWait(
    struct SolidSyslogLwipSocketTcpStream* self,
    int selectResult,
    int selectErrno
);
static inline bool LwipSocketTcpStream_WaitTimedOut(int selectResult);
static inline bool LwipSocketTcpStream_IsRemoteConnectError(int connectErrno);

void SolidSyslogLwipSocketTcpStream_Initialise(
    struct SolidSyslogStream* base,
    const struct SolidSyslogLwipSocketTcpStreamConfig* config
)
{
    struct SolidSyslogLwipSocketTcpStream* self = LwipSocketTcpStream_SelfFromBase(base);
    self->Base.Open = LwipSocketTcpStream_Open;
    self->Base.OpenAbandoned = LwipSocketTcpStream_OpenAbandoned;
    self->Base.Send = LwipSocketTcpStream_Send;
    self->Base.Read = LwipSocketTcpStream_Read;
    self->Base.Close = LwipSocketTcpStream_Close;
    self->Base.Version = LwipSocketTcpStream_Version;
    self->Fd = INVALID_SOCKET;
    self->OpenHealth = (struct SolidSyslogStreamOpenHealth) {0};
    self->Config.GetConnectTimeoutMs = LwipSocketTcpStream_NullConnectTimeoutGetter;
    self->Config.ConnectTimeoutContext = NULL;
    if (LwipSocketTcpStream_ConfigProvidesGetter(config) == true)
    {
        self->Config = *config;
    }
}

static inline bool LwipSocketTcpStream_ConfigProvidesGetter(const struct SolidSyslogLwipSocketTcpStreamConfig* config)
{
    return (config != NULL) && (config->GetConnectTimeoutMs != NULL);
}

/* Null Object substituted when the integrator installs no getter - the bounded
 * wait then has one code path whether or not runtime tuning was wired. */
static uint32_t LwipSocketTcpStream_NullConnectTimeoutGetter(void* context)
{
    (void) context;
    return (uint32_t) SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS;
}

void SolidSyslogLwipSocketTcpStream_Cleanup(struct SolidSyslogStream* base)
{
    LwipSocketTcpStream_CloseSocket(LwipSocketTcpStream_SelfFromBase(base));
    /* Overwrite the abstract base with the shared NullStream vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullStream_Get();
}

static bool LwipSocketTcpStream_Open(struct SolidSyslogStream* base, const struct SolidSyslogAddress* addr)
{
    struct SolidSyslogLwipSocketTcpStream* self = LwipSocketTcpStream_SelfFromBase(base);
    bool connected = false;
    if (LwipSocketTcpStream_IsSocketValid(self->Fd))
    {
        /* Refused by contract, not reconnected: what is held stays as it is. */
        LwipSocketTcpStream_Report(
            SOLIDSYSLOG_BAD_ARGUMENT_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_ARGUMENT,
            SOLIDSYSLOG_TCP_STREAM_ERROR_ALREADY_OPEN
        );
    }
    else
    {
        connected = LwipSocketTcpStream_TakeSocketAndConnect(self, addr);
    }
    return connected;
}

static bool LwipSocketTcpStream_TakeSocketAndConnect(
    struct SolidSyslogLwipSocketTcpStream* self,
    const struct SolidSyslogAddress* addr
)
{
    bool connected = false;
    LwipSocketTcpStream_TakeSocket(self, SolidSyslogLwipSocketAddress_Family(addr));
    if (LwipSocketTcpStream_IsSocketValid(self->Fd))
    {
        connected = LwipSocketTcpStream_ConnectOrCloseOnFailure(self, addr);
    }
    if (connected)
    {
        SolidSyslogStreamOpenHealth_Opened(&self->OpenHealth);
    }
    return connected;
}

static inline struct SolidSyslogLwipSocketTcpStream* LwipSocketTcpStream_SelfFromBase(struct SolidSyslogStream* base)
{
    return (struct SolidSyslogLwipSocketTcpStream*) base;
}

/* Non-blocking from the start: the connect reports EINPROGRESS, the wait is
 * bounded, and Send and Read never block the service thread on a wedged peer
 * or a full send buffer. */
static void LwipSocketTcpStream_TakeSocket(struct SolidSyslogLwipSocketTcpStream* self, int family)
{
    self->Fd = lwip_socket(family, SOCK_STREAM, 0);
    /* Captured immediately after lwip_socket so the report below satisfies
     * MISRA 22.10 - no intervening library call between the errno-setting
     * function and the read. */
    int socketErrno = LwipSocketTcpStream_IsSocketValid(self->Fd) ? 0 : errno;
    if (!LwipSocketTcpStream_IsSocketValid(self->Fd))
    {
        LwipSocketTcpStream_ReportConnectFailureWithErrno(
            self,
            SOLIDSYSLOG_STREAM_CONNECT_LOCAL_SEVERITY,
            SOLIDSYSLOG_TCP_STREAM_ERROR_ENDPOINT_UNAVAILABLE,
            socketErrno
        );
    }
    else
    {
        /* A socket the stack will not make non-blocking is no use to us: the
         * bounded connect, and Send and Read never blocking the service thread,
         * all rest on it. Give it back rather than proceed with a blocking one. */
        int rc = lwip_fcntl(self->Fd, F_SETFL, O_NONBLOCK);
        int fcntlErrno = (rc != 0) ? errno : 0;
        if (rc != 0)
        {
            LwipSocketTcpStream_ReportConnectFailureWithErrno(
                self,
                SOLIDSYSLOG_STREAM_CONNECT_LOCAL_SEVERITY,
                SOLIDSYSLOG_TCP_STREAM_ERROR_ENDPOINT_UNAVAILABLE,
                fcntlErrno
            );
            (void) lwip_close(self->Fd);
            self->Fd = INVALID_SOCKET;
        }
    }
}

/* Latency first: a syslog record is small and waiting to coalesce it with the
 * next one only delays delivery. Keepalive then surfaces a peer that went away
 * during an idle period, rather than on the next record. */
static void LwipSocketTcpStream_ApplySocketOptions(int fd)
{
    int enable = 1;
    bool allAccepted = (lwip_setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &enable, sizeof(enable)) == 0);

    allAccepted = (lwip_setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &enable, sizeof(enable)) == 0) && allAccepted;
    allAccepted = SolidSyslogLwipSocketTcpStream_ApplyKeepalive(fd) && allAccepted;

    if (!allAccepted)
    {
        LwipSocketTcpStream_ReportOptionRefused();
    }
}

/* One event per attempt however many options the stack declined: the
 * connection stands either way, and the engineer's next step is the same
 * whichever one it was. */
static void LwipSocketTcpStream_ReportOptionRefused(void)
{
    LwipSocketTcpStream_Report(
        SOLIDSYSLOG_SEVERITY_WARNING,
        SOLIDSYSLOG_CAT_STREAM_OPTION_REFUSED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_SOCKET_OPTION_REFUSED
    );
}

static inline bool LwipSocketTcpStream_IsSocketValid(int fd)
{
    return fd >= 0;
}

/* A socket the connect did not finish with is of no use to anyone, and a pool
 * class that keeps one leaks it until Destroy. */
static bool LwipSocketTcpStream_ConnectOrCloseOnFailure(
    struct SolidSyslogLwipSocketTcpStream* self,
    const struct SolidSyslogAddress* addr
)
{
    bool connected = LwipSocketTcpStream_Connect(self, addr);
    if (connected)
    {
        /* After the connection stands, not before: a refused option says the
         * connection is less robust than intended, which is only true once
         * there is a connection. A failed connect reports that instead. */
        LwipSocketTcpStream_ApplySocketOptions(self->Fd);
    }
    else
    {
        LwipSocketTcpStream_CloseSocket(self);
    }
    return connected;
}

static bool LwipSocketTcpStream_Connect(
    struct SolidSyslogLwipSocketTcpStream* self,
    const struct SolidSyslogAddress* addr
)
{
    int rc = lwip_connect(
        self->Fd,
        SolidSyslogLwipSocketAddress_AsConstSockaddr(addr),
        SolidSyslogLwipSocketAddress_Length(addr)
    );
    /* Captured immediately after lwip_connect so the test below satisfies
     * MISRA 22.10 - no intervening library call between the errno-setting
     * function and the read. */
    int connectErrno = (rc < 0) ? errno : 0;
    bool connected = (rc == 0);

    if (connectErrno == EINPROGRESS)
    {
        connected =
            LwipSocketTcpStream_WaitForConnectCompletion(self, LwipSocketTcpStream_ResolveConnectTimeoutMicros(self)) &&
            LwipSocketTcpStream_ReadDeferredConnectError(self);
    }
    else if (LwipSocketTcpStream_IsRemoteConnectError(connectErrno))
    {
        LwipSocketTcpStream_ReportConnectFailureWithErrno(
            self,
            SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
            SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED,
            connectErrno
        );
    }
    else if (rc < 0)
    {
        LwipSocketTcpStream_ReportConnectFailureWithErrno(
            self,
            SOLIDSYSLOG_STREAM_CONNECT_LOCAL_SEVERITY,
            SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_NOT_STARTED,
            connectErrno
        );
    }
    else
    {
        /* connected outright - nothing to report */
    }
    return connected;
}

static void LwipSocketTcpStream_OpenAbandoned(struct SolidSyslogStream* base)
{
    struct SolidSyslogLwipSocketTcpStream* self = LwipSocketTcpStream_SelfFromBase(base);
    SolidSyslogStreamOpenHealth_Abandoned(&self->OpenHealth);
}

static bool LwipSocketTcpStream_Send(struct SolidSyslogStream* base, const void* buffer, size_t size)
{
    struct SolidSyslogLwipSocketTcpStream* self = LwipSocketTcpStream_SelfFromBase(base);
    bool ok = LwipSocketTcpStream_PeerIsStillThere(self);

    if (ok)
    {
        ssize_t sent = lwip_send(self->Fd, buffer, size, 0);
        ok = LwipSocketTcpStream_WroteAllBytes(sent, size);
    }
    if (!ok)
    {
        LwipSocketTcpStream_CloseSocket(self);
    }
    return ok;
}

/* A peer that has closed its end leaves the socket writable, so lwip_send
 * would take the record and the connection would die with it still in flight -
 * and the Stream contract has the record gone from the caller's hands the
 * moment Send returns true. Ask first, so a half-closed connection fails the
 * send and store-and-forward replays the record instead of losing it. Bytes the
 * peer sent that nothing has read stand in front of its FIN, and the peek sees
 * those instead. They are left for Read rather than discarded: a stream layered
 * over this one may be mid-handshake, with the peer's reply queued here. A
 * syslog collector sends nothing back, so the queue is empty when the check
 * runs. */
static bool LwipSocketTcpStream_PeerIsStillThere(struct SolidSyslogLwipSocketTcpStream* self)
{
    char discard = 0;
    ssize_t peeked = lwip_recv(self->Fd, &discard, sizeof(discard), MSG_PEEK);
    /* Captured immediately after lwip_recv so the test below satisfies
     * MISRA 22.10 - no intervening library call between the errno-setting
     * function and the read. */
    int peekErrno = (peeked < 0) ? errno : 0;
    return (peeked > 0) || ((peeked < 0) && LwipSocketTcpStream_WouldBlock(peekErrno));
}

/* Non-blocking single-call contract: a short write or any error means the
 * connection is gone; the sender reconnects on its next pass. */
static bool LwipSocketTcpStream_WroteAllBytes(ssize_t sent, size_t expected)
{
    return (sent >= 0) && ((size_t) sent == expected);
}

static SolidSyslogSsize LwipSocketTcpStream_Read(struct SolidSyslogStream* base, void* buffer, size_t size)
{
    struct SolidSyslogLwipSocketTcpStream* self = LwipSocketTcpStream_SelfFromBase(base);
    SolidSyslogSsize result = 0;
    /* lwip_recv answers a read of no bytes with zero while bytes the peer sent
     * are still queued, which would pass for a peer that has closed, so such a
     * read asks the socket nothing. */
    if (size > 0U)
    {
        result = LwipSocketTcpStream_Receive(self, buffer, size);
    }
    return result;
}

static SolidSyslogSsize LwipSocketTcpStream_Receive(
    struct SolidSyslogLwipSocketTcpStream* self,
    void* buffer,
    size_t size
)
{
    ssize_t received = lwip_recv(self->Fd, buffer, size, 0);
    /* Captured immediately after lwip_recv so the test below satisfies
     * MISRA 22.10 - no intervening library call between the errno-setting
     * function and the read. */
    int recvErrno = (received < 0) ? errno : 0;
    SolidSyslogSsize result = -1;

    if (received > 0)
    {
        result = (SolidSyslogSsize) received;
    }
    else if ((received < 0) && LwipSocketTcpStream_WouldBlock(recvErrno))
    {
        result = 0;
    }
    else
    {
        LwipSocketTcpStream_CloseSocket(self);
    }
    return result;
}

/* lwIP maps both "nothing arrived yet" and the receive timeout onto
 * EWOULDBLOCK, and EAGAIN is the same value; neither says the connection is
 * gone, so the stream keeps it and the caller tries again. */
static inline bool LwipSocketTcpStream_WouldBlock(int err)
{
    return (err == EWOULDBLOCK) || (err == EAGAIN);
}

static void LwipSocketTcpStream_Close(struct SolidSyslogStream* base)
{
    LwipSocketTcpStream_CloseSocket(LwipSocketTcpStream_SelfFromBase(base));
}

/* Nothing about a plain TCP socket's own configuration moves at runtime. The
 * destination axis travels on the sender's endpoint version, which it polls
 * independently of this. */
static uint32_t LwipSocketTcpStream_Version(struct SolidSyslogStream* base)
{
    (void) base;
    return 0U;
}

static void LwipSocketTcpStream_CloseSocket(struct SolidSyslogLwipSocketTcpStream* self)
{
    if (LwipSocketTcpStream_IsSocketValid(self->Fd))
    {
        (void) lwip_close(self->Fd);
        self->Fd = INVALID_SOCKET;
    }
}

/* Read on every attempt, so a runtime-tunable value takes effect on the next
 * reconnect. */
static long LwipSocketTcpStream_ResolveConnectTimeoutMicros(struct SolidSyslogLwipSocketTcpStream* self)
{
    uint32_t ms = self->Config.GetConnectTimeoutMs(self->Config.ConnectTimeoutContext);
    uint32_t boundedMs = (ms > SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS_MAX) ? SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS_MAX : ms;
    return (long) boundedMs * (long) MICROSECONDS_PER_MILLISECOND;
}

static bool LwipSocketTcpStream_WaitForConnectCompletion(
    struct SolidSyslogLwipSocketTcpStream* self,
    long timeoutMicros
)
{
    int fd = self->Fd;
    fd_set writeSet;
    FD_ZERO(&writeSet);
    FD_SET(fd, &writeSet);

    fd_set errorSet;
    FD_ZERO(&errorSet);
    FD_SET(fd, &errorSet);

    struct timeval timeout = {.tv_sec = timeoutMicros / 1000000L, .tv_usec = timeoutMicros % 1000000L};

    int rc = lwip_select(fd + 1, NULL, &writeSet, &errorSet, &timeout);
    /* Captured immediately after lwip_select so the report below satisfies
     * MISRA 22.10 - no intervening library call between the errno-setting
     * function and the read. */
    int selectErrno = (rc < 0) ? errno : 0;
    bool ready = (rc > 0) && FD_ISSET(fd, &writeSet) && !FD_ISSET(fd, &errorSet);

    if (!ready)
    {
        LwipSocketTcpStream_ReportUnfinishedWait(self, rc, selectErrno);
    }
    return ready;
}

/* The budget expiring is nothing to report a code for. A select that failed
 * left its errno. A socket lwip_select answered for, flagged in the exception
 * set, holds the failure in SO_ERROR. */
// NOLINTBEGIN(bugprone-easily-swappable-parameters) -- a select result and the errno it left; distinct semantics
static void LwipSocketTcpStream_ReportUnfinishedWait(
    struct SolidSyslogLwipSocketTcpStream* self,
    int selectResult,
    int selectErrno
)
{
    if (LwipSocketTcpStream_WaitTimedOut(selectResult))
    {
        LwipSocketTcpStream_ReportConnectFailure(
            self,
            SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
            SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_TIMED_OUT
        );
    }
    else
    {
        int nativeErrno = selectErrno;
        if (selectResult > 0)
        {
            (void) LwipSocketTcpStream_ReadSocketError(self->Fd, &nativeErrno);
        }
        LwipSocketTcpStream_ReportConnectFailureWithErrno(
            self,
            SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
            SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED,
            nativeErrno
        );
    }
}

// NOLINTEND(bugprone-easily-swappable-parameters)

/* Remote means the destination or the network answered, or failed to. Every
 * other immediate failure is local - the stack would not accept the socket, or
 * had no route or memory to start the attempt - and nothing left this device,
 * which is what CONNECT_NOT_STARTED says. */
static inline bool LwipSocketTcpStream_IsRemoteConnectError(int connectErrno)
{
    return (connectErrno == ECONNREFUSED) || (connectErrno == ETIMEDOUT);
}

/* lwip_select answering zero is the budget expiring with nothing to report.
 * Any other unready outcome means the destination answered, just not with a
 * connection. */
static inline bool LwipSocketTcpStream_WaitTimedOut(int selectResult)
{
    return selectResult == 0;
}

/* Writability alone does not mean connected: a non-blocking connect reports
 * its outcome through SO_ERROR, and a failed one becomes writable too. */
static bool LwipSocketTcpStream_ReadDeferredConnectError(struct SolidSyslogLwipSocketTcpStream* self)
{
    int code = 0;
    bool asked = LwipSocketTcpStream_ReadSocketError(self->Fd, &code);
    bool connected = asked && (code == 0);

    if (!connected)
    {
        LwipSocketTcpStream_ReportConnectFailureWithErrno(
            self,
            SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
            SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED,
            code
        );
    }
    return connected;
}

/* The error the socket holds, or, when it cannot be asked, the lookup's own:
 * true when the socket answered. */
static bool LwipSocketTcpStream_ReadSocketError(int fd, int* code)
{
    int err = 0;
    socklen_t errlen = (socklen_t) sizeof(err);
    int rc = lwip_getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &errlen);
    /* Captured immediately after lwip_getsockopt so the report satisfies
     * MISRA 22.10 - no intervening library call between the errno-setting
     * function and the read. */
    int lookupErrno = (rc != 0) ? errno : 0;
    *code = (rc == 0) ? err : lookupErrno;
    return rc == 0;
}

/* Every connect failure is one category with the detail naming which step
 * failed, so a portable handler reacts to "no connection" without knowing
 * lwIP. Each failing step reports its own, because each is the only place that
 * knows which one it was, and the only place the errno it left can be read.
 * Reported once per run of the same detail, as the Open contract requires:
 * the sender retries every service pass. */
static void LwipSocketTcpStream_ReportConnectFailure(
    struct SolidSyslogLwipSocketTcpStream* self,
    enum SolidSyslogSeverity severity,
    enum SolidSyslogTcpStreamErrors detail
)
{
    SolidSyslogStreamOpenHealth_ReportFailure(
        &self->OpenHealth,
        &SolidSyslogLwipSocketTcpStreamErrorSource,
        severity,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        (int32_t) detail
    );
}

/* The fault, with the errno behind it when the call left one. */
static void LwipSocketTcpStream_ReportConnectFailureWithErrno(
    struct SolidSyslogLwipSocketTcpStream* self,
    enum SolidSyslogSeverity severity,
    enum SolidSyslogTcpStreamErrors detail,
    int nativeErrno
)
{
    if (nativeErrno != 0)
    {
        SolidSyslogStreamOpenHealth_ReportFailureWithNativeCode(
            &self->OpenHealth,
            &SolidSyslogLwipSocketTcpStreamErrorSource,
            severity,
            SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
            (int32_t) detail,
            (int32_t) nativeErrno
        );
    }
    else
    {
        LwipSocketTcpStream_ReportConnectFailure(self, severity, detail);
    }
}

#else

/* ISO C forbids an empty translation unit. */
typedef int LwipSocketTcpStream_EmptyTranslationUnit;

#endif /* LWIP_SOCKET && LWIP_TCP && LWIP_SOCKET_SELECT */
