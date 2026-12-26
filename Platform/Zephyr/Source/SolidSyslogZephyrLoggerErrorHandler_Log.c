/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogPrival.h"

#include <zephyr/logging/log.h>

#include <stdbool.h>
#include <stddef.h>

#if defined(CONFIG_SOLIDSYSLOG_LOGGER_ERROR_HANDLER_LOG)

LOG_MODULE_REGISTER(solidsyslog, CONFIG_SOLIDSYSLOG_LOGGER_LOG_LEVEL);

static void ZephyrLoggerErrorHandler_WriteToLog(void* context, const struct SolidSyslogErrorEvent* event);
static inline void ZephyrLoggerErrorHandler_Write(const struct SolidSyslogErrorEvent* event);
static inline void ZephyrLoggerErrorHandler_WriteWithNativeCode(const struct SolidSyslogErrorEvent* event);
static inline bool ZephyrLoggerErrorHandler_IsError(const struct SolidSyslogErrorEvent* event);
static inline bool ZephyrLoggerErrorHandler_IsWarning(const struct SolidSyslogErrorEvent* event);
static inline bool ZephyrLoggerErrorHandler_IsInformation(const struct SolidSyslogErrorEvent* event);
static inline const char* ZephyrLoggerErrorHandler_SourceName(const struct SolidSyslogErrorEvent* event);
static inline const char* ZephyrLoggerErrorHandler_NameOrUnnamed(const char* name);

/* For a build whose Kconfig sends SolidSyslog's faults to Zephyr's log. */
void SolidSyslogZephyrLoggerErrorHandler_Install(void)
{
    SolidSyslog_SetErrorHandler(ZephyrLoggerErrorHandler_WriteToLog, NULL);
}

/* The handler's contract is SolidSyslogError.h's: it runs on the thread that
 * met the fault and does not call back into SolidSyslog. Writing to Zephyr's
 * log keeps it. */
static void ZephyrLoggerErrorHandler_WriteToLog(void* context, const struct SolidSyslogErrorEvent* event)
{
    (void) context;
    if (event->HasNativeCode)
    {
        ZephyrLoggerErrorHandler_WriteWithNativeCode(event);
    }
    else
    {
        ZephyrLoggerErrorHandler_Write(event);
    }
}

/* Zephyr fixes a line's level where it is written, so each level is a call
 * of its own. */
static inline void ZephyrLoggerErrorHandler_Write(const struct SolidSyslogErrorEvent* event)
{
    const char* source = ZephyrLoggerErrorHandler_SourceName(event);
    const char* category = ZephyrLoggerErrorHandler_NameOrUnnamed(SolidSyslogErrorCategory_Name(event->Category));
    const char* detail = ZephyrLoggerErrorHandler_NameOrUnnamed(SolidSyslogErrorEvent_DetailName(event));
    unsigned int categoryNumber = (unsigned int) event->Category;
    int detailNumber = (int) event->Detail;
    if (ZephyrLoggerErrorHandler_IsError(event))
    {
        LOG_ERR("%s: %s (%u) %s (%d)", source, category, categoryNumber, detail, detailNumber);
    }
    else if (ZephyrLoggerErrorHandler_IsWarning(event))
    {
        LOG_WRN("%s: %s (%u) %s (%d)", source, category, categoryNumber, detail, detailNumber);
    }
    else if (ZephyrLoggerErrorHandler_IsInformation(event))
    {
        LOG_INF("%s: %s (%u) %s (%d)", source, category, categoryNumber, detail, detailNumber);
    }
    else
    {
        LOG_DBG("%s: %s (%u) %s (%d)", source, category, categoryNumber, detail, detailNumber);
    }
}

static inline const char* ZephyrLoggerErrorHandler_SourceName(const struct SolidSyslogErrorEvent* event)
{
    const char* name = NULL;
    if (event->Source != NULL)
    {
        name = event->Source->Name;
    }
    return ZephyrLoggerErrorHandler_NameOrUnnamed(name);
}

static inline const char* ZephyrLoggerErrorHandler_NameOrUnnamed(const char* name)
{
    const char* shown = "?";
    if (name != NULL)
    {
        shown = name;
    }
    return shown;
}

static inline bool ZephyrLoggerErrorHandler_IsError(const struct SolidSyslogErrorEvent* event)
{
    return event->Severity <= SOLIDSYSLOG_SEVERITY_ERROR;
}

static inline bool ZephyrLoggerErrorHandler_IsWarning(const struct SolidSyslogErrorEvent* event)
{
    return event->Severity == SOLIDSYSLOG_SEVERITY_WARNING;
}

static inline bool ZephyrLoggerErrorHandler_IsInformation(const struct SolidSyslogErrorEvent* event)
{
    return event->Severity <= SOLIDSYSLOG_SEVERITY_INFORMATIONAL;
}

static inline void ZephyrLoggerErrorHandler_WriteWithNativeCode(const struct SolidSyslogErrorEvent* event)
{
    const char* source = ZephyrLoggerErrorHandler_SourceName(event);
    const char* category = ZephyrLoggerErrorHandler_NameOrUnnamed(SolidSyslogErrorCategory_Name(event->Category));
    const char* detail = ZephyrLoggerErrorHandler_NameOrUnnamed(SolidSyslogErrorEvent_DetailName(event));
    unsigned int categoryNumber = (unsigned int) event->Category;
    int detailNumber = (int) event->Detail;
    int native = (int) event->NativeCode;
    if (ZephyrLoggerErrorHandler_IsError(event))
    {
        LOG_ERR("%s: %s (%u) %s (%d), native %d", source, category, categoryNumber, detail, detailNumber, native);
    }
    else if (ZephyrLoggerErrorHandler_IsWarning(event))
    {
        LOG_WRN("%s: %s (%u) %s (%d), native %d", source, category, categoryNumber, detail, detailNumber, native);
    }
    else if (ZephyrLoggerErrorHandler_IsInformation(event))
    {
        LOG_INF("%s: %s (%u) %s (%d), native %d", source, category, categoryNumber, detail, detailNumber, native);
    }
    else
    {
        LOG_DBG("%s: %s (%u) %s (%d), native %d", source, category, categoryNumber, detail, detailNumber, native);
    }
}

#endif /* CONFIG_SOLIDSYSLOG_LOGGER_ERROR_HANDLER_LOG */
