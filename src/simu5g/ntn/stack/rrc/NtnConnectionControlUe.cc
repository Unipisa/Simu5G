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

#include "simu5g/ntn/stack/rrc/NtnConnectionControlUe.h"

#include <algorithm>

#include "simu5g/stack/phy/PhyUe.h"

namespace simu5g {

Define_Module(NtnConnectionControlUe);

NtnConnectionControlUe::~NtnConnectionControlUe()
{
    cancelAndDelete(beaconCollectionTimer_);
}

void NtnConnectionControlUe::initialize(int stage)
{
    ConnectionControlUe::initialize(stage);
    if (stage == inet::INITSTAGE_LOCAL) {
        ntnBinder_.reference(this, "ntnBinderModule", true);
        beaconCollectionTime_ = par("beaconCollectionTime");
        beaconCollectionTimer_ = new cMessage("beaconCollectionTimer");
        WATCH(beaconCollectionTime_);
        WATCH_MAP(collectedCells_);
    }
}

void NtnConnectionControlUe::handleMessage(cMessage *msg)
{
    if (msg == beaconCollectionTimer_)
        chooseCell();
    else
        ConnectionControlUe::handleMessage(msg);
}

void NtnConnectionControlUe::beaconReceived(AirFrame *frame, UserControlInfo *lteInfo)
{
    MacNodeId cellId = lteInfo->getSourceId();
    bool terrestrialOnly = !isSatelliteCell(servingNodeId_) && !isSatelliteCell(cellId) && !beaconCollectionTimer_->isScheduled();
    if (!enableHandover_ || terrestrialOnly) {
        ConnectionControlUe::beaconReceived(frame, lteInfo);
        return;
    }

    Enter_Method("beaconReceived");
    take(frame);
    lteInfo->setDestId(nodeId_);
    frame->setControlInfo(lteInfo);

    bool handoverInProgress = handoverStarter_->isScheduled() || handoverTrigger_ != nullptr;
    if (handoverInProgress || !isAttachableInDc(cellId) || !isReachableOverX2(cellId)) {
        EV << "NtnConnectionControlUe::beaconReceived - beacon of cell " << cellId << " ignored: "
           << (handoverInProgress ? "handover in progress" : "not a handover candidate") << endl;
        delete frame;
        return;
    }

    double sinr = phy_->computeReceivedBeaconPacketRssi(frame, lteInfo);
    delete frame;
    EV << "NtnConnectionControlUe::beaconReceived - UE " << nodeId_ << " receives cell " << cellId << " with a SINR of " << sinr << " dB" << endl;

    if (cellId == servingNodeId_)
        servingCellMeasured(sinr);
    else
        otherCellMeasured(cellId, sinr);
}

void NtnConnectionControlUe::servingCellMeasured(double sinr)
{
    if (sinr >= minRssi_) {
        servingNodeRssi_ = candidateServingNodeRssi_ = sinr;
        applyHysteresisThreshold();
    }
    else {
        // lost: any other cell will do, and without one the UE detaches
        servingNodeRssi_ = candidateServingNodeRssi_ = -999.0;
        clearHysteresisThreshold();
        startBeaconCollection();
    }
}

void NtnConnectionControlUe::otherCellMeasured(MacNodeId cellId, double sinr)
{
    if (sinr < minRssi_) {
        collectedCells_.erase(cellId);
        return;
    }
    if (isBetterThanServingCell(sinr))
        startBeaconCollection();
    if (beaconCollectionTimer_->isScheduled())
        collectedCells_[cellId] = sinr;
}

void NtnConnectionControlUe::startBeaconCollection()
{
    if (!beaconCollectionTimer_->isScheduled()) {
        collectedCells_.clear();
        scheduleAfter(beaconCollectionTime_, beaconCollectionTimer_);
    }
}

void NtnConnectionControlUe::chooseCell()
{
    auto best = std::max_element(collectedCells_.begin(), collectedCells_.end(),
            [] (const auto& a, const auto& b) { return a.second < b.second; });
    bool betterCell = best != collectedCells_.end() && isBetterThanServingCell(best->second);
    bool servingCellLost = servingNodeId_ != NODEID_NONE && servingNodeRssi_ < minRssi_;

    if (betterCell) {
        candidateServingNodeId_ = best->first;
        candidateServingNodeRssi_ = best->second;
        applyHysteresisThreshold();
    }
    else if (servingCellLost)
        candidateServingNodeId_ = NODEID_NONE;
    else {
        EV << "NtnConnectionControlUe::chooseCell - UE " << nodeId_ << " stays in cell " << servingNodeId_ << endl;
        return;
    }

    EV << "NtnConnectionControlUe::chooseCell - UE " << nodeId_ << " leaves cell " << servingNodeId_ << " for cell " << candidateServingNodeId_
       << ", the best of " << collectedCells_.size() << endl;
    triggeredHandover_ = std::make_pair(servingNodeId_, candidateServingNodeId_);
    triggerHandover();
}

void NtnConnectionControlUe::startHandover()
{
    // only for this handover: the other leg's coordination uses the configured value
    double configuredAttachmentTime = handoverAttachmentTime_;
    handoverAttachmentTime_ += ntnBinder_->getRoundTripDelay(candidateServingNodeId_, nodeId_).dbl(); // zero if terrestrial
    ConnectionControlUe::startHandover();
    handoverAttachmentTime_ = configuredAttachmentTime;
}

void NtnConnectionControlUe::forceHandover()
{
    cancelEvent(beaconCollectionTimer_);
    ConnectionControlUe::forceHandover();
}

} // namespace simu5g
