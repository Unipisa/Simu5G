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

#include "simu5g/ntn/stack/rlc/am/NtnNrRlcAmRxEntity.h"

#include "simu5g/ntn/common/NtnTimers.h"
#include "simu5g/ntn/stack/rlc/am/NtnNrRlcAmTxEntity.h"

namespace simu5g {

using namespace omnetpp;

Define_Module(NtnNrRlcAmRxEntity);

void NtnNrRlcAmRxEntity::initMode()
{
    NrRlcAmRxEntity::initMode();

    simtime_t roundTripDelay = getCellRoundTripDelayOfBearer(this);
    if (roundTripDelay == SIMTIME_ZERO)
        return;

    tReassembly_ = computeNtnReassemblyTimer(this, roundTripDelay);

    tStatusProhibit_ = par("ntnStatusProhibitTimer");
    if (tStatusProhibit_ < SIMTIME_ZERO) {
        // the timer of the peer is taken to be that of the transmitting side of this entity
        auto *tx = check_and_cast<NtnNrRlcAmTxEntity *>(getParentModule()->getSubmodule("tx"));
        tStatusProhibit_ = roundDownToAllowedValue(NtnTimer::STATUS_PROHIBIT, tx->computePollRetransmitTimer(roundTripDelay) - roundTripDelay);
    }
}

} // namespace simu5g
