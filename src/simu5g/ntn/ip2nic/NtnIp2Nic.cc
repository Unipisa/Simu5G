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

#include "simu5g/ntn/ip2nic/NtnIp2Nic.h"

#include <inet/common/ModuleAccess.h>

#include "simu5g/common/InitStages.h"

namespace simu5g {

using namespace omnetpp;

Define_Module(NtnIp2Nic);

void NtnIp2Nic::initialize(int stage)
{
    Ip2Nic::initialize(stage);

    if (stage == inet::INITSTAGE_LOCAL)
        ntnBinder_.reference(this, "ntnBinderModule", true);
    else if (stage == INITSTAGE_SIMU5G_NODE_RELATIONSHIPS) {
        if (isSatellitePathPresent())
            registerAssociation();
        // A satellite created at the start of the simulation is not in the network yet, and no
        // node has its position
        startTimer_ = new cMessage("startTimer");
        scheduleAt(simTime(), startTimer_);
    }
}

void NtnIp2Nic::handleMessage(cMessage *msg)
{
    if (msg == startTimer_) {
        if (ntnBinder_->getGnbAssociation(nodeId_) == nullptr)
            registerAssociation();
        reportSatellitePath();
    }
    else
        Ip2Nic::handleMessage(msg);
}

bool NtnIp2Nic::isSatellitePathPresent() const
{
    cModule *gnb = inet::getContainingNode(this);
    return ntnBinder_->getRelayNode(MacNodeId(gnb->par("ntnGatewayId").intValue())) != nullptr
           && ntnBinder_->getRelayNode(MacNodeId(gnb->par("satelliteId").intValue())) != nullptr;
}

void NtnIp2Nic::registerAssociation()
{
    // an error if one of the nodes is missing
    cModule *gnb = inet::getContainingNode(this);
    ntnBinder_->setGnbAssociation(nodeId_, MacNodeId(gnb->par("ntnGatewayId").intValue()), MacNodeId(gnb->par("satelliteId").intValue()),
            gnb->par("ntnMinElevation"), gnb->par("ntnMinSatelliteAltitude"));
}

void NtnIp2Nic::reportSatellitePath()
{
    // computed first, as the first computation logs a line of its own
    simtime_t cellRoundTripDelay = ntnBinder_->getCellRoundTripDelay(nodeId_);
    EV_INFO << "NtnIp2Nic::reportSatellitePath - " << *ntnBinder_->getGnbAssociation(nodeId_)
            << ", longest round-trip delay of the cell " << cellRoundTripDelay << endl;
    for (MacNodeId ueId : binder_->getDeployedUes(nodeId_))
        if (isNrUe(ueId))
            EV_INFO << "NtnIp2Nic::reportSatellitePath - round-trip delay of UE " << ueId << " " << ntnBinder_->getRoundTripDelay(nodeId_, ueId) << endl;
}

} // namespace simu5g
