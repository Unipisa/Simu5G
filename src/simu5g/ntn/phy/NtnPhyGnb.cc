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

#include "simu5g/ntn/phy/NtnPhyGnb.h"

#include "simu5g/common/LteControlInfoTags_m.h"
#include "simu5g/ntn/phy/INtnRadioEndpoint.h"
#include "simu5g/ntn/phy/packet/NtnAirFrame_m.h"

namespace simu5g {

using namespace omnetpp;

Define_Module(NtnPhyGnb);

void NtnPhyGnb::initialize(int stage)
{
    PhyEnb::initialize(stage);
    if (stage == inet::INITSTAGE_LOCAL) {
        ntnInGate_ = gate("ntnIn");
        ntnOutGate_ = gate("ntnOut");
        csiRsTimer_.initialize(this, "csiRsTimer");
    }
    else if (stage == INITSTAGE_SIMU5G_PHYSICAL_LAYER)
        csiRsTimer_.start(par("csiRsPeriod").intValue() * TTI);
}

void NtnPhyGnb::handleMessage(cMessage *msg)
{
    if (msg->getArrivalGate() == ntnInGate_)
        handleNtnAirFrame(check_and_cast<NtnAirFrame *>(msg));
    else
        PhyEnb::handleMessage(msg);
}

void NtnPhyGnb::sendUnicast(AirFrame *frame, simtime_t duration)
{
    send(NtnAirFrame::convert(frame, duration), ntnOutGate_);
}

void NtnPhyGnb::sendBroadcast(AirFrame *frame, simtime_t duration)
{
    // also the UEs of the other cells, which may hand over to this one. The others have no antenna for the satellite
    std::vector<MacNodeId> ues;
    for (const UeInfo *ue : binder_->getUeList())
        if (isNrUe(ue->id) == isNr_ && dynamic_cast<INtnRadioEndpoint *>(binder_->getPhyByNodeId(ue->id)) != nullptr)
            ues.push_back(ue->id);
    sendToUes(frame, duration, ues);
}

void NtnPhyGnb::sendToAttachedUes(AirFrame *frame, simtime_t duration)
{
    std::vector<MacNodeId> ues;
    for (MacNodeId ueId : binder_->getDeployedUes(nodeId_))
        if (isNrUe(ueId) == isNr_)
            ues.push_back(ueId);
    sendToUes(frame, duration, ues);
}

void NtnPhyGnb::sendToUes(AirFrame *frame, simtime_t duration, const std::vector<MacNodeId>& ues)
{
    if (ues.empty()) {
        delete frame;
        return;
    }
    NtnAirFrame *ntnFrame = NtnAirFrame::convert(frame, duration);
    ntnFrame->setAttachedUesVector(ues);
    send(ntnFrame, ntnOutGate_);
}

void NtnPhyGnb::handleAirFrame(cMessage *msg)
{
    const UserControlInfo& info = check_and_cast<AirFrame *>(msg)->getAdditionalInfo();
    if (info.getFrameType() != BEACONPKT)
        throw cRuntimeError("Received %s frame directly from node %hu: the UEs of a cell served through a satellite must be of type NtnNrUe",
                phyFrameTypeToA((LtePhyFrameType)info.getFrameType()).c_str(), num(info.getSourceId()));
    delete msg;
}

void NtnPhyGnb::handleNtnAirFrame(NtnAirFrame *frame)
{
    auto *lteInfo = new UserControlInfo(frame->getAdditionalInfo());
    MacNodeId ueId = lteInfo->getSourceId();

    // By this time the MAC tells the frames of a link that has been released since. The path is long:
    // a frame sent before the release starts to arrive well after it
    lteInfo->setReceptionStartTime(frame->getOriginalTransmissionTime());

    if (lteInfo->getDestId() != nodeId_ || !binder_->nodeExists(ueId) || binder_->getServingNodeOrSelf(ueId) != nodeId_) {
        EV << "NtnPhyGnb::handleNtnAirFrame - " << frame->getName() << " of node " << ueId << " for node " << lteInfo->getDestId()
           << " is not of a UE of this cell: deleted" << endl;
        delete lteInfo;
        delete frame;
        return;
    }

    if (handleControlPkt(lteInfo, frame))
        return;

    // the gateway, which has the radio, has decided the reception
    if (!frame->hasGatewayReceptionResult())
        throw cRuntimeError("The NTN gateway has not evaluated the reception of frame %s of node %hu", frame->getName(), num(ueId));
    bool result = frame->getGatewayReceptionResult();

    auto *pkt = check_and_cast<inet::Packet *>(frame->decapsulate());
    delete frame;
    *(pkt->addTagIfAbsent<UserControlInfo>()) = *lteInfo;
    delete lteInfo;
    sendDecodedPacketUp(pkt, result);
}

void NtnPhyGnb::handleSelfMessage(cMessage *msg)
{
    if (csiRsTimer_.handleMessage(msg))
        sendCsiRs();
    else
        PhyEnb::handleSelfMessage(msg);
}

void NtnPhyGnb::sendCsiRs()
{
    for (const auto& [carrierFrequency, channelModel] : channelModel_) {
        auto *info = new UserControlInfo();
        info->setSourceId(nodeId_);
        info->setFrameType(CSIRSPKT);
        info->setDirection(DL);
        info->setTxPower(txPower_);
        info->setCarrierFrequency(carrierFrequency);
        info->setIsNr(isNr_);
        auto *frame = new AirFrame("csiRs");
        frame->setControlInfo(info);
        frame->setSchedulingPriority(airFramePriority_);
        sendToAttachedUes(frame, TTI);
    }
}

bool NtnPhyGnb::handleControlPkt(UserControlInfo *lteinfo, AirFrame *frame)
{
    if (lteinfo->getFrameType() != SRSPKT)
        return PhyEnb::handleControlPkt(lteinfo, frame);
    handleSrs(lteinfo, check_and_cast<NtnAirFrame *>(frame));
    return true;
}

void NtnPhyGnb::handleSrs(UserControlInfo *lteinfo, NtnAirFrame *frame)
{
    // the gateway has measured it
    if (!frame->hasEndToEndSinr())
        throw cRuntimeError("The NTN gateway has not measured the SRS of node %hu", num(lteinfo->getSourceId()));
    std::vector<double> sinr = frame->getEndToEndSinrVector();
    delete frame;

    MacNodeId ueId = lteinfo->getSourceId();
    IRadioEndpoint *ue = radioMedium_->getRadio(ueId);
    ReferenceSignalMeasurement::emitMeasuredSinr(ue, UL, lteinfo->getCarrierFrequency(), sinr);
    cellInfo_->setUePosition(ueId, ue->getCoord());    // for the location services

    inet::Packet *report = ReferenceSignalMeasurement::createCqiReport(binder_, par("targetBler"), ueId, UL, sinr);
    lteinfo->setFrameType(FEEDBACKPKT);
    *(report->addTagIfAbsent<UserControlInfo>()) = *lteinfo;
    delete lteinfo;
    send(report, upperGateOut_);
}

void NtnPhyGnb::requestFeedback(UserControlInfo *lteinfo, AirFrame *frame, inet::Packet *pkt)
{
    throw cRuntimeError("Node %hu asks the gNodeB to compute its CQI, but the gNodeB has no radio on the satellite path", num(lteinfo->getSourceId()));
}

} // namespace simu5g
