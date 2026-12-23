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

#include "simu5g/ntn/phy/NtnPhyUe.h"

#include <numeric>

#include "simu5g/common/RxTrace.h"
#include "simu5g/ntn/mobility/georeference/GeographicReferenceSystem.h"
#include "simu5g/ntn/phy/NtnPhyGnb.h"
#include "simu5g/ntn/phy/channelmodel/NtnStochasticChannelModel.h"
#include "simu5g/ntn/phy/medium/NtnRadioMedium.h"
#include "simu5g/ntn/phy/packet/NtnAirFrame_m.h"
#include "simu5g/stack/phy/radio/RadioTransmissionRequest.h"

namespace simu5g {

using namespace omnetpp;

Define_Module(NtnPhyUe);

simsignal_t NtnPhyUe::ntnFrameOutOfCoverageSignal_ = registerSignal("ntnFrameOutOfCoverage");

void NtnPhyUe::initialize(int stage)
{
    PhyUe::initialize(stage);
    if (stage == inet::INITSTAGE_LOCAL) {
        ntnBinder_.reference(this, "ntnBinderModule", true);
        ntnAntennaModel_.reference(this, "ntnAntennaModelModule", true);
        ntnRadioMedium_ = check_and_cast<NtnRadioMedium *>(radioMedium_.get());
        propagationDelay_.initialize(this, GeographicReferenceSystemAccess().get());
        srsTimer_.initialize(this, "srsTimer");
    }
}

NtnPhyGnb *NtnPhyUe::findNtnCellPhy(MacNodeId cellId) const
{
    return cellId == NODEID_NONE ? nullptr : dynamic_cast<NtnPhyGnb *>(binder_->getPhyByNodeId(cellId));
}

void NtnPhyUe::sendUnicast(AirFrame *frame, simtime_t duration)
{
    MacNodeId cellId = check_and_cast<UserControlInfo *>(frame->getControlInfo())->getDestId();
    if (findNtnCellPhy(cellId) == nullptr) {
        PhyUe::sendUnicast(frame, duration);
        return;
    }

    const GnbNtnAssociation *association = ntnBinder_->getGnbAssociation(cellId);
    if (association == nullptr) {
        EV << "NtnPhyUe::sendUnicast - cell " << cellId << " has no satellite: " << frame->getName() << " deleted" << endl;
        delete frame;
        return;
    }

    IRadioEndpoint *satellite = ntnRadioMedium_->findRadioOnLink(association->satelliteId, false);
    simtime_t propagationDelay = propagationDelay_.computeHopDelay(getCoord(), satellite->getCoord(), nodeId_, association->satelliteId);
    if (!ntnBinder_->isHopInCoverage(cellId, propagationDelay)) {
        EV << "NtnPhyUe::sendUnicast - satellite " << association->satelliteId << " is too low: " << frame->getName() << " lost" << endl;
        emit(ntnFrameOutOfCoverageSignal_, 1UL);
        delete frame;
        return;
    }

    NtnAirFrame *ntnFrame = NtnAirFrame::convert(frame, duration);
    ntnFrame->setRadioTransmitterId(nodeId_);
    auto *request = new RadioTransmissionRequest();
    request->sender = this;
    request->cellId = cellId;
    request->targets.push_back(ntnBinder_->getRelayNode(association->satelliteId)->gate("serviceLinkRadioIn"));
    request->duration = duration;
    request->propagationDelay = propagationDelay;
    ntnFrame->setControlInfo(request);
    send(ntnFrame, radioOutGate_);
}

bool NtnPhyUe::isEarlyNeighbourBeacon(const UserControlInfo& info) const
{
    return !servingCellMeasured_ && info.getFrameType() == BEACONPKT && info.getSourceId() != servingNodeId_
           && findNtnCellPhy(servingNodeId_) != nullptr;
}

void NtnPhyUe::handleAirFrame(cMessage *msg)
{
    const UserControlInfo& info = check_and_cast<AirFrame *>(msg)->getAdditionalInfo();
    if (isEarlyNeighbourBeacon(info)) {
        // The beacons of a satellite cell take long to arrive. The RRC would compare this one with nothing, and hand over
        EV << "NtnPhyUe::handleAirFrame - beacon of cell " << info.getSourceId() << " deleted: serving cell " << servingNodeId_
           << " has not been measured yet" << endl;
        delete msg;
        return;
    }

    auto *ntnFrame = dynamic_cast<NtnAirFrame *>(msg);
    if (ntnFrame == nullptr) {
        PhyUe::handleAirFrame(msg);
        return;
    }
    if (!ntnRadioMedium_->isReceptionPossible(ntnFrame, false)) {
        EV << "NtnPhyUe::handleAirFrame - the satellite or the gNodeB of " << msg->getName() << " has left the network: deleted" << endl;
        delete msg;
        return;
    }
    ntnFrameTransmissionTime_ = ntnFrame->getOriginalTransmissionTime();
    PhyUe::handleAirFrame(msg);
    ntnFrameTransmissionTime_ = -1;
}

void NtnPhyUe::frameAccepted(UserControlInfo *lteInfo)
{
    PhyUe::frameAccepted(lteInfo);

    // By this time the MAC tells the frames of a link that has been released since. The path is long:
    // a frame sent before the release starts to arrive well after it
    if (ntnFrameTransmissionTime_ >= SIMTIME_ZERO)
        lteInfo->setReceptionStartTime(ntnFrameTransmissionTime_);
}

bool NtnPhyUe::interceptIncomingFrame(AirFrame *frame, UserControlInfo *lteInfo)
{
    if (lteInfo->getFrameType() != CSIRSPKT)
        return PhyUe::interceptIncomingFrame(frame, lteInfo);
    handleCsiRs(frame, lteInfo);
    delete lteInfo;
    delete frame;
    return true;
}

void NtnPhyUe::handleCsiRs(AirFrame *frame, UserControlInfo *lteInfo)
{
    GHz carrierFrequency = lteInfo->getCarrierFrequency();
    std::vector<double> sinr = ntnRadioMedium_->getNtnChannelModel(carrierFrequency, false)->getReceptionSinr(this, frame, lteInfo);
    ReferenceSignalMeasurement::emitMeasuredSinr(this, DL, carrierFrequency, sinr);

    auto *report = new AirFrame("feedback_pkt");
    report->encapsulate(ReferenceSignalMeasurement::createCqiReport(binder_, par("targetBler"), nodeId_, DL, sinr));
    sendToServingCell(report, FEEDBACKPKT, carrierFrequency);
}

void NtnPhyUe::changeServingNode(MacNodeId servingNodeId)
{
    Enter_Method_Silent();
    PhyUe::changeServingNode(servingNodeId);

    // after the initialization, the new cell is one that the RRC has chosen by its beacons
    if (getSimulation()->getContextType() != CTX_INITIALIZE)
        servingCellMeasured_ = true;

    srsTimer_.stop();
    if (NtnPhyGnb *cellPhy = findNtnCellPhy(servingNodeId_))
        srsTimer_.start(cellPhy->getSrsPeriod());
}

void NtnPhyUe::handleSelfMessage(cMessage *msg)
{
    if (srsTimer_.handleMessage(msg))
        sendSrs();
    else
        PhyUe::handleSelfMessage(msg);
}

void NtnPhyUe::sendSrs()
{
    for (const auto& [carrierFrequency, channelModel] : channelModel_)
        sendToServingCell(new AirFrame("srs"), SRSPKT, carrierFrequency);
}

void NtnPhyUe::sendToServingCell(AirFrame *frame, LtePhyFrameType type, GHz carrierFrequency)
{
    auto *info = new UserControlInfo();
    info->setSourceId(nodeId_);
    info->setDestId(servingNodeId_);
    info->setFrameType(type);
    info->setDirection(UL);
    info->setTxPower(txPower_);
    info->setCarrierFrequency(carrierFrequency);
    frame->setControlInfo(info);
    frame->setSchedulingPriority(airFramePriority_);
    sendUnicast(frame, TTI);
}

ChannelModelBase *NtnPhyUe::getChannelModel(GHz carrierFreq)
{
    ChannelModelBase *channelModel = PhyUe::getChannelModel(carrierFreq);
    if (channelModel == nullptr || ntnFrameTransmissionTime_ < SIMTIME_ZERO)
        return channelModel;
    return ntnRadioMedium_->getNtnChannelModel(channelModel->getCarrierFrequency(), false);
}

double NtnPhyUe::computeReceivedBeaconPacketRssi(AirFrame *frame, UserControlInfo *lteInfo)
{
    if (lteInfo->getSourceId() == servingNodeId_)
        servingCellMeasured_ = true;

    if (dynamic_cast<NtnAirFrame *>(frame) == nullptr)
        return PhyUe::computeReceivedBeaconPacketRssi(frame, lteInfo);

    RxTrace::WhatIf whatIf(radioMedium_->getRxTrace(), "BEACON", lteInfo->getCarrierFrequency(), DL);
    if (whatIf.isActive())
        whatIf.setLink(RxTrace::nameOf(binder_, lteInfo->getSourceId()), RxTrace::nameOf(this), RxTrace::ratOf(nodeId_));
    // a SINR as for the terrestrial beacons, as the RRC compares the two and has thresholds on this scale
    std::vector<double> sinr = ntnRadioMedium_->getNtnChannelModel(lteInfo->getCarrierFrequency(), false)->getReceptionSinr(this, frame, lteInfo);
    whatIf.finish(sinr);
    return std::accumulate(sinr.begin(), sinr.end(), 0.0) / sinr.size();
}

void NtnPhyUe::sendFeedback(LteFeedbackDoubleVector fbDl, LteFeedbackDoubleVector fbUl, FeedbackRequest req)
{
    if (findNtnCellPhy(servingNodeId_) != nullptr) {
        // The UE reports what it measures on the CSI-RS. A request would have the gNodeB compute the CQI
        // from the channel of the moment it arrives, without the age a measurement has by then
        EV << "NtnPhyUe::sendFeedback - no feedback request to a cell served through a satellite" << endl;
        return;
    }
    PhyUe::sendFeedback(fbDl, fbUl, req);
}

} // namespace simu5g
