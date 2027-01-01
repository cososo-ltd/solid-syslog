/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrStream.h"

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/net/net_ip.h>
#include <zephyr/net/socket.h>
#include <zephyr/net/tls_credentials.h>
#include <zephyr/sys/fdtable.h>

#include "SolidSyslogError.h"
#include "SolidSyslogNullStream.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogStreamCategories.h"
#include "SolidSyslogStreamDefinition.h"
#include "SolidSyslogStreamOpenHealth.h"
#include "SolidSyslogTcpStreamErrors.h"
#include "SolidSyslogTlsFingerprint.h"
#include "SolidSyslogTlsStreamCategories.h"
#include "SolidSyslogTlsStreamErrors.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrAddressPrivate.h"
#include "SolidSyslogZephyrStreamErrors.h"
#include "SolidSyslogZephyrStreamPrivate.h"
#include "SolidSyslogZephyrTlsPeerInspection.h"

const struct SolidSyslogErrorSource SolidSyslogZephyrStreamErrorSource = {
    "ZephyrStream",
    SolidSyslogTcpStreamErrors_Name
};

const struct SolidSyslogErrorSource SolidSyslogZephyrStreamTlsErrorSource = {
    "ZephyrStreamTls",
    SolidSyslogTlsStreamErrors_Name
};

struct SolidSyslogAddress;

enum
{
    ZEPHYR_STREAM_NO_SOCKET = -1
};

static inline struct SolidSyslogZephyrStream* ZephyrStream_SelfFromBase(struct SolidSyslogStream* base);
static uint32_t ZephyrStream_NullConnectTimeoutGetter(void* context);
static uint32_t ZephyrStream_UnchangingVersion(void* context);
static inline bool ZephyrStream_ConfigProvidesGetter(const struct SolidSyslogZephyrStreamConfig* config);
static void ZephyrStream_CloseSocket(struct SolidSyslogZephyrStream* self);
static inline bool ZephyrStream_IsSocketValid(int fd);
static bool ZephyrStream_Open(struct SolidSyslogStream* base, const struct SolidSyslogAddress* addr);
static bool ZephyrStream_TakeSocketAndConnect(
    struct SolidSyslogZephyrStream* self,
    const struct SolidSyslogAddress* addr
);
static void ZephyrStream_TakeSocket(struct SolidSyslogZephyrStream* self, int family);
static void ZephyrStream_ReportConnectFailureWithErrno(
    struct SolidSyslogZephyrStream* self,
    enum SolidSyslogSeverity severity,
    enum SolidSyslogTcpStreamErrors detail,
    int nativeErrno
);
static void ZephyrStream_ReportConnectFailure(
    struct SolidSyslogZephyrStream* self,
    enum SolidSyslogSeverity severity,
    enum SolidSyslogTcpStreamErrors detail
);
static bool ZephyrStream_ConnectOrCloseOnFailure(
    struct SolidSyslogZephyrStream* self,
    const struct SolidSyslogAddress* addr
);
static bool ZephyrStream_InspectionStands(struct SolidSyslogZephyrStream* self);
static inline bool ZephyrStream_InspectionMustPass(const struct SolidSyslogZephyrStream* self);
static bool ZephyrStream_PrepareTls(struct SolidSyslogZephyrStream* self);
static inline bool ZephyrStream_IsTls(const struct SolidSyslogZephyrStream* self);
static bool ZephyrStream_PrepareInspection(struct SolidSyslogZephyrStream* self);
static bool ZephyrStream_FingerprintsAreWellFormed(struct SolidSyslogZephyrStream* self);
static void ZephyrStream_ReportTlsOpenFault(
    struct SolidSyslogZephyrStream* self,
    uint16_t category,
    enum SolidSyslogTlsStreamErrors detail
);
static bool ZephyrStream_PeerIsAuthorisable(struct SolidSyslogZephyrStream* self);
static bool ZephyrStream_ApplySecurityTags(struct SolidSyslogZephyrStream* self);
static int ZephyrStream_TrySetTlsOption(int fd, int name, const void* value, size_t size);
static bool ZephyrStream_SessionTookSetting(struct SolidSyslogZephyrStream* self, int refusal);
static void ZephyrStream_ReportTlsOpenFailure(
    struct SolidSyslogZephyrStream* self,
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogTlsStreamErrors detail,
    int nativeErrno
);
static bool ZephyrStream_ApplyPeerVerification(struct SolidSyslogZephyrStream* self);
static bool ZephyrStream_ApplyPeerName(struct SolidSyslogZephyrStream* self);
static bool ZephyrStream_WatchForRefusal(struct SolidSyslogZephyrStream* self);
static bool ZephyrStream_Connect(struct SolidSyslogZephyrStream* self, const struct SolidSyslogAddress* addr);
static inline bool ZephyrStream_IsHandshakeFailure(const struct SolidSyslogZephyrStream* self, int connectErrno);
static void ZephyrStream_ReportHandshakeFailure(struct SolidSyslogZephyrStream* self, int connectErrno);
static bool ZephyrStream_WaitForConnectCompletion(struct SolidSyslogZephyrStream* self);
static int ZephyrStream_DeadlineMs(const struct SolidSyslogZephyrStream* self);
static inline bool ZephyrStream_IsWritable(const struct zsock_pollfd* waited);
static inline bool ZephyrStream_WaitTimedOut(int pollResult);
static int ZephyrStream_PendingSocketError(int fd);
static bool ZephyrStream_ReadDeferredConnectError(struct SolidSyslogZephyrStream* self);
static inline bool ZephyrStream_IsRemoteConnectError(int connectErrno);
static void ZephyrStream_ApplySocketOptions(int fd);
static bool ZephyrStream_SetTcpOption(int fd, int name, int value);
static int ZephyrStream_TrySetOption(int fd, int level, int name, int value);
static bool ZephyrStream_ApplyKeepalive(int fd);
static bool ZephyrStream_ApplyKeepaliveTimings(int fd);
static void ZephyrStream_ReportOptionRefused(void);
static void ZephyrStream_OpenAbandoned(struct SolidSyslogStream* base);
static bool ZephyrStream_Send(struct SolidSyslogStream* base, const void* buffer, size_t size);
static SolidSyslogSsize ZephyrStream_Read(struct SolidSyslogStream* base, void* buffer, size_t size);
static SolidSyslogSsize ZephyrStream_Receive(struct SolidSyslogZephyrStream* self, void* buffer, size_t size);
static void ZephyrStream_Close(struct SolidSyslogStream* base);
static uint32_t ZephyrStream_Version(struct SolidSyslogStream* base);

