/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  The setup-time wiring: the SolidSyslogConfig struct and SolidSyslog_Create /
 *  SolidSyslog_Destroy that build and release a logger from it. */
#ifndef SOLIDSYSLOGCONFIG_H
#define SOLIDSYSLOGCONFIG_H

#include <stdbool.h>
#include <stddef.h>

#include "SolidSyslogCaptureState.h"
#include "SolidSyslogDiscardPolicy.h"
#include "SolidSyslogHeaderFieldFunction.h"
#include "SolidSyslogTimestamp.h"
#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslog;
    struct SolidSyslogBuffer;
    struct SolidSyslogHeaderField;
    struct SolidSyslogScratch;
    struct SolidSyslogSender;
    struct SolidSyslogStore;
    struct SolidSyslogStructuredData;

    /** Called once when the logger halts: a queue has refused a record while the
     *  discard policy answers Halt. It runs on the task that calls
     *  SolidSyslog_Service, after the refusal has been reported and the halt
     *  raised as SOLIDSYSLOG_CAT_LOGGER_HALTED, so a callback that stops the
     *  device and never returns loses nothing the error handler would have
     *  seen. That category says what an error handler that stops the device
     *  itself means for this callback. */
    typedef void (*SolidSyslogHaltCallback)(void* context);

    /** Answers whether the logger is to report one of the library's own events
     *  as a syslog record of its own. */
    typedef bool (*SolidSyslogEventReportingFunction)(void* context);

    /** Answers whether the device knows where its collector is. */
    typedef bool (*SolidSyslogDestinationKnownFunction)(void* context);

    /** Answers whether the store may be used yet. */
    typedef bool (*SolidSyslogStoreReadyFunction)(void* context);

    /** Wiring for SolidSyslog_Create. NULL is safe for any field: Buffer,
     *  Sender, and Store fall back to their Null object and report an error
     *  (a no-op unless an error handler is installed; inject the Null* object
     *  instead to stay silent), while the callbacks fall back to nil defaults
     *  and Scratch to the stack scratch, with no error. Whatever you do provide must outlive the created handle;
     *  the config struct itself is only read during Create and may be transient. */
    struct SolidSyslogConfig
    {
        struct SolidSyslogBuffer* Buffer; /**< Also sets Log's blocking behaviour (inline vs enqueued). */
        struct SolidSyslogSender* Sender;
        SolidSyslogClockFunction Clock; /**< NULL leaves timestamps at the RFC 5424 nil value. */
        SolidSyslogHeaderFieldFunction GetHostname; /**< RFC 5424 HOSTNAME; NULL emits "-". */
        void* GetHostnameContext; /**< Passed back to the callback unchanged. */
        SolidSyslogHeaderFieldFunction GetAppName; /**< RFC 5424 APP-NAME; NULL emits "-". */
        void* GetAppNameContext; /**< Passed back to the callback unchanged. */
        SolidSyslogHeaderFieldFunction GetProcessId; /**< RFC 5424 PROCID; NULL emits "-". */
        void* GetProcessIdContext; /**< Passed back to the callback unchanged. */
        /** SolidSyslogNullStore_Get() means no store-and-forward. NULL does the
         *  same, and Create reports it as an error. */
        struct SolidSyslogStore* Store;
        struct SolidSyslogStructuredData** Sd; /**< @optional per-instance SD-ELEMENTs, before any per-message SD. */
        size_t SdCount;
        /** Asked, with DiscardPolicyContext, when Service has to decide what a
         *  refused record means: under Halt the logger stops moving records,
         *  and under Oldest it drops a record from the buffer that it holds
         *  for the sender once the buffer has filled behind it; a report of
         *  one of the library's own events keeps its place. Give the store
         *  and the buffer the same function at their own Create; the logger's
         *  answer decides those two things, the store's and the buffer's
         *  whether each evicts or refuses, and nothing checks that they agree.
         *  NULL applies Oldest. */
        SolidSyslogDiscardPolicyFunction GetDiscardPolicy;
        void* DiscardPolicyContext;
        SolidSyslogHaltCallback OnHalt; /**< @optional nothing is called when NULL. */
        void* HaltContext; /**< Passed back to OnHalt unchanged. */
        /** Where Log formats a message: on the stack of the task that logs
         *  (SolidSyslogStackScratch_Get(), and what NULL means) or in one buffer
         *  shared under a mutex (SolidSyslogSharedScratch_Create). */
        struct SolidSyslogScratch* Scratch;
        /** Asked, with EventReportingContext, on the task that calls
         *  SolidSyslog_Service, each time Service is about to report one of the
         *  library's own events: the logger holds no record and an event is
         *  waiting. False leaves that event, and any the pass had still to
         *  report, waiting for a pass when the answer is true, and lets this
         *  pass return SOLIDSYSLOG_SERVICE_IDLE whatever is raised later in
         *  it. A loop waiting on IDLE is not
         *  woken when the answer turns true; the next Log, or a poll, makes the
         *  report. A report already made is not held back. Because it is asked
         *  rather than read once at Create, a device can turn reporting off and
         *  on while it runs. NULL means on. */
        SolidSyslogEventReportingFunction IsEventReportingOn;
        void* EventReportingContext; /**< Passed back to IsEventReportingOn unchanged. */
        /** Asked, with DestinationKnownContext, on the task that calls
         *  SolidSyslog_Service, on each pass that has a record to offer to the
         *  sender, before it is offered. False holds the record back: the pass
         *  still drains the buffer into the store, offers nothing to the
         *  sender, so no delivery, resolve or connection event is raised, and
         *  returns what it would for a sender that refuses; a later pass whose
         *  answer is true sends. The store's own events are raised as they
         *  would be for a collector that is down, and so is the buffer's
         *  discard policy when the store keeps nothing. The question is about
         *  the device, not the collector: whether it is yet able to send. It
         *  covers everything of the device's own that sending waits on - where
         *  the collector is, for a destination read from configuration that
         *  arrives after the first events are logged, a network that is not
         *  yet up, and credentials not yet provisioned. A collector the device
         *  is ready for but cannot reach is what the sender's delivery events
         *  report.
         *  SolidSyslogPassthroughBuffer sends on the task that logs and never
         *  reaches this gate. NULL means known. */
        SolidSyslogDestinationKnownFunction IsDestinationKnown;
        void* DestinationKnownContext; /**< Passed back to IsDestinationKnown unchanged. */
        /** Asked, with CaptureStateContext, on the task that logs, at each Log
         *  before the record is formatted, and on the task that calls
         *  SolidSyslog_Service, at the start of each pass. Undecided is the
         *  device before it has read its configuration: Log formats and
         *  enqueues as usual, and the pass reads nothing from the buffer, makes
         *  no report, and returns SOLIDSYSLOG_SERVICE_BLOCKED; the store still
         *  sends what it holds, under IsDestinationKnown. On captures. Off is
         *  the user's opt-out: Log drops the record unformatted, so it consumes
         *  no sequence number and is not reported as a loss, and a pass that
         *  finds the device off, never having found it on, discards the
         *  records the buffer holds, since they were logged while undecided on
         *  a device whose user had opted out, and makes no report of the
         *  library's own, as while undecided, so a device that powers up off
         *  adds no record to its store. The discard is the pass's: a device
         *  that answers on again before a pass has found it off keeps those
         *  records. Once the device has answered on,
         *  at a Log or a pass, nothing in the buffer is ever discarded: a pass
         *  that finds it off drains as usual, so what was logged before the
         *  opt-out, the deactivation record among it, is delivered. Log the
         *  deactivation and then answer off, from one task; answer on and then
         *  log the reactivation. The records held while undecided are in RAM
         *  alone, under the buffer's discard policy. SolidSyslogPassthroughBuffer
         *  sends on the task that logs and cannot hold. NULL means on. */
        SolidSyslogCaptureStateFunction GetCaptureState;
        void* CaptureStateContext; /**< Passed back to GetCaptureState unchanged. */
        /** Asked, with StoreReadyContext, on the task that calls
         *  SolidSyslog_Service, at each pass, after GetCaptureState. False is a
         *  device whose store cannot be used yet: its media is not mounted, or
         *  the key of its security policy is not in place. Log formats and
         *  enqueues as usual, and the pass reads nothing from the buffer, makes
         *  no report, sends nothing, calls nothing on the store, and returns
         *  SOLIDSYSLOG_SERVICE_BLOCKED. Nothing is sent because a record sent
         *  directly would go ahead of older ones the store holds. A record the
         *  logger already holds waits. A pass held this way does not halt the
         *  logger, and does not discard what a device since found off logged
         *  while undecided; the first pass let through does what it would have.
         *  The records held are in RAM alone, under the buffer's discard policy.
         *  The answer may turn false again, and the pass is held again.
         *  SolidSyslogBlockStore opens its device at its first use, not at
         *  Create, so a logger wired this way can be created, and logged to,
         *  before its volume is mounted. SolidSyslogPassthroughBuffer sends on
         *  the task that logs and never reaches this gate. NULL means ready. */
        SolidSyslogStoreReadyFunction IsStoreReady;
        void* StoreReadyContext; /**< Passed back to IsStoreReady unchanged. */
    };

    /** Create a logger from @p config. Never returns NULL: on a NULL config or
     *  an exhausted instance pool it reports via SolidSyslog_Error and returns a
     *  shared null instance whose Log/Service silently drop, so callers need not
     *  null-check the result. */
    struct SolidSyslog* SolidSyslog_Create(const struct SolidSyslogConfig* config);

    /** Release the logger's pool slot, and forget every library event it has
     *  not yet reported, so a logger created afterwards reports only what
     *  happens after it. Does not free the injected Buffer, Sender, Store, or
     *  Sd objects; the caller owns those. A NULL, foreign, or already-destroyed
     *  handle is reported via SolidSyslog_Error and ignored. */
    void SolidSyslog_Destroy(struct SolidSyslog * handle);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGCONFIG_H */
