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

#include "simu5g/ntn/stack/mac/NtnNrMacUe.h"

#include <inet/common/ModuleAccess.h>

#include "simu5g/ntn/common/NtnTimers.h"
#include "simu5g/ntn/stack/mac/NtnNrMacGnb.h"
#include "simu5g/ntn/stack/mac/buffer/harq/NtnHarqBufferRx.h"
#include "simu5g/ntn/stack/mac/buffer/harq/NtnHarqBufferTx.h"
#include "simu5g/stack/mac/packet/LteRac_m.h"
#include "simu5g/stack/rrc/BearerManagement.h"

namespace simu5g {

using namespace omnetpp;

Define_Module(NtnNrMacUe);

simsignal_t NtnNrMacUe::ntnGrantHoldTimeSignal_ = registerSignal("ntnGrantHoldTime");
simsignal_t NtnNrMacUe::ntnHeldGrantsSignal_ = registerSignal("ntnHeldGrants");
simsignal_t NtnNrMacUe::ntnGrantDroppedSignal_ = registerSignal("ntnGrantDropped");
simsignal_t NtnNrMacUe::ntnHarqTxOccupancySignal_ = registerSignal("ntnHarqTxOccupancy");
simsignal_t NtnNrMacUe::ntnHarqTxStallSignal_ = registerSignal("ntnHarqTxStall");
simsignal_t NtnNrMacUe::ntnRacPreambleSignal_ = registerSignal("ntnRacPreamble");
simsignal_t NtnNrMacUe::ntnRacProblemSignal_ = registerSignal("ntnRacProblem");

void NtnNrMacUe::initialize(int stage)
{
    NrMacUe::initialize(stage);
    if (stage == inet::INITSTAGE_LOCAL) {
        ntnBinder_.reference(this, "ntnBinderModule", true);
        WATCH(timersRoundTripDelay_);
    }
}

void NtnNrMacUe::handleSelfMessage()
{
    // Not done at initialization, as the round-trip delay needs the positions of the nodes
    updateTimers();
    activateGrants();
    NrMacUe::handleSelfMessage();
    emitHarqOccupancy();
}

NtnNrMacGnb *NtnNrMacUe::findSatelliteCellMac() const
{
    if (cellId_ == NODEID_NONE || ntnBinder_->getGnbAssociation(cellId_) == nullptr)
        return nullptr;
    return check_and_cast<NtnNrMacGnb *>(binder_->getMacByNodeId(cellId_));
}

LteHarqBufferTx *NtnNrMacUe::createTxHarqBuffer(MacNodeId destId, Direction dir)
{
    NtnNrMacGnb *gnbMac = findSatelliteCellMac();
    if (gnbMac == nullptr)
        return NrMacUe::createTxHarqBuffer(destId, dir);
    return new NtnHarqBufferTx(binder_, this, gnbMac, gnbMac->getHarqFeedback(UL));
}

LteHarqBufferRx *NtnNrMacUe::createRxHarqBuffer(MacNodeId src, const UserControlInfo *userInfo)
{
    NtnNrMacGnb *gnbMac = findSatelliteCellMac();
    if (gnbMac == nullptr)
        return NrMacUe::createRxHarqBuffer(src, userInfo);
    return new NtnHarqBufferRx(this, binder_, src, gnbMac->getHarqFeedback(DL));
}

void NtnNrMacUe::macPduMake(MacCid cid)
{
    // The losses are recovered by RLC AM, but not by the other modes, nor if the PDU has only a BSR or
    // is Msg3. This plays the role of allowedHARQ-mode of TS 38.331
    feedbackPreferred_ = emptyScheduleList_ || contentionResolutionDeadline_ > SIMTIME_ZERO;
    for (const auto& [carrierFrequency, connections] : scheduleList_)
        for (const auto& [connection, numSdus] : *connections)
            if (getLogicalChannelConfig(connection.first).rlcMode != AM)
                feedbackPreferred_ = true;

    NrMacUe::macPduMake(cid);
}

UnitList NtnNrMacUe::reserveTxHarqUnits(LteHarqBufferTx *txBuf, Direction dir)
{
    if (auto buffer = dynamic_cast<NtnHarqBufferTx *>(txBuf))
        buffer->setFeedbackPreferred(feedbackPreferred_);
    return NrMacUe::reserveTxHarqUnits(txBuf, dir);
}

bool NtnNrMacUe::isUlGrantBlockedByHarq(GHz carrierFrequency)
{
    bool blocked = NrMacUe::isUlGrantBlockedByHarq(carrierFrequency);
    if (blocked)
        emit(ntnHarqTxStallSignal_, 1UL);
    return blocked;
}

void NtnNrMacUe::emitHarqOccupancy()
{
    unsigned long numBusy = 0;
    for (const auto& [carrierFrequency, buffers] : harqTxBuffers_)
        for (const auto& [destId, buffer] : buffers)
            for (unsigned int i = 0; i < buffer->getNumProcesses(); i++)
                if (!buffer->getProcess(i)->isEmpty())
                    numBusy++;
    emit(ntnHarqTxOccupancySignal_, numBusy);
}

void NtnNrMacUe::updateTimers()
{
    simtime_t roundTripDelay = ntnBinder_->getCellRoundTripDelay(cellId_);
    if (roundTripDelay == timersRoundTripDelay_)
        return;
    timersRoundTripDelay_ = roundTripDelay;

    if (roundTripDelay == SIMTIME_ZERO) {
        raRespWinStart_ = par("raResponseWindow");
        bsrRtxTimerStart_ = par("retxBsrTimer");
        minRacBackoff_ = par("racBackoffMin");
        maxRacBackoff_ = par("racBackoffMax");
        return;
    }

    simtime_t responseWindowOffset = par("ntnRaResponseWindowOffset");
    if (responseWindowOffset < SIMTIME_ZERO)
        responseWindowOffset = roundTripDelay;

    simtime_t retxBsrTimer = par("ntnRetxBsrTimer");
    if (retxBsrTimer < SIMTIME_ZERO)
        retxBsrTimer = roundUpToAllowedValue(NtnTimer::RETX_BSR, roundTripDelay);

    simtime_t racBackoffMax = par("ntnRacBackoffMax");
    if (racBackoffMax < SIMTIME_ZERO)
        racBackoffMax = roundDownToAllowedValue(NtnTimer::RAC_BACKOFF, 2 * roundTripDelay);

    raRespWinStart_ = durationToSlots(responseWindowOffset + par("ntnRaResponseWindow"), ttiPeriod_);
    bsrRtxTimerStart_ = durationToSlots(retxBsrTimer, ttiPeriod_);
    minRacBackoff_ = durationToSlots(par("ntnRacBackoffMin"), ttiPeriod_);
    maxRacBackoff_ = durationToSlots(racBackoffMax, ttiPeriod_);

    EV << "NtnNrMacUe::updateTimers - round trip of cell " << cellId_ << " " << roundTripDelay << ", slots of the response window "
       << raRespWinStart_ << ", of the BSR retransmission timer " << bsrRtxTimerStart_ << ", of the backoff "
       << minRacBackoff_ << " to " << maxRacBackoff_ << endl;
}

void NtnNrMacUe::macHandleGrant(cPacket *pktAux)
{
    auto info = check_and_cast<inet::Packet *>(pktAux)->getTag<UserControlInfo>();
    GHz carrierFrequency = info->getCarrierFrequency();
    simtime_t activationTime = info->getGrantActivationTime();

    NrMacUe::macHandleGrant(pktAux);
    updateContentionResolution(std::max(activationTime, NOW));

    if (activationTime == SIMTIME_ZERO)
        return; // valid at once

    if (activationTime < NOW)
        throw cRuntimeError("Received an uplink grant for a transmission at %s, %g ms ago. Either the satellite is below the lowest elevation "
                "that the cell accepts (ntnMinElevation of the gNodeB), or the wired link of the gateway has a delay that "
                "ntnGrantProcessingDelay of the MAC of the gNodeB does not cover",
                activationTime.str().c_str(), (NOW - activationTime).dbl() * 1000);

    auto& grant = schedulingGrant_[carrierFrequency];
    if (heldGrants_[carrierFrequency].insert({ activationTime, grant }).second)
        emit(ntnGrantHoldTimeSignal_, activationTime - NOW);
    else {
        // The propagation delay has just grown by one slot, so the transmissions for two slots of
        // the gNodeB would have to leave in the same one. The earlier grant has the precedence
        EV << "NtnNrMacUe::macHandleGrant - dropped a second grant for " << activationTime << endl;
        emit(ntnGrantDroppedSignal_, 1UL);
    }
    grant = nullptr;
}

void NtnNrMacUe::activateGrants()
{
    unsigned long numHeld = 0;
    for (auto& [carrierFrequency, grants] : heldGrants_) {
        // the base class would drop the grant of a carrier in a slot that is not of that carrier
        if (isCarrierActive(carrierFrequency) && !grants.empty() && grants.begin()->first <= NOW) {
            schedulingGrant_[carrierFrequency] = grants.begin()->second;
            grants.erase(grants.begin());
            if (!grants.empty() && grants.begin()->first <= NOW)
                throw cRuntimeError("Two uplink grants, the second for %s, are valid in the same slot", grants.begin()->first.str().c_str());
        }
        numHeld += grants.size();
    }
    emit(ntnHeldGrantsSignal_, numHeld);
}

void NtnNrMacUe::macHandleRac(cPacket *pktAux)
{
    if (!isInSatelliteCell()) {
        NrMacUe::macHandleRac(pktAux);
        return;
    }

    bool success = check_and_cast<inet::Packet *>(pktAux)->peekAtFront<LteRac>()->getSuccess();

    // The base class starts counting again after any response. Here the random access ends with the
    // contention resolution, or with a radio link failure
    unsigned int failedPreambles = currentRacTry_;
    NrMacUe::macHandleRac(pktAux);
    currentRacTry_ = failedPreambles;

    raRespTimer_ = 0; // the response window ends with the response (TS 38.321, 5.1.4)

    if (success) {
        msg3Time_ = SIMTIME_ZERO;
        contentionResolutionDeadline_ = computeContentionResolutionDeadline(NOW); // in case there is no grant
    }
    else
        handleFailedPreamble();
}

simtime_t NtnNrMacUe::computeContentionResolutionDeadline(simtime_t startTime) const
{
    // the timer starts one round trip after Msg3 (TS 38.321, 5.1.5)
    return startTime + timersRoundTripDelay_ + par("ntnRaContentionResolutionTimer");
}

void NtnNrMacUe::updateContentionResolution(simtime_t grantActivationTime)
{
    if (contentionResolutionDeadline_ == SIMTIME_ZERO)
        return;

    // The first grant after the response is that of Msg3. Then, one that comes with a NACK is for its retransmission
    if (msg3Time_ == SIMTIME_ZERO || (NOW > msg3Time_ && isMsg3Nacked())) {
        msg3Time_ = grantActivationTime;
        contentionResolutionDeadline_ = computeContentionResolutionDeadline(msg3Time_);
    }
    else if (NOW > msg3Time_) {
        // Msg3 has the identity of the UE in the cell, so any grant for new data ends the random access (TS 38.321, 5.1.5)
        contentionResolutionDeadline_ = SIMTIME_ZERO;
        currentRacTry_ = 0;
    }
}

bool NtnNrMacUe::isMsg3Nacked() const
{
    for (const auto& [carrierFrequency, buffers] : harqTxBuffers_)
        for (const auto& [destId, buffer] : buffers)
            for (unsigned int i = 0; i < buffer->getNumProcesses(); i++) {
                LteHarqProcessTx *process = buffer->getProcess(i);
                if (process->hasReadyUnits() && process->getOldestUnitTxTime() >= msg3Time_)
                    return true;
            }
    return false;
}

void NtnNrMacUe::checkRAC()
{
    if (!isInSatelliteCell()) {
        NrMacUe::checkRAC();
        return;
    }

    if (racBackoffTimer_ > 0 || raRespTimer_ > 0) {
        // the base class only decrements one of them
        bool waitingForResponse = racBackoffTimer_ == 0;
        NrMacUe::checkRAC();
        if (waitingForResponse && raRespTimer_ == 0) {
            EV_INFO << "NtnNrMacUe::checkRAC - no random access response" << endl;
            handleFailedPreamble();
        }
        return;
    }

    // The UE has uplink resources since it receives a grant, even if that is not valid yet (TS 38.321, 5.4.5, note 2)
    for (const auto& [carrierFrequency, grants] : heldGrants_)
        if (!grants.empty())
            return;

    if (contentionResolutionDeadline_ > SIMTIME_ZERO) {
        if (NOW < contentionResolutionDeadline_)
            return;
        EV_INFO << "NtnNrMacUe::checkRAC - the contention has not been resolved" << endl;
        contentionResolutionDeadline_ = SIMTIME_ZERO;
        handleFailedPreamble();
    }
    else if (!hasBacklog())
        currentRacTry_ = 0; // the resources are not needed any more

    NrMacUe::checkRAC();
    if (raRespTimer_ > 0)
        emit(ntnRacPreambleSignal_, 1UL);
}

void NtnNrMacUe::handleFailedPreamble()
{
    // the data may have left with another grant in the meantime
    if (!hasBacklog() || ++currentRacTry_ < maxRacTryouts_)
        return;

    // TS 38.321, 5.1.4 and TS 38.331, 5.3.10.3. The failure is handled later at this same time, and resets this module
    EV_INFO << "NtnNrMacUe::handleFailedPreamble - radio link failure after " << currentRacTry_ << " preambles" << endl;
    emit(ntnRacProblemSignal_, 1UL);
    inet::getModuleFromPar<BearerManagement>(par("bearerManagementModule"), this)->scheduleRadioLinkFailure(cellId_, true);
}

void NtnNrMacUe::resetRandomAccess()
{
    contentionResolutionDeadline_ = SIMTIME_ZERO;
    currentRacTry_ = 0;
    racBackoffTimer_ = 0;
    raRespTimer_ = 0;
}

void NtnNrMacUe::deleteQueues(MacNodeId nodeId)
{
    NrMacUe::deleteQueues(nodeId);
    heldGrants_.clear();
    if (isInSatelliteCell())
        resetRandomAccess();
}

void NtnNrMacUe::doHandover(MacNodeId targetEnb)
{
    NrMacUe::doHandover(targetEnb);
    heldGrants_.clear();
    if (isInSatelliteCell())
        resetRandomAccess();
}

} // namespace simu5g
