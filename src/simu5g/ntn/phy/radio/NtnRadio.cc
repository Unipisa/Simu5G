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

#include "simu5g/ntn/phy/radio/NtnRadio.h"

#include "simu5g/stack/phy/channelmodel/IRadioEndpoint.h"
#include "simu5g/stack/phy/packet/AirFrame_m.h"
#include "simu5g/stack/phy/radio/RadioTransmissionRequest.h"

namespace simu5g {

Define_Module(NtnRadio);

void NtnRadio::initialize(int stage)
{
    CellularRadio::initialize(stage);
    if (stage == inet::INITSTAGE_LOCAL)
        transparentRelay_ = par("transparentRelay");
}

void NtnRadio::handleMessage(cMessage *msg)
{
    if (transparentRelay_ && !msg->isSelfMessage() && msg->getArrivalGateId() == radioInGateId_) {
        // not held until the end of its transmission: the node retransmits it while it is being received
        auto frame = check_and_cast<AirFrame *>(msg);
        frame->setArrivalPosition(endpoint_->getCoord());
        frame->setReceptionStartTime(simTime());
        send(frame, upperLayerOutGateId_);
    }
    else
        CellularRadio::handleMessage(msg);
}

void NtnRadio::transmit(AirFrame *frame)
{
    auto request = check_and_cast<RadioTransmissionRequest *>(frame->removeControlInfo());
    if (request->broadcast || request->copyPerTarget || request->targets.size() != 1)
        throw cRuntimeError("NtnRadio::transmit(): frame %s is not for a single receiver", frame->getName());

    // no transmission on the medium, see the NED documentation
    frame->setStartPosition(request->sender->getCoord());
    sendDirect(frame, request->propagationDelay, request->duration, request->targets.front());
    delete request;
}

} // namespace simu5g
