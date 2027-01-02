/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  The error-reporting API: SolidSyslog_SetErrorHandler to install a handler,
 *  SolidSyslog_Error to emit, and the event's Severity / Source / Category /
 *  Detail axes a handler reads. */
#ifndef SOLIDSYSLOGERROR_H
#define SOLIDSYSLOGERROR_H

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogExternC.h"
#include "SolidSyslogPrival.h"

/*
 * Policy severities for the universal lifecycle categories - one authoritative
 * level per category so the choice cannot drift across the dozens of emit
 * sites that raise them. See docs/error-severity.md. BAD_CONFIG is split: a
 * fatal misconfig (Create fell back to the Null object) uses the macro below,
 * while a degraded-but-delivering misconfig emits SOLIDSYSLOG_SEVERITY_WARNING
 * directly at the site - the two are genuinely different levels, so a single
 * shared macro would be a footgun.
 */
#define SOLIDSYSLOG_POOL_EXHAUSTED_SEVERITY SOLIDSYSLOG_SEVERITY_CRITICAL
#define SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY SOLIDSYSLOG_SEVERITY_CRITICAL
#define SOLIDSYSLOG_BAD_ARGUMENT_SEVERITY SOLIDSYSLOG_SEVERITY_CRITICAL
#define SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY SOLIDSYSLOG_SEVERITY_WARNING

/*
 * A failed stream connect splits two ways, and both levels get a macro because
 * every TCP backend raises the same shared detail codes - a literal per emit
 * site would restate one policy in four places. LOCAL is the device's own
 * shortfall: no endpoint, or a stack that would not start the attempt, which
 * waiting does not clear. REMOTE is the destination not
 * answering, which the next Service pass retries and which the Sender already
 * summarises at WARNING.
 */
#define SOLIDSYSLOG_STREAM_CONNECT_LOCAL_SEVERITY SOLIDSYSLOG_SEVERITY_ERROR
#define SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY SOLIDSYSLOG_SEVERITY_WARNING

/*
 * A failed file system call gets a macro for the same reason: the
 * SolidSyslogFileErrors codes raised under it are shared by every File
 * backend. See docs/error-severity.md.
 */
#define SOLIDSYSLOG_FILE_IO_FAILED_SEVERITY SOLIDSYSLOG_SEVERITY_ERROR

/*
 * A failed flash operation gets a macro for the same reason: the category is
 * raised by the flash block device and by every NorFlash backend. See
 * docs/error-severity.md.
 */
#define SOLIDSYSLOG_NOR_FLASH_IO_FAILED_SEVERITY SOLIDSYSLOG_SEVERITY_ERROR

/*
 * A next hop that does not resolve gets a macro for the same reason: the
 * SolidSyslogDatagramErrors code raised under it is shared by every Datagram
 * backend. See docs/error-severity.md.
 */
#define SOLIDSYSLOG_DATAGRAM_NEXT_HOP_UNRESOLVED_SEVERITY SOLIDSYSLOG_SEVERITY_WARNING

SOLIDSYSLOG_EXTERN_C_BEGIN

    /** How a source names its detail codes: the SolidSyslog<Vocabulary>Errors_Name
     *  of the enum it reports through. */
    typedef const char* (*SolidSyslogErrorDetailNameFunction)(int32_t detail);

    /** The identity of an error-emitting class. There is one extern instance per
     *  class (e.g. SolidSyslogLoggerErrorSource); a handler recognises the emitter by
     *  matching Source against that instance's address, not by reading Name. */
    struct SolidSyslogErrorSource
    {
        const char* Name; /**< Human-readable tag for logging; not the match key. */
        /** Names this source's detail codes. An integrator's own source may
         *  leave it NULL. */
        SolidSyslogErrorDetailNameFunction DetailName;
    };

    /** What a handler receives. Source, Category and Detail are orthogonal axes:
     *  Source is the extensible identity (match by pointer against the emitting
     *  class's extern), Category is the portable reaction axis
     *  (SolidSyslogErrorCategory.h) a handler can switch on without knowing the
     *  Source, and Detail is the fine-grained code within that Source, the
     *  per-class enum SolidSyslog<Class>Errors value. NativeCode is the
     *  platform's own code behind the fault, valid only when HasNativeCode is
     *  set. Severity is an independent urgency axis (how bad, now), not
     *  who-must-fix; see docs/error-severity.md. */
    struct SolidSyslogErrorEvent
    {
        enum SolidSyslogSeverity Severity;
        uint16_t Category;
        /** Whether NativeCode means anything: a platform's code can be 0. */
        bool HasNativeCode;
        const struct SolidSyslogErrorSource* Source;
        int32_t Detail;
        /** The platform's own code for the fault - errno, an FRESULT, an lfs_*
         *  error... - read only when HasNativeCode is set. */
        int32_t NativeCode;
    };

    /** Installed via SolidSyslog_SetErrorHandler; @p context is passed back
     *  unchanged. The event is only valid for the duration of the call.
     *
     *  The handler runs on the task that met the fault, often part way through a
     *  SolidSyslog call, and must not call back into SolidSyslog - not
     *  SolidSyslog_Log, SolidSyslog_Service, nor any Create or Destroy. Senders and
     *  streams are not reentrant, so a call from the handler can re-enter one in
     *  the middle of an operation, and a log that fails reports again, which
     *  recurses. Record the event instead - count it, set a flag, or queue a copy
     *  of it - and act on it from your own code once the handler has returned. */
    typedef void (*SolidSyslogErrorHandler)(void* context, const struct SolidSyslogErrorEvent* event);

    /** The detail's name, through the event's source, to read beside the
     *  category's. NULL when there is nothing to name: no source, a source
     *  without names, or a code outside its vocabulary. The NativeCode is the
     *  platform's own and is never named. */
    const char* SolidSyslogErrorEvent_DetailName(const struct SolidSyslogErrorEvent* event);

    /** Install the single global error handler. Intended for setup-time
     *  configuration: the slot is one shared pointer, not synchronised against
     *  concurrent SolidSyslog_Error emissions. The default handler is a silent
     *  no-op; passing @p handler = NULL restores it. */
    void SolidSyslog_SetErrorHandler(SolidSyslogErrorHandler handler, void* context);

    /** Emit an event to the installed handler. Called from inside the library at
     *  fault sites; integrators building their own Sources call it too. The
     *  event carries no native code. */
    void SolidSyslog_Error(
        enum SolidSyslogSeverity severity,
        const struct SolidSyslogErrorSource* source,
        uint16_t category,
        int32_t detail
    );

    /** As SolidSyslog_Error, with the platform's own code for the fault in the
     *  event's NativeCode and HasNativeCode set. For a fault the platform gave
     *  no code for, call SolidSyslog_Error instead. */
    void SolidSyslog_ErrorWithNativeCode(
        enum SolidSyslogSeverity severity,
        const struct SolidSyslogErrorSource* source,
        uint16_t category,
        int32_t detail,
        int32_t nativeCode
    );

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGERROR_H */