void SolidSyslogZephyrStream_Initialise(
    struct SolidSyslogStream* base,
    const struct SolidSyslogZephyrStreamConfig* config,
    const char* const * fingerprints,
    size_t fingerprintCount
)
{
    struct SolidSyslogZephyrStream* self = ZephyrStream_SelfFromBase(base);
    self->Base.Open = ZephyrStream_Open;
    self->Base.OpenAbandoned = ZephyrStream_OpenAbandoned;
    self->Base.Send = ZephyrStream_Send;
    self->Base.Read = ZephyrStream_Read;
    self->Base.Close = ZephyrStream_Close;
    self->Base.Version = ZephyrStream_Version;
    self->Fd = ZEPHYR_STREAM_NO_SOCKET;
    self->ConnectHealth = (struct SolidSyslogStreamOpenHealth) {0};
    self->TlsHealth = (struct SolidSyslogStreamOpenHealth) {0};
    self->Config.GetConnectTimeoutMs = ZephyrStream_NullConnectTimeoutGetter;
    self->Config.ConnectTimeoutContext = NULL;
    self->Config.Tls = NULL;
    self->Tls = (struct SolidSyslogZephyrStreamTls) {0};
    self->Fingerprints = fingerprints;
    self->FingerprintCount = fingerprintCount;
    self->Inspection = (struct SolidSyslogZephyrTlsPeerInspection) {0};
    self->Protocol = NET_IPPROTO_TCP;
    if (ZephyrStream_ConfigProvidesGetter(config) == true)
    {
        self->Config.GetConnectTimeoutMs = config->GetConnectTimeoutMs;
        self->Config.ConnectTimeoutContext = config->ConnectTimeoutContext;
    }
    self->Tls.Version = ZephyrStream_UnchangingVersion;
    if ((config != NULL) && (config->Tls != NULL))
    {
        self->Protocol = NET_IPPROTO_TLS_1_2;
        self->Tls = *config->Tls;
        if (config->Tls->Version == NULL)
        {
            self->Tls.Version = ZephyrStream_UnchangingVersion;
        }
        if (self->Tls.VerifyPeerName && (self->Tls.PeerHostname == NULL))
        {
            ZephyrStream_ReportTls(
                SOLIDSYSLOG_SEVERITY_WARNING,
                SOLIDSYSLOG_CAT_BAD_CONFIG,
                SOLIDSYSLOG_TLS_STREAM_ERROR_SERVER_NAME_NOT_SET
            );
        }
    }
}

