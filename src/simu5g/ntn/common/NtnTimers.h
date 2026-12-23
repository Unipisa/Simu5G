//
//                  Simu5G
//
// Copyright (C) 2012-2021 Giovanni Nardini, Giovanni Stea, Antonio Virdis et al. (University of Pisa)
// Copyright (C) 2022-2026 Giovanni Nardini, Giovanni Stea et al. (University of Pisa)
//
// This file is part of a software released under the license included in file
// "license.pdf". Please read LICENSE and README files before using it.
// The above files and the present reference are part of the software itself,
// and cannot be removed from it.
//

#ifndef _NTNTIMERS_H_
#define _NTNTIMERS_H_

#include "simu5g/common/LteCommon.h"

namespace simu5g {

/**
 * The timers that are derived from the round-trip delay of the cell. The standard allows
 * a list of values for each.
 */
enum class NtnTimer {
    POLL_RETRANSMIT,    // TS 38.331, T-PollRetransmit
    REASSEMBLY,         // TS 38.331, T-Reassembly and T-ReassemblyExt-r17
    STATUS_PROHIBIT,    // TS 38.331, T-StatusProhibit
    RETX_BSR,           // TS 38.331, retxBSR-Timer
    RAC_BACKOFF         // TS 38.321, table 7.2-1
};

/** The smallest allowed value that is not less than the given one; an error if there is none. */
simtime_t roundUpToAllowedValue(NtnTimer timer, simtime_t value);

/** The largest allowed value that is not greater than the given one, or the smallest of all if there is none. */
simtime_t roundDownToAllowedValue(NtnTimer timer, simtime_t value);

/** The number of slots that cover the given time. */
int64_t durationToSlots(simtime_t duration, double slotDuration);

/**
 * Worst-case round-trip delay of the cell of an RLC entity's bearer, zero if the cell is
 * terrestrial. The entity has the parameters macModule and ntnBinderModule.
 */
simtime_t getCellRoundTripDelayOfBearer(cComponent *rlcEntity);

/**
 * The reassembly timer of an RLC entity in a satellite cell: that of the ntnReassemblyTimer
 * parameter or, if negative, one round trip for each transmission that H-ARQ may do
 * (TR 38.821, 7.2.2.1). If no H-ARQ process has feedback for the data that the entity
 * receives, there are no retransmissions to wait for, and it is the t_Reassembly of the
 * terrestrial cells.
 */
simtime_t computeNtnReassemblyTimer(cComponent *rlcEntity, simtime_t roundTripDelay);

} // namespace simu5g

#endif
