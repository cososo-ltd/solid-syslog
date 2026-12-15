/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  A store-and-forward Store backed by a BlockDevice: records are appended to
 *  the current write block, and once a block fills the write rolls to the next,
 *  giving durable retention across a restart. The store resumes from whatever
 *  records are already on the device (scanning the read block, honouring any
 *  per-record integrity trailer from the injected SecurityPolicy) so a reboot
 *  keeps unsent records queued. It opens the device and resumes at its first
 *  use - the first write, read or has-unsent, which is normally the first
 *  SolidSyslog_Service pass SolidSyslogConfig.IsStoreReady lets through - and
 *  not at Create, which leaves the device alone. Until then GetUsedBytes
 *  answers 0, and neither it, GetTotalBytes nor MarkSent opens the device. A block missing from the set, as a filesystem
 *  check can leave after a power loss, costs only its own records: the blocks
 *  around it are kept and delivered in order, and nothing is written into the
 *  gap while it lies among them. A block the read has finished with - each of
 *  its records delivered, rejected or given up as damaged - is removed from
 *  the device as the read moves on from it.
 *
 *  MaxBlocks caps retention; the injected discard policy governs the overflow
 *  once every block is full - Oldest evicts the oldest block to keep accepting
 *  writes, Newest and Halt refuse the incoming record, and under Halt the
 *  logger stops at that refusal. An optional capacity-threshold function
 *  (queried each Write) gives early warning that the store is filling: each
 *  crossing raises SOLIDSYSLOG_CAT_STORE_THRESHOLD_CROSSED and then calls the
 *  edge-triggered OnThresholdCrossed callback, where one is set. Both happen on
 *  whichever task calls into the store - normally the one that calls
 *  SolidSyslog_Service - the store's first use included, when the resumed
 *  store is already at or above the threshold.
 *
 *  The first block device operation that fails freezes the store, as
 *  SOLIDSYSLOG_CAT_STORE_FROZEN describes - opening the device included, so a
 *  volume has to be mounted before the store's first use. A read
 *  that runs past the end of a block's data, as a power cut mid-append leaves,
 *  is damaged data rather than a failed device, and does not freeze it.
 *
 *  Internally each pool slot composes an inner RecordStore over a BlockSequence,
 *  both drawn from sibling pools; a block too small for one worst-case record is
 *  grown to fit and reported as a WARNING rather than failing Create. */
#ifndef SOLIDSYSLOGBLOCKSTORE_H
#define SOLIDSYSLOGBLOCKSTORE_H

#include <stddef.h>

#include "SolidSyslogDiscardPolicy.h"
#include "SolidSyslogExternC.h"

struct SolidSyslogStore;

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogBlockDevice;
    struct SolidSyslogSecurityPolicy;

    /** Returns the capacity threshold in bytes; 0 disables. Queried on every Write. */
    typedef size_t (*SolidSyslogStoreThresholdFunction)(void* context);

    /** Edge-triggered: fires once when used-bytes rises from below the threshold to
     *  at-or-above (re-armed when it drops back below), after the crossing is
     *  raised as SOLIDSYSLOG_CAT_STORE_THRESHOLD_CROSSED. Runs on whichever
     *  task calls into the store - normally the one that calls
     *  SolidSyslog_Service - the store's first use included, when the resumed
     *  store is already at or above the threshold. */
    typedef void (*SolidSyslogStoreThresholdCallback)(void* context);

    /** Wiring for SolidSyslogBlockStore_Create. The threshold is active when
     *  GetCapacityThreshold is set, and a crossing is raised as an event whether or
     *  not OnThresholdCrossed is; each callback's context is passed back
     *  unchanged. Every injected object is caller-owned and must outlive the store;
     *  Destroy releases only the store's own slot. */
    struct SolidSyslogBlockStoreConfig
    {
        /** Required: Create refuses a NULL device, and one with fewer than four
         *  blocks. SolidSyslogNullBlockDevice_Get() says no store is wanted:
         *  Create gives the Null store and reports nothing. The block store is
         *  the sole writer. */
        struct SolidSyslogBlockDevice* BlockDevice;
        /** Retention ceiling in blocks, clamped to between 2 and the device's
         *  block count less 2; GetDiscardPolicy governs the overflow. The record
         *  that takes a new block is appended before the oldest is evicted, so an
         *  eviction that fails freezes the store with one block more than this
         *  on the media, that record in it, and the next start keeps it. The
         *  write is still answered as not retained, so the record is sent
         *  directly as well, and the next start may send it again.
         *
         *  A start that finds more blocks than this - after such a freeze, a
         *  power cut before the eviction, or a ceiling lowered between runs -
         *  keeps them all. Under Oldest the first write that needs a new block
         *  evicts the oldest down to the ceiling before taking it, reported as
         *  any eviction is; under Newest and Halt the store is full, and
         *  refuses as a full store does. */
        size_t MaxBlocks;
        /** Asked, with DiscardPolicyContext, on a write the full store cannot
         *  fit: Oldest evicts the oldest block, Newest and Halt refuse the record.
         *  NULL applies Oldest. Records lost either way are reported as
         *  SOLIDSYSLOG_CAT_STORE_RECORDS_LOST describes. */
        SolidSyslogDiscardPolicyFunction GetDiscardPolicy;
        void* DiscardPolicyContext;
        struct SolidSyslogSecurityPolicy* SecurityPolicy; /**< @optional no per-record integrity trailer when NULL. */
        SolidSyslogStoreThresholdFunction GetCapacityThreshold; /**< @optional no threshold when NULL. */
        SolidSyslogStoreThresholdCallback OnThresholdCrossed; /**< @optional nothing is called when NULL. */
        void* ThresholdContext; /**< Shared by GetCapacityThreshold and OnThresholdCrossed. */
    };

    /** Create a store from @p config. The device is not opened until the
     *  store's first use, which resumes from any records already on it. Each of
     *  these is reported at CRITICAL and falls back to the shared NullStore: a
     *  NULL config or BlockDevice, a BlockDevice with too few blocks, an
     *  exhausted pool, a failed inner allocation, and a SecurityPolicy whose
     *  trailer is wider than SOLIDSYSLOG_MAX_INTEGRITY_SIZE, since storing
     *  records without it would leave them unprotected. A block too small for
     *  one worst-case record is grown to fit and reported as a WARNING, not a
     *  failure. */
    struct SolidSyslogStore* SolidSyslogBlockStore_Create(const struct SolidSyslogBlockStoreConfig* config);
    /** Release the pool slot; does not destroy the injected BlockDevice or
     *  SecurityPolicy. */
    void SolidSyslogBlockStore_Destroy(struct SolidSyslogStore * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGBLOCKSTORE_H */