static inline struct SolidSyslogZephyrStream* ZephyrStream_SelfFromBase(struct SolidSyslogStream* base)
{
    return (struct SolidSyslogZephyrStream*) base;
}

/* Null Object substituted when the integrator installs no getter - the bounded
 * wait then has one code path whether or not runtime tuning was wired. */
static uint32_t ZephyrStream_NullConnectTimeoutGetter(void* context)
{
    (void) context;
    return (uint32_t) SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS;
}

/* Null Object for a stream nothing about which moves at runtime: a plain
 * socket, or a TLS one whose integrator installs no version. The destination
 * axis travels on the sender's endpoint version, which it polls independently
 * of this. */
static uint32_t ZephyrStream_UnchangingVersion(void* context)
{
    (void) context;
    return 0U;
}

static inline bool ZephyrStream_ConfigProvidesGetter(const struct SolidSyslogZephyrStreamConfig* config)
{
    return (config != NULL) && (config->GetConnectTimeoutMs != NULL);
}

void SolidSyslogZephyrStream_Cleanup(struct SolidSyslogStream* base)
{
    ZephyrStream_CloseSocket(ZephyrStream_SelfFromBase(base));
    /* Overwrite the abstract base with the shared NullStream vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullStream_Get();
}

static void ZephyrStream_CloseSocket(struct SolidSyslogZephyrStream* self)
{
    if (ZephyrStream_IsSocketValid(self->Fd))
    {
        (void) zsock_close(self->Fd);
        self->Fd = ZEPHYR_STREAM_NO_SOCKET;
    }
}

static inline bool ZephyrStream_IsSocketValid(int fd)
{
    return fd >= 0;
}

static bool ZephyrStream_Open(struct SolidSyslogStream* base, const struct SolidSyslogAddress* addr)
{
    struct SolidSyslogZephyrStream* self = ZephyrStream_SelfFromBase(base);
    bool connected = false;
    if (ZephyrStream_IsSocketValid(self->Fd))
    {
        /* Refused by contract, not reconnected: what is held stays as it is. */
        ZephyrStream_Report(
            SOLIDSYSLOG_BAD_ARGUMENT_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_ARGUMENT,
            SOLIDSYSLOG_TCP_STREAM_ERROR_ALREADY_OPEN
        );
    }
    else
    {
        connected = ZephyrStream_TakeSocketAndConnect(self, addr);
    }
    return connected;
}

static bool ZephyrStream_TakeSocketAndConnect(
    struct SolidSyslogZephyrStream* self,
    const struct SolidSyslogAddress* addr
)
{
    bool connected = false;
    ZephyrStream_TakeSocket(self, SolidSyslogZephyrAddress_Family(addr));
    if (ZephyrStream_IsSocketValid(self->Fd))
    {
        connected = ZephyrStream_ConnectOrCloseOnFailure(self, addr);
    }
    if (connected)
    {
        SolidSyslogStreamOpenHealth_Opened(&self->ConnectHealth);
        SolidSyslogStreamOpenHealth_Opened(&self->TlsHealth);
    }
    return connected;
}

/* In the destination's family, and non-blocking from the start: the connect
 * reports EINPROGRESS and its wait is bounded, and Read never waits. */
static void ZephyrStream_TakeSocket(struct SolidSyslogZephyrStream* self, int family)
{
    self->Fd = zsock_socket(family, NET_SOCK_STREAM, self->Protocol);
    /* Read at once: MISRA 22.10 allows no library call between the function
     * that sets errno and the test of it. */
    int socketErrno = ZephyrStream_IsSocketValid(self->Fd) ? 0 : errno;
    if (!ZephyrStream_IsSocketValid(self->Fd))
    {
        ZephyrStream_ReportConnectFailureWithErrno(
            self,
            SOLIDSYSLOG_STREAM_CONNECT_LOCAL_SEVERITY,
            SOLIDSYSLOG_TCP_STREAM_ERROR_ENDPOINT_UNAVAILABLE,
            socketErrno
        );
    }
    else
    {
        /* A socket the stack will not make non-blocking is no use to us: the
         * bounded connect and a Read that never waits both rest on it. Give it
         * back rather than proceed with a blocking one. */
        int rc = zsock_fcntl(self->Fd, ZVFS_F_SETFL, ZVFS_O_NONBLOCK);
        int fcntlErrno = (rc != 0) ? errno : 0;
        if (rc != 0)
        {
            ZephyrStream_ReportConnectFailureWithErrno(
                self,
                SOLIDSYSLOG_STREAM_CONNECT_LOCAL_SEVERITY,
                SOLIDSYSLOG_TCP_STREAM_ERROR_ENDPOINT_UNAVAILABLE,
                fcntlErrno
            );
            ZephyrStream_CloseSocket(self);
        }
    }
}

