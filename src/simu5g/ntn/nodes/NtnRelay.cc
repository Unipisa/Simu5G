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

#include "simu5g/ntn/nodes/NtnRelay.h"

#include <inet/common/ModuleAccess.h>

#include "simu5g/common/InitStages.h"

namespace simu5g {

using namespace omnetpp;

Define_Module(NtnRelay);

void NtnRelay::initialize(int stage)
{
    if (stage == inet::INITSTAGE_LOCAL) {
        ntnBinder_.reference(this, "ntnBinderModule", true);
        relayDelay_ = par("relayDelay");
        nodeId_ = MacNodeId(par("macNodeId").intValue());
    }
    else if (stage == INITSTAGE_SIMU5G_REGISTRATIONS) {
        cModule *node = inet::getContainingNode(this);
        if (getNodeTypeById(nodeId_) == SATELLITE_NODE)
            ntnBinder_->registerSatellite(nodeId_, node);
        else
            ntnBinder_->registerNtnGateway(nodeId_, node);
        node->getDisplayString().setTagArg("t", 0, opp_stringf("nodeId=%hu", num(nodeId_)).c_str());
    }
}

void NtnRelay::handleMessage(cMessage *msg)
{
    sendDelayed(msg, relayDelay_, msg->arrivedOn("leftNicIn") ? "rightNicOut" : "leftNicOut");
}

void NtnRelay::finish()
{
    // only if the node leaves during the simulation
    if (getSimulation()->getSimulationStage() == CTX_FINISH)
        return;
    if (getNodeTypeById(nodeId_) == SATELLITE_NODE)
        ntnBinder_->unregisterSatellite(nodeId_);
    else
        ntnBinder_->unregisterNtnGateway(nodeId_);
}

} // namespace simu5g
