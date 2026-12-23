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

#include "simu5g/stack/phy/PhyUe.h"

namespace simu5g {

Define_Module(NtnConnectionControlUe);

NtnConnectionControlUe::~NtnConnectionControlUe()
{
    cancelAndDelete(beaconCollectionTimer_);
    cancelAndDelete(servingCellTimer_);
}

void NtnConnectionControlUe::initialize(int stage)
{
    ConnectionControlUe::initialize(stage);
    if (stage == inet::INITSTAGE_LOCAL) {
        ntnBinder_.reference(this, "ntnBinderModule", true);
        beaconCollectionTime_ = par("beaconCollectionTime");
        beaconCollectionTimer_ = new cMessage("beaconCollectionTimer");
        servingCellTimeout_ = par("servingCellTimeout");
        servingCellTimer_ = new cMessage("servingCellTimer");
        WATCH(beaconCollectionTime_);
        WATCH(servingCellTimeout_);
    }
    else if (stage == inet::INITSTAGE_LAST)
        restartServingCellTimer();
}

void NtnConnectionControlUe::handleMessage(cMessage *msg)
{
    if (msg == beaconCollectionTimer_)
        chooseCell(simTime() - beaconCollectionTime_);
    else if (msg == servingCellTimer_)
        servingCellSilent();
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

    bool handoverInProgress = isHandoverInProgress();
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
    restartServingCellTimer();
    if (sinr >= minRssi_) {
        servingNodeRssi_ = candidateServingNodeRssi_ = sinr;
        applyHysteresisThreshold();
    }
    else {
        servingCellLost();
        startBeaconCollection();
    }
}

void NtnConnectionControlUe::restartServingCellTimer()
{
    cancelEvent(servingCellTimer_);
    if (enableHandover_ && isSatelliteCell(servingNodeId_))
        scheduleAfter(servingCellTimeout_, servingCellTimer_);
}

void NtnConnectionControlUe::servingCellSilent()
{
    if (isHandoverInProgress()) {
        // it leaves the cell anyway; if the handover is canceled, the timer is still needed
        restartServingCellTimer();
        return;
    }
    EV << "NtnConnectionControlUe::servingCellSilent - UE " << nodeId_ << " has received no beacon of its serving cell " << servingNodeId_
       << " for " << servingCellTimeout_ << " s" << endl;
    servingCellLost();
    // no reason to wait for more beacons: the last of each cell is recent enough
    cancelEvent(beaconCollectionTimer_);
    chooseCell(simTime() - servingCellTimeout_);
}

void NtnConnectionControlUe::servingCellLost()
{
    // any other cell will do, and without one the UE detaches
    servingNodeRssi_ = candidateServingNodeRssi_ = -999.0;
    clearHysteresisThreshold();
}

void NtnConnectionControlUe::otherCellMeasured(MacNodeId cellId, double sinr)
{
    if (sinr < minRssi_) {
        measuredCells_.erase(cellId);
        return;
    }
    measuredCells_[cellId] = { sinr, simTime() };
    if (isBetterThanServingCell(sinr))
        startBeaconCollection();
}

void NtnConnectionControlUe::startBeaconCollection()
{
    if (!beaconCollectionTimer_->isScheduled())
        scheduleAfter(beaconCollectionTime_, beaconCollectionTimer_);
}

void NtnConnectionControlUe::chooseCell(simtime_t since)
{
    bool leavesLostCell = servingNodeId_ != NODEID_NONE && servingNodeRssi_ < minRssi_;
    if (leavesLostCell)
        since = simTime() - servingCellTimeout_; // better an old measurement than none

    auto best = measuredCells_.end();
    for (auto it = measuredCells_.begin(); it != measuredCells_.end(); ++it)
        if (it->second.time >= since && (best == measuredCells_.end() || it->second.sinr > best->second.sinr))
            best = it;
    bool betterCell = best != measuredCells_.end() && isBetterThanServingCell(best->second.sinr);

    if (betterCell) {
        candidateServingNodeId_ = best->first;
        candidateServingNodeRssi_ = best->second.sinr;
        applyHysteresisThreshold();
    }
    else if (leavesLostCell)
        candidateServingNodeId_ = NODEID_NONE;
    else {
        EV << "NtnConnectionControlUe::chooseCell - UE " << nodeId_ << " stays in cell " << servingNodeId_ << endl;
        return;
    }

    EV << "NtnConnectionControlUe::chooseCell - UE " << nodeId_ << " leaves cell " << servingNodeId_ << " for cell " << candidateServingNodeId_ << endl;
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

void NtnConnectionControlUe::doHandover()
{
    ConnectionControlUe::doHandover();
    // which cells the UE may go to depends on the serving one
    measuredCells_.clear();
    restartServingCellTimer();
}

void NtnConnectionControlUe::forceHandover()
{
    cancelEvent(beaconCollectionTimer_);
    ConnectionControlUe::forceHandover();
}

} // namespace simu5g