/* The fault, with the errno behind it when the call left one. */
static void ZephyrStream_ReportConnectFailureWithErrno(
    struct SolidSyslogZephyrStream* self,
    enum SolidSyslogSeverity severity,
    enum SolidSyslogTcpStreamErrors detail,
    int nativeErrno
)
{
    if (nativeErrno != 0)
    {
        SolidSyslogStreamOpenHealth_ReportFailureWithNativeCode(
            &self->ConnectHealth,
            &SolidSyslogZephyrStreamErrorSource,
            severity,
            SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
            (int32_t) detail,
            (int32_t) nativeErrno
        );
    }
    else
    {
        ZephyrStream_ReportConnectFailure(self, severity, detail);
    }
}

/* Every connect failure is one category with the detail naming which step
 * failed, so a portable handler reacts to "no connection" without knowing
 * Zephyr. Reported once per run of the same detail, as the Open contract
 * requires: the sender retries every service pass. */
static void ZephyrStream_ReportConnectFailure(
    struct SolidSyslogZephyrStream* self,
    enum SolidSyslogSeverity severity,
    enum SolidSyslogTcpStreamErrors detail
)
{
    SolidSyslogStreamOpenHealth_ReportFailure(
        &self->ConnectHealth,
        &SolidSyslogZephyrStreamErrorSource,
        severity,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        (int32_t) detail
    );
}

/* A socket the connect did not finish with is of no use to anyone, and a pool
 * class that keeps one leaks it until Destroy. */
static bool ZephyrStream_ConnectOrCloseOnFailure(
    struct SolidSyslogZephyrStream* self,
    const struct SolidSyslogAddress* addr
)
{
    bool connected =
        ZephyrStream_PrepareTls(self) && ZephyrStream_Connect(self, addr) && ZephyrStream_InspectionStands(self);
    if (connected)
    {
        ZephyrStream_ApplySocketOptions(self->Fd);
    }
    else
    {
        ZephyrStream_CloseSocket(self);
    }
    return connected;
}

/* A handshake can complete without the peer's certificate being shown to the
 * inspection. Where the inspection is the only thing that verified the peer,
 * or the only thing that matched it to a fingerprint, that one is not kept. */
static bool ZephyrStream_InspectionStands(struct SolidSyslogZephyrStream* self)
{
    bool stands = !ZephyrStream_InspectionMustPass(self) || self->Inspection.Passed;
    if (!stands)
    {
        ZephyrStream_ReportTlsOpenFault(
            self,
            SOLIDSYSLOG_CAT_TLS_STREAM_HANDSHAKE_FAILED,
            SOLIDSYSLOG_TLS_STREAM_ERROR_HANDSHAKE_REJECTED
        );
    }
    return stands;
}

static inline bool ZephyrStream_InspectionMustPass(const struct SolidSyslogZephyrStream* self)
{
    return ZephyrStream_IsTls(self) && (self->Inspection.ChainWaived || (self->Inspection.FingerprintCount > 0U));
}

/* Everything Zephyr needs to know about the session goes in before the
 * connect, which is where it runs the handshake. */
static bool ZephyrStream_PrepareTls(struct SolidSyslogZephyrStream* self)
{
    return !ZephyrStream_IsTls(self) || (ZephyrStream_PrepareInspection(self) && ZephyrStream_ApplySecurityTags(self) &&
                                         ZephyrStream_ApplyPeerVerification(self) && ZephyrStream_ApplyPeerName(self) &&
                                         ZephyrStream_WatchForRefusal(self));
}

static inline bool ZephyrStream_IsTls(const struct SolidSyslogZephyrStream* self)
{
    return self->Protocol != NET_IPPROTO_TCP;
}

/* What authorises the peer is settled before Zephyr is asked for anything:
 * the fingerprints as they stand now, and whether a trust anchor is
 * registered now. With no anchor the chain cannot be asked for, so the
 * inspection verifies the peer in Zephyr's place. */
static bool ZephyrStream_PrepareInspection(struct SolidSyslogZephyrStream* self)
{
    bool anchored =
        SolidSyslogZephyrTlsPeerInspection_AnchorIsRegistered(self->Tls.SecurityTags, self->Tls.SecurityTagCount);
    self->Inspection = (struct SolidSyslogZephyrTlsPeerInspection) {
        .Fingerprints = self->Fingerprints,
        .FingerprintCount = self->FingerprintCount,
        .ChainWaived = !anchored,
    };
    return ZephyrStream_FingerprintsAreWellFormed(self) && ZephyrStream_PeerIsAuthorisable(self);
}

