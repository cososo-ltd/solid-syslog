/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  Which of a host's addresses a Resolve is asked for. */
#ifndef SOLIDSYSLOGADDRESSCHOICE_H
#define SOLIDSYSLOGADDRESSCHOICE_H

/** A host may have several addresses. The last two choices are made against
 *  the address the caller's storage holds from its last Resolve, and both give
 *  the host's first address where the host no longer has that one. */
enum SolidSyslogAddressChoice
{
    SOLIDSYSLOG_ADDRESS_CHOICE_FIRST, /**< The first the lookup gives. */
    SOLIDSYSLOG_ADDRESS_CHOICE_SAME, /**< The one held, to connect to it again. */
    SOLIDSYSLOG_ADDRESS_CHOICE_NEXT /**< The one after the one held, which could not be opened. */
};

#endif /* SOLIDSYSLOGADDRESSCHOICE_H */
