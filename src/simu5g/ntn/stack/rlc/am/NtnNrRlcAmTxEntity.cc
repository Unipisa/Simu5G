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

#include "simu5g/ntn/stack/rlc/am/NtnNrRlcAmTxEntity.h"

#include "simu5g/ntn/common/NtnTimers.h"

namespace simu5g {

using namespace omnetpp;

Define_Module(NtnNrRlcAmTxEntity);

void NtnNrRlcAmTxEntity::initialize(int stage)
{
    // the entity is created with the bearer, when the nodes have their positions
    simtime_t roundTripDelay = stage == inet::INITSTAGE_LOCAL ? getCellRoundTripDelayOfBearer(this) : SIMTIME_ZERO;
    if (roundTripDelay != SIMTIME_ZERO)
        par("maxRtxThreshold") = par("ntnMaxRtxThreshold").intValue();    // read by the base class

    NrRlcAmTxEntity::initialize(stage);

    if (roundTripDelay != SIMTIME_ZERO) {
        tPollRetransmit_ = computePollRetransmitTimer(roundTripDelay);
        if (par("ntnCheckPollRetransmitTimer") && tPollRetransmit_ <= roundTripDelay)
            throw cRuntimeError("The poll retransmission timer of %g ms does not cover the round-trip delay of the cell, %g ms",
                    tPollRetransmit_.dbl() * 1000, roundTripDelay.dbl() * 1000);
    }
}

simtime_t NtnNrRlcAmTxEntity::computePollRetransmitTimer(simtime_t roundTripDelay) const
{
    simtime_t configured = par("ntnPollRetransmitTimer");
    if (configured >= SIMTIME_ZERO)
        return configured;

    // besides the round trip, the peer needs time to get a grant for its answer, as in a terrestrial cell
    return roundUpToAllowedValue(NtnTimer::POLL_RETRANSMIT, roundTripDelay + par("t_PollRetransmit"));
}

} // namespace simu5g