static bool ZephyrStream_FingerprintsAreWellFormed(struct SolidSyslogZephyrStream* self)
{
    enum SolidSyslogTlsFingerprintListState state =
        SolidSyslogTlsFingerprint_InspectList(self->Fingerprints, self->FingerprintCount);
    if (state == SOLIDSYSLOG_TLS_FINGERPRINT_LIST_MALFORMED)
    {
        ZephyrStream_ReportTlsOpenFault(
            self,
            SOLIDSYSLOG_CAT_BAD_CONFIG,
            SOLIDSYSLOG_TLS_STREAM_ERROR_FINGERPRINT_MALFORMED
        );
    }
    else if (state == SOLIDSYSLOG_TLS_FINGERPRINT_LIST_USES_SHA1)
    {
        ZephyrStream_ReportTls(
            SOLIDSYSLOG_SEVERITY_WARNING,
            SOLIDSYSLOG_CAT_BAD_CONFIG,
            SOLIDSYSLOG_TLS_STREAM_ERROR_FINGERPRINT_SHA1
        );
    }
    else
    {
        /* well formed - nothing to report */
    }
    return state != SOLIDSYSLOG_TLS_FINGERPRINT_LIST_MALFORMED;
}

/* A fault that is the stream's own finding, with no errno behind it. Once per
 * run of the same detail, as a connect failure is. */
static void ZephyrStream_ReportTlsOpenFault(
    struct SolidSyslogZephyrStream* self,
    uint16_t category,
    enum SolidSyslogTlsStreamErrors detail
)
{
    SolidSyslogStreamOpenHealth_ReportFailure(
        &self->TlsHealth,
        &SolidSyslogZephyrStreamTlsErrorSource,
        SOLIDSYSLOG_SEVERITY_ERROR,
        category,
        (int32_t) detail
    );
}

static bool ZephyrStream_PeerIsAuthorisable(struct SolidSyslogZephyrStream* self)
{
    bool authorisable = !self->Inspection.ChainWaived || (self->Inspection.FingerprintCount > 0U);
    if (!authorisable)
    {
        ZephyrStream_ReportTlsOpenFault(
            self,
            SOLIDSYSLOG_CAT_BAD_CONFIG,
            SOLIDSYSLOG_TLS_STREAM_ERROR_NO_PEER_AUTHORISATION
        );
    }
    return authorisable;
}

/* A stream authorised by fingerprint alone may have no tags at all. */
static bool ZephyrStream_ApplySecurityTags(struct SolidSyslogZephyrStream* self)
{
    int refusal = 0;
    if (self->Tls.SecurityTagCount > 0U)
    {
        refusal = ZephyrStream_TrySetTlsOption(
            self->Fd,
            ZSOCK_TLS_SEC_TAG_LIST,
            self->Tls.SecurityTags,
            self->Tls.SecurityTagCount * sizeof(sec_tag_t)
        );
    }
    return ZephyrStream_SessionTookSetting(self, refusal);
}

/* Zero when Zephyr took the option, and otherwise the errno it left. */
static int ZephyrStream_TrySetTlsOption(int fd, int name, const void* value, size_t size)
{
    int rc = zsock_setsockopt(fd, ZSOCK_SOL_TLS, name, value, (net_socklen_t) size);
    return (rc == 0) ? 0 : errno;
}

static bool ZephyrStream_SessionTookSetting(struct SolidSyslogZephyrStream* self, int refusal)
{
    if (refusal != 0)
    {
        ZephyrStream_ReportTlsOpenFailure(
            self,
            SOLIDSYSLOG_SEVERITY_ERROR,
            SOLIDSYSLOG_CAT_TLS_STREAM_INIT_FAILED,
            SOLIDSYSLOG_TLS_STREAM_ERROR_SESSION_INIT_FAILED,
            refusal
        );
    }
    return refusal == 0;
}

/* Once per run of the same detail, as a connect failure is. */
static void ZephyrStream_ReportTlsOpenFailure(
    struct SolidSyslogZephyrStream* self,
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogTlsStreamErrors detail,
    int nativeErrno
)
{
    SolidSyslogStreamOpenHealth_ReportFailureWithNativeCode(
        &self->TlsHealth,
        &SolidSyslogZephyrStreamTlsErrorSource,
        severity,
        category,
        (int32_t) detail,
        (int32_t) nativeErrno
    );
}

/* Zephyr refuses a required verification outright where no trust anchor is
 * registered, before a fingerprint could be consulted. */
