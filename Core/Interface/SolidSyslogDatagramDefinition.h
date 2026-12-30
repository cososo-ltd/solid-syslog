/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  The Datagram vtable (Open / SendTo / MaxPayload / Close) - the unconnected
 *  (UDP) transport contract an implementor fills in (the Datagram extension
 *  point). */
#ifndef SOLIDSYSLOGDATAGRAMDEFINITION_H
#define SOLIDSYSLOGDATAGRAMDEFINITION_H

#include <stdbool.h>
#include <stddef.h>

#include "SolidSyslogDatagram.h"
#include "SolidSyslogExternC.h"

struct SolidSyslogAddress;

SOLIDSYSLOG_EXTERN_C_BEGIN

    /** Vtable an unconnected-datagram (UDP) transport implements. Each method
     *  receives the same struct as its first argument, so an implementation
     *  embeds this as its first member and downcasts.
     *
     *  SolidSyslogDatagram.h states what a caller may expect; what an implementor
     *  must guarantee is here, because the two are not the same question:
     *
     *  - **Report MaxPayload for the path in use, and never guess high.** The
     *    value bounds what the caller will retry, so an optimistic answer costs
     *    the record. Where the stack cannot discover a path MTU, answer what
     *    the integrator states through a SolidSyslogUdpPayloadLimitFunction on
     *    the implementation's config, resolved by SolidSyslogUdpPayload_Stated
     *    to the SOLIDSYSLOG_UDP_IPV4_PAYLOAD_LIMIT tunable where none is
     *    stated. Where the stack discovers it, answer zero until the
     *    implementation has a path to report: a send that fails before there
     *    is one says nothing of the record's size, and a figure would have the
     *    caller trim a record the path may carry whole. With a path the stack
     *    gives no figure for, fall back to SolidSyslogUdpPayload_UnknownPath
     *    for the family rather than something larger. The path meant is the
     *    destination currently being sent to; an implementation serving
     *    several at once answers low enough for all of them. Zero says the
     *    implementation cannot report a limit: the caller will not read a
     *    failure as oversize on its word, and an OVERSIZE returned alongside
     *    it discards the record. So keep zero for a send that failed before
     *    there was a path, and answer a figure, the fallback if need be, for
     *    one returned as OVERSIZE.
     *  - **Return OVERSIZE where the platform can distinguish it**, so the
     *    caller learns the reason from the result rather than from the size.
     *    Collapsing it into FAILED is permitted for a stack that cannot tell
     *    the difference and no longer costs recovery: see the note on SendTo.
     *  - **SENT means the record has been handed to the network**, and licenses
     *    the caller to drop it. Do not return SENT for a datagram still queued
     *    behind something that may fail.
     *  - **Confirm the next hop is resolved before returning SENT**, where the
     *    stack discards a datagram it has accepted while it resolves the next
     *    hop's link address. Wait for it within a bound, and return FAILED if
     *    it is still unresolved. A stack that holds every accepted datagram
     *    until the address resolves, and retries the resolution itself, needs
     *    no check. Loss in transit is outside this contract: UDP cannot
     *    detect it (RFC 5426 section 4.1).
     *  - **Open and Close are the whole lifecycle.** Close is idempotent and safe
     *    on an unopened datagram, because the caller's failure paths call it.
     *  - **Refuse Open on a datagram that is already open.** Nothing in the
     *    library does it, so a second Open is a caller's fault rather than a
     *    reconnect: return false, leave what is held exactly as it was, and
     *    report SOLIDSYSLOG_CAT_BAD_ARGUMENT with
     *    SOLIDSYSLOG_DATAGRAM_ERROR_ALREADY_OPEN at
     *    SOLIDSYSLOG_BAD_ARGUMENT_SEVERITY, so the fault is seen rather than
     *    papered over. */
    struct SolidSyslogDatagram
    {
        bool (*Open)(struct SolidSyslogDatagram* base);
        enum SolidSyslogDatagramSendResult (*SendTo)(
            struct SolidSyslogDatagram* base,
            const void* buffer,
            size_t size,
            const struct SolidSyslogAddress* addr
        );
        size_t (*MaxPayload)(struct SolidSyslogDatagram* base);
        void (*Close)(struct SolidSyslogDatagram* base);
    };

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGDATAGRAMDEFINITION_H */
