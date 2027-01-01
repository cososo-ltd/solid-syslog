/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  The Stream vtable (Open / Send / Read / Close) - the byte-stream (TCP, TLS
 *  over TCP) transport contract an implementor fills in (the Stream extension
 *  point). */
#ifndef SOLIDSYSLOGSTREAMDEFINITION_H
#define SOLIDSYSLOGSTREAMDEFINITION_H

#include <stdbool.h>
#include <stddef.h>

#include "SolidSyslogStream.h"
#include "SolidSyslogExternC.h"

struct SolidSyslogAddress;

SOLIDSYSLOG_EXTERN_C_BEGIN

    /** The contract a byte-stream transport (TCP, TLS over TCP) fills in; the
     *  library drives it from the servicing pass, so it need not be reentrant.
     *  What a caller may expect of each call is documented on the corresponding
     *  SolidSyslogStream_* function in SolidSyslogStream.h; what follows is the
     *  same contract as obligations on the implementer. */
    struct SolidSyslogStream
    {
        /** Bound the connect, and any handshake above it. One servicing pass
         *  drives every sender, so a connect that blocks stalls the whole drain,
         *  not just this stream. Leave nothing open on a failed path: the caller
         *  retries with a bare Open and never calls Close first.
         *
         *  Report a failed Open once per run, not once per attempt. The sender
         *  retries on every servicing pass while the destination is down, and
         *  its own DELIVERY_FAILED already marks the edge, so a stream that
         *  reports every attempt floods the handler with one fact. A run is
         *  every failed Open until one succeeds. A detail reports the first
         *  time it is met in a run, with its native code: that is the
         *  diagnostic the sender's event does not carry. Met again in the run
         *  it is silent, whatever its native code and whatever was reported in
         *  between: the sender tries each of the destination's addresses in
         *  turn, and two that fail differently would otherwise report on
         *  every attempt. An Open that succeeds ends the run. There is no
         *  restored event of the stream's own: the sender's DELIVERY_RESTORED
         *  is that. Keep the run per instance, empty when the instance is
         *  created, so a reused pool slot starts a run of its own.
         *
         *  Refuse Open on a stream that is already open. Nothing in the library
         *  does it, so a second Open is a caller's fault rather than a
         *  reconnect: return false, leave the connection held exactly as it was
         *  (the one failed path that closes nothing), and report
         *  SOLIDSYSLOG_CAT_BAD_ARGUMENT with
         *  SOLIDSYSLOG_TCP_STREAM_ERROR_ALREADY_OPEN, or a TLS stream's
         *  SOLIDSYSLOG_TLS_STREAM_ERROR_ALREADY_OPEN, at
         *  SOLIDSYSLOG_BAD_ARGUMENT_SEVERITY, so the fault is seen rather than
         *  papered over. */
        bool (*Open)(struct SolidSyslogStream* base, const struct SolidSyslogAddress* addr);
        /** Called by whatever opened this stream when the Open it answered true
         *  to came to nothing: what it was opened for then failed. Carry on the
         *  run that Open ended, as though it had not succeeded, so a detail
         *  already reported in the run stays reported. A stream carried on
         *  another makes this call on it when its own Open fails after that
         *  one opened, before it closes it; otherwise a connect that fails at
         *  one of the destination's addresses is reported again each time the
         *  stream above fails at another. Pass the call on to a stream this one
         *  is carried on. A stream that reports no failed Open does nothing. */
        void (*OpenAbandoned)(struct SolidSyslogStream* base);
        /** All-or-nothing. Never report a partial write as success - the record
         *  is gone from the caller's hands once you return true. If the whole
         *  buffer cannot go, close internally and return false; the caller
         *  reopens and store-and-forward replays.
         *
         *  Bound it. One servicing pass drives every sender, so a send that
         *  blocks stalls the whole drain, as a connect that blocks does. Either
         *  fail a send the stack cannot take at once, or wait for room no
         *  longer than a bound your header states.
         *
         *  A peer that has closed its end is the case to watch: a transport
         *  that stays writable after one will take a record nothing can
         *  deliver, and returning true there loses it. Establish that the
         *  connection is still whole, however your stack says so, before you
         *  accept the record. */
        bool (*Send)(struct SolidSyslogStream* base, const void* buffer, size_t size);
        /** Return 0 when nothing is available, never a negative - the two are
         *  acted on differently, and a would-block reported as an error costs a
         *  reconnect on an idle link. Reserve the negative return for a real
         *  teardown, and close internally before making it.
         *
         *  A read of no bytes returns 0 and leaves the connection open. Some
         *  stacks answer a zero-length read with zero, the value that otherwise
         *  reports a peer close, so return before calling the stack rather than
         *  interpreting its answer. */
        SolidSyslogSsize (*Read)(struct SolidSyslogStream* base, void* buffer, size_t size);
        /** Idempotent, and leaves the instance reusable - a later Open
         *  reconnects it. Called on a stream that is already closed, on one that
         *  never opened, and again from Destroy. */
        void (*Close)(struct SolidSyslogStream* base);
        /** Report a monotonic version of this stream's own configuration - what it
         *  will present or accept on the next Open. Bump it when that changes and
         *  the sender reconnects on its next pass. Polled every Send, so it must be
         *  cheap and pure. Make the change before moving the version: the sender
         *  may reconnect on the very next record, and a version moved first lets
         *  it reopen with the configuration being replaced. A stream with nothing
         *  to change reports 0 for its lifetime. */
        uint32_t (*Version)(struct SolidSyslogStream* base);
    };

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGSTREAMDEFINITION_H */