static bool ZephyrStream_ApplyPeerVerification(struct SolidSyslogZephyrStream* self)
{
    int verification = self->Inspection.ChainWaived ? ZSOCK_TLS_PEER_VERIFY_OPTIONAL : ZSOCK_TLS_PEER_VERIFY_REQUIRED;
    int refusal = ZephyrStream_TrySetTlsOption(self->Fd, ZSOCK_TLS_PEER_VERIFY, &verification, sizeof(verification));
    return ZephyrStream_SessionTookSetting(self, refusal);
}

/* Zephyr checks the certificate against the name it is given, and against no
 * name when it is given none. The name is read each time, so one the
 * integrator changes applies at the next connection. */
static bool ZephyrStream_ApplyPeerName(struct SolidSyslogZephyrStream* self)
{
    const char* name = self->Tls.VerifyPeerName ? self->Tls.PeerHostname : NULL;
    size_t nameLength = (name != NULL) ? strlen(name) : 0U;
    int refusal = ZephyrStream_TrySetTlsOption(self->Fd, ZSOCK_TLS_HOSTNAME, name, nameLength);
    if (refusal != 0)
    {
        ZephyrStream_ReportTlsOpenFailure(
            self,
            SOLIDSYSLOG_SEVERITY_ERROR,
            SOLIDSYSLOG_CAT_BAD_CONFIG,
            SOLIDSYSLOG_TLS_STREAM_ERROR_SERVER_NAME_NOT_APPLIED,
            refusal
        );
    }
    return refusal == 0;
}

static bool ZephyrStream_WatchForRefusal(struct SolidSyslogZephyrStream* self)
{
    return ZephyrStream_SessionTookSetting(self, SolidSyslogZephyrTlsPeerInspection_Watch(self->Fd, &self->Inspection));
}

