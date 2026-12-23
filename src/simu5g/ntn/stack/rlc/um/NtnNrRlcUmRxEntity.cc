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

#include "simu5g/ntn/stack/rlc/um/NtnNrRlcUmRxEntity.h"

#include "simu5g/ntn/common/NtnTimers.h"

namespace simu5g {

using namespace omnetpp;

Define_Module(NtnNrRlcUmRxEntity);

void NtnNrRlcUmRxEntity::initMode(LteMacBase *mac)
{
    NrRlcUmRxEntity::initMode(mac);

    simtime_t roundTripDelay = getCellRoundTripDelayOfBearer(this);
    if (roundTripDelay != SIMTIME_ZERO)
        t_Reassembly = computeNtnReassemblyTimer(this, roundTripDelay);
}

} // namespace simu5g
