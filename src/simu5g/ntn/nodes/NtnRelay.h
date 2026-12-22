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

#ifndef _NTNRELAY_H_
#define _NTNRELAY_H_

#include <inet/common/ModuleRefByPar.h>

#include "simu5g/common/LteCommon.h"
#include "simu5g/ntn/binder/NtnBinder.h"

namespace simu5g {

using namespace omnetpp;

/**
 * See the NED documentation of NtnRelay.
 */
class NtnRelay : public cSimpleModule
{
  protected:
    inet::ModuleRefByPar<NtnBinder> ntnBinder_;
    MacNodeId nodeId_ = NODEID_NONE;
    simtime_t relayDelay_;

  protected:
    void initialize(int stage) override;
    int numInitStages() const override { return inet::NUM_INIT_STAGES; }
    void handleMessage(cMessage *msg) override;
    void finish() override;
};

} // namespace simu5g

#endif