static bool ZephyrStream_Connect(struct SolidSyslogZephyrStream* self, const struct SolidSyslogAddress* addr)
{
    int rc =
        zsock_connect(self->Fd, SolidSyslogZephyrAddress_AsConstSockaddr(addr), SolidSyslogZephyrAddress_Length(addr));
    /* Read at once: MISRA 22.10 allows no library call between the function
     * that sets errno and the test of it. */
    int connectErrno = (rc < 0) ? errno : 0;
    bool connected = (rc == 0);
    if (connectErrno == EINPROGRESS)
    {
        connected = ZephyrStream_WaitForConnectCompletion(self) && ZephyrStream_ReadDeferredConnectError(self);
    }
    else if (ZephyrStream_IsHandshakeFailure(self, connectErrno))
    {
        ZephyrStream_ReportHandshakeFailure(self, connectErrno);
    }
    else if (ZephyrStream_IsRemoteConnectError(connectErrno))
    {
        ZephyrStream_ReportConnectFailureWithErrno(
            self,
            SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
            SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED,
            connectErrno
        );
    }
    else if (rc < 0)
    {
        ZephyrStream_ReportConnectFailureWithErrno(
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

/* Zephyr runs the handshake inside the connect. It answers ECONNABORTED for
 * one it abandoned and, on a non-blocking socket, EAGAIN for one that ran out
 * of time. */
static inline bool ZephyrStream_IsHandshakeFailure(const struct SolidSyslogZephyrStream* self, int connectErrno)
{
    return ZephyrStream_IsTls(self) && ((connectErrno == ECONNABORTED) || (connectErrno == EAGAIN));
}

static void ZephyrStream_ReportHandshakeFailure(struct SolidSyslogZephyrStream* self, int connectErrno)
{
    if (connectErrno == EAGAIN)
    {
        ZephyrStream_ReportTlsOpenFailure(
            self,
            SOLIDSYSLOG_SEVERITY_WARNING,
            SOLIDSYSLOG_CAT_TLS_STREAM_HANDSHAKE_FAILED,
            SOLIDSYSLOG_TLS_STREAM_ERROR_HANDSHAKE_TIMEOUT,
            connectErrno
        );
    }
    else
    {
        ZephyrStream_ReportTlsOpenFailure(
            self,
            SOLIDSYSLOG_SEVERITY_ERROR,
            SOLIDSYSLOG_CAT_TLS_STREAM_HANDSHAKE_FAILED,
            SolidSyslogZephyrTlsPeerInspection_Detail(&self->Inspection),
            connectErrno
        );
    }
}

static bool ZephyrStream_WaitForConnectCompletion(struct SolidSyslogZephyrStream* self)
{
    struct zsock_pollfd waited = {.fd = self->Fd, .events = ZSOCK_POLLOUT, .revents = 0};
    int rc = zsock_poll(&waited, 1, ZephyrStream_DeadlineMs(self));
    /* Read at once: MISRA 22.10 allows no library call between the function
     * that sets errno and the test of it. */
    int pollErrno = (rc < 0) ? errno : 0;
    bool ready = (rc > 0) && ZephyrStream_IsWritable(&waited);
    if (ZephyrStream_WaitTimedOut(rc))
    {
        ZephyrStream_ReportConnectFailure(
            self,
            SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
            SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_TIMED_OUT
        );
    }
    else if (!ready)
    {
        /* A wait that failed left its errno. A socket the stack answered for
         * holds the failure itself. */
        int nativeErrno = (rc > 0) ? ZephyrStream_PendingSocketError(self->Fd) : pollErrno;
        ZephyrStream_ReportConnectFailureWithErrno(
            self,
            SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
            SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED,
            nativeErrno
        );
    }
    else
    {
        /* writable - the deferred error says whether it connected */
    }
    return ready;
}

/* How long the stream may wait on the collector, for a connect or for room
 * to send. Read each time, so a runtime-tunable value takes effect at once. */
static int ZephyrStream_DeadlineMs(const struct SolidSyslogZephyrStream* self)
{
    uint32_t ms = self->Config.GetConnectTimeoutMs(self->Config.ConnectTimeoutContext);
    uint32_t boundedMs = (ms > SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS_MAX) ? SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS_MAX : ms;
    return (int) boundedMs;
}

static inline bool ZephyrStream_IsWritable(const struct zsock_pollfd* waited)
{
    return (waited->revents & ZSOCK_POLLOUT) != 0;
}

/* zsock_poll answering zero is the budget expiring with nothing to report.
 * Any other unready outcome means the destination answered, just not with a
 * connection. */
static inline bool ZephyrStream_WaitTimedOut(int pollResult)
{
    return pollResult == 0;
}

/* The error the socket holds or, when it cannot be asked, the lookup's own. */
static int ZephyrStream_PendingSocketError(int fd)
{
    int code = 0;
    net_socklen_t codeSize = (net_socklen_t) sizeof(code);
    int rc = zsock_getsockopt(fd, ZSOCK_SOL_SOCKET, ZSOCK_SO_ERROR, &code, &codeSize);
    /* Read at once: MISRA 22.10 allows no library call between the function
     * that sets errno and the test of it. */
    int lookupErrno = (rc != 0) ? errno : 0;
    return (rc == 0) ? code : lookupErrno;
}

/* Writability alone does not mean connected: a non-blocking connect reports
 * its outcome through ZSOCK_SO_ERROR. */
static bool ZephyrStream_ReadDeferredConnectError(struct SolidSyslogZephyrStream* self)
{
    int code = ZephyrStream_PendingSocketError(self->Fd);
    bool connected = (code == 0);
    if (!connected)
    {
        ZephyrStream_ReportConnectFailureWithErrno(
            self,
            SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
            SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED,
            code
        );
    }
    return connected;
}

/* Remote means the destination or the network answered, or failed to. Every
 * other immediate failure is local - the stack would not accept the socket, or
 * had no route or memory to start the attempt - and nothing left this device,
 * which is what CONNECT_NOT_STARTED says. */
static inline bool ZephyrStream_IsRemoteConnectError(int connectErrno)
{
    return (connectErrno == ECONNREFUSED) || (connectErrno == ETIMEDOUT);
}

/* Latency first: a syslog record is small and waiting to coalesce it with the
 * next one only delays delivery. Keepalive then surfaces a peer that went away
 * during an idle period, rather than on the next record. */
static void ZephyrStream_ApplySocketOptions(int fd)
{
    bool coalescingOff = ZephyrStream_SetTcpOption(fd, ZSOCK_TCP_NODELAY, 1);
    bool keepaliveOn = ZephyrStream_ApplyKeepalive(fd);
    if (!(coalescingOff && keepaliveOn))
    {
        ZephyrStream_ReportOptionRefused();
    }
}

static bool ZephyrStream_SetTcpOption(int fd, int name, int value)
{
    return ZephyrStream_TrySetOption(fd, NET_IPPROTO_TCP, name, value) == 0;
}

/* Zero when the stack took the option, and otherwise the errno it left. */
static int ZephyrStream_TrySetOption(int fd, int level, int name, int value)
{
    int rc = zsock_setsockopt(fd, level, name, &value, (net_socklen_t) sizeof(value));
    return (rc == 0) ? 0 : errno;
}

/* A build without CONFIG_NET_TCP_KEEPALIVE answers that it has no such option.
 * That is the build's choice, so nothing more is asked for and nothing is
 * reported. Any other refusal is one. */
static bool ZephyrStream_ApplyKeepalive(int fd)
{
    int switchErrno = ZephyrStream_TrySetOption(fd, ZSOCK_SOL_SOCKET, ZSOCK_SO_KEEPALIVE, 1);
    bool accepted = (switchErrno == 0) || (switchErrno == ENOPROTOOPT);
    if (switchErrno == 0)
    {
        accepted = ZephyrStream_ApplyKeepaliveTimings(fd);
    }
    return accepted;
}

/* Zephyr's own defaults wait two hours before the first probe, so the switch
 * alone would find a dead peer no sooner than the next record does. */
static bool ZephyrStream_ApplyKeepaliveTimings(int fd)
{
    bool idleTaken = ZephyrStream_SetTcpOption(fd, ZSOCK_TCP_KEEPIDLE, (int) SOLIDSYSLOG_TCP_KEEPALIVE_IDLE_SECONDS);
    bool intervalTaken =
        ZephyrStream_SetTcpOption(fd, ZSOCK_TCP_KEEPINTVL, (int) SOLIDSYSLOG_TCP_KEEPALIVE_INTERVAL_SECONDS);
    bool countTaken = ZephyrStream_SetTcpOption(fd, ZSOCK_TCP_KEEPCNT, (int) SOLIDSYSLOG_TCP_KEEPALIVE_PROBE_COUNT);
    return idleTaken && intervalTaken && countTaken;
}

/* One event per attempt however many options the stack declined: the
 * connection stands either way, and the engineer's next step is the same
 * whichever one it was. */
static void ZephyrStream_ReportOptionRefused(void)
{
    ZephyrStream_Report(
        SOLIDSYSLOG_SEVERITY_WARNING,
        SOLIDSYSLOG_CAT_STREAM_OPTION_REFUSED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_SOCKET_OPTION_REFUSED
    );
}

static void ZephyrStream_OpenAbandoned(struct SolidSyslogStream* base)
{
    struct SolidSyslogZephyrStream* self = ZephyrStream_SelfFromBase(base);
    SolidSyslogStreamOpenHealth_Abandoned(&self->ConnectHealth);
    SolidSyslogStreamOpenHealth_Abandoned(&self->TlsHealth);
}

static bool ZephyrStream_Send(struct SolidSyslogStream* base, const void* buffer, size_t size)
{
    struct SolidSyslogZephyrStream* self = ZephyrStream_SelfFromBase(base);
    /* Zephyr sends all of it, waiting for room in the send window within the
     * deadline, or says why not. Anything but all of it is taken as a dead
     * connection; the sender reconnects on its next pass. */
    int rc = zsock_send_all(self->Fd, buffer, size, 0, K_MSEC(ZephyrStream_DeadlineMs(self)), NULL);
    bool ok = (rc == 0);
    if (!ok)
    {
        ZephyrStream_CloseSocket(self);
    }
    return ok;
}

static SolidSyslogSsize ZephyrStream_Read(struct SolidSyslogStream* base, void* buffer, size_t size)
{
    struct SolidSyslogZephyrStream* self = ZephyrStream_SelfFromBase(base);
    SolidSyslogSsize result = 0;
    /* Zephyr answers a read of no bytes with zero, which would pass for a
     * peer that has closed, so such a read asks the socket nothing. */
    if (size > 0U)
    {
        result = ZephyrStream_Receive(self, buffer, size);
    }
    return result;
}

static SolidSyslogSsize ZephyrStream_Receive(struct SolidSyslogZephyrStream* self, void* buffer, size_t size)
{
    ssize_t received = zsock_recv(self->Fd, buffer, size, 0);
    /* Read at once: MISRA 22.10 allows no library call between the function
     * that sets errno and the test of it. */
    int recvErrno = (received < 0) ? errno : 0;
    SolidSyslogSsize result = -1;
    if (received > 0)
    {
        result = (SolidSyslogSsize) received;
    }
    else if ((received < 0) && (recvErrno == EAGAIN))
    {
        /* Nothing has arrived, which says nothing against the connection. */
        result = 0;
    }
    else
    {
        ZephyrStream_CloseSocket(self);
    }
    return result;
}

static void ZephyrStream_Close(struct SolidSyslogStream* base)
{
    ZephyrStream_CloseSocket(ZephyrStream_SelfFromBase(base));
}

static uint32_t ZephyrStream_Version(struct SolidSyslogStream* base)
{
    const struct SolidSyslogZephyrStream* self = ZephyrStream_SelfFromBase(base);
    return self->Tls.Version(self->Tls.VersionContext);
}
