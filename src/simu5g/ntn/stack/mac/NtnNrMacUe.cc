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

#include "simu5g/ntn/common/NtnTimers.h"

namespace simu5g {

using namespace omnetpp;

Define_Module(NtnNrMacUe);

simsignal_t NtnNrMacUe::ntnGrantHoldTimeSignal_ = registerSignal("ntnGrantHoldTime");
simsignal_t NtnNrMacUe::ntnHeldGrantsSignal_ = registerSignal("ntnHeldGrants");
simsignal_t NtnNrMacUe::ntnGrantDroppedSignal_ = registerSignal("ntnGrantDropped");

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

void NtnNrMacUe::deleteQueues(MacNodeId nodeId)
{
    NrMacUe::deleteQueues(nodeId);
    heldGrants_.clear();
}

void NtnNrMacUe::doHandover(MacNodeId targetEnb)
{
    NrMacUe::doHandover(targetEnb);
    heldGrants_.clear();
}

} // namespace simu5g
