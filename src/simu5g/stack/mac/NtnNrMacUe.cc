//
//                  Simu5G
//
// Authors: Giovanni Nardini, Giovanni Stea, Antonio Virdis (University of Pisa)
//
// This file is part of a software released under the license included in file
// "license.pdf". Please read LICENSE and README files before using it.
// The above files and the present reference are part of the software itself,
// and cannot be removed from it.
//

#include "simu5g/stack/mac/NtnNrMacUe.h"

#include <cmath>

#include <inet/common/ModuleAccess.h>

#include "simu5g/common/NtnCommon.h"
#include "simu5g/common/binder/Binder.h"
#include "simu5g/stack/mac/buffer/LteMacBuffer.h"
#include "simu5g/stack/mac/buffer/harq/LteHarqBufferTx.h"
#include "simu5g/stack/mac/buffer/harq/LteHarqProcessTx.h"
#include "simu5g/stack/mac/packet/LteMacPdu.h"
#include "simu5g/stack/mac/packet/LteRac_m.h"
#include "simu5g/stack/rlc/packet/LteRlcNewDataTag_m.h"
#include "simu5g/stack/rrc/BearerManagement.h"

namespace simu5g {

using namespace omnetpp;

// TS 38.321 clause 6.1.3.1: Short BSR (LCG ID and buffer size) plus its subheader.
static const int64_t SHORT_BSR_BYTES = 2;

Define_Module(NtnNrMacUe);

simsignal_t NtnNrMacUe::ntnHarqTxOccupancySignal_ = registerSignal("ntnHarqTxOccupancy");
simsignal_t NtnNrMacUe::ntnHarqTxStallSignal_ = registerSignal("ntnHarqTxStall");
simsignal_t NtnNrMacUe::ntnGrantHoldTimeSignal_ = registerSignal("ntnGrantHoldTime");
simsignal_t NtnNrMacUe::ntnPendingGrantsSignal_ = registerSignal("ntnPendingGrants");
simsignal_t NtnNrMacUe::ntnRacPreamblesSignal_ = registerSignal("ntnRacPreambles");
simsignal_t NtnNrMacUe::ntnRacProblemSignal_ = registerSignal("ntnRacProblem");
simsignal_t NtnNrMacUe::ntnBsrSentSignal_ = registerSignal("ntnBsrSent");
simsignal_t NtnNrMacUe::ntnPaddingBsrSentSignal_ = registerSignal("ntnPaddingBsrSent");

void NtnNrMacUe::initialize(int stage)
{
    NrMacUe::initialize(stage);

    if (stage == inet::INITSTAGE_LOCAL)
        harqFeedbackConfig_.read(this, harqProcesses_);
}

void NtnNrMacUe::handleSelfMessage()
{
    // Refreshed here rather than in initialize(). The counters are derived from the cell's
    // round-trip delay, which comes from geometry, and no radio holds a valid position until
    // inet::INITSTAGE_SINGLE_MOBILITY -- after every Simu5G init stage, including the
    // INITSTAGE_SIMU5G_TTI_SETUP where ttiPeriod_ becomes known.
    //
    // Doing it on the TTI tick rather than at the latch points themselves is what makes the
    // coverage structural: this runs before checkRAC() latches raRespTimer_ and before any BSR
    // timer is started in the same slot.
    refreshNtnCounters();
    promoteDueGrants();
    checkBsrTimers();

    NrMacUe::handleSelfMessage();

    // Before this slot's own PDU is inserted (macSduRequest() only requests it; the
    // grant is still installed until flushHarqBuffers() later this instant).
    emitNtnHarqTxState();
}

void NtnNrMacUe::macHandleRac(cPacket *pkt)
{
    // The one latch point outside the TTI path: a failed attempt draws its backoff from
    // minRacBackoff_/maxRacBackoff_ here, on receipt of the response.
    refreshNtnCounters();

    // Read before the parent deletes the packet.
    bool success = check_and_cast<inet::Packet *>(pkt)->peekAtFront<LteRac>()->getSuccess();

    // The parent resets the count on any response and after the last attempt. The procedure
    // ends with contention resolution instead, and what follows the last attempt is up to RRC.
    unsigned int failedPreambles = currentRacTry_;
    NrMacUe::macHandleRac(pkt);
    currentRacTry_ = failedPreambles;

    // TS 38.321 clause 5.1.4: the response window ends with the response. The parent lets it
    // run out, which here would delay the next preamble by up to a round trip.
    raRespTimer_ = 0;

    if (!success)
        handleFailedPreamble();
    else {
        // The Msg3 grant travels with the response, so it is due now; the deadline only
        // matters if it never comes, and is replaced once it does.
        msg3Time_ = SIMTIME_ZERO;
        contentionResolutionDeadline_ = NOW + contentionResolutionWait_;
    }
}

void NtnNrMacUe::handleFailedPreamble()
{
    // The report went out on another grant, so the procedure is not needed any more.
    if (!regularBsrTriggered_)
        return;

    if (++currentRacTry_ < maxRacTryouts_)
        return;

    // TS 38.321 clause 5.1.4: PREAMBLE_TRANSMISSION_COUNTER = preambleTransMax + 1. RRC then
    // declares radio link failure (TS 38.331 clause 5.3.10.3) in a separate event at this same
    // time, and resets this MAC through deleteQueues().
    EV_INFO << "NtnNrMacUe::handleFailedPreamble - UE " << nodeId_ << " random access problem after "
            << currentRacTry_ << " preambles" << endl;
    emit(ntnRacProblemSignal_, 1);
    inet::getModuleFromPar<BearerManagement>(par("bearerManagementModule"), this)->scheduleRadioLinkFailure(cellId_, true);

    regularBsrTriggered_ = false; // no further preamble in the meantime
}

bool NtnNrMacUe::isMsg3Nacked()
{
    // Nothing else is sent between Msg3 and contention resolution.
    for (const auto& [carrierFrequency, buffers] : harqTxBuffers_) {
        for (const auto& [destinationId, buffer] : buffers) {
            for (unsigned int i = 0; i < buffer->getNumProcesses(); ++i) {
                LteHarqProcessTx *process = buffer->getProcess(i);
                if (process->hasReadyUnits() && process->getOldestUnitTxTime() >= msg3Time_)
                    return true;
            }
        }
    }
    return false;
}

void NtnNrMacUe::checkRAC()
{
    // While any inherited timer runs, the parent only decrements it and sends nothing.
    if (racBackoffTimer_ > 0 || raRespTimer_ > 0) {
        bool waitingForResponse = raRespTimer_ > 0;
        NrMacUe::checkRAC();

        // A response would have stopped the timer.
        if (waitingForResponse && raRespTimer_ == 0) {
            EV_INFO << "NtnNrMacUe::checkRAC - UE " << nodeId_ << " got no random access response" << endl;
            handleFailedPreamble();
        }
        return;
    }

    // No random access is ongoing or needed: the next one counts from the start.
    if (!regularBsrTriggered_ && contentionResolutionDeadline_ == SIMTIME_ZERO)
        currentRacTry_ = 0;

    // TS 38.321 clause 5.4.5, NOTE 2: UL-SCH resources are available as soon as the MAC entity
    // has received a grant, even if it cannot be used yet, so nothing is requested. Grants for
    // retransmissions cannot be told apart here and count as well.
    if (heldGrants_ > 0)
        return;

    if (contentionResolutionDeadline_ > SIMTIME_ZERO) {
        if (NOW < contentionResolutionDeadline_)
            return;

        // ra-ContentionResolutionTimer expired: a new preamble may be sent (clause 5.1.5). No
        // backoff applies, since a successful response carries no backoff indicator.
        EV_INFO << "NtnNrMacUe::checkRAC - UE " << nodeId_ << " contention resolution timed out" << endl;
        contentionResolutionDeadline_ = SIMTIME_ZERO;

        // The next Msg3 repeats the content of the lost one, report included.
        if (hasUplinkData())
            triggerRegularBsr();

        handleFailedPreamble();
    }

    // Clauses 5.4.4 and 5.4.5: resources are requested for a Regular BSR only. There is no
    // PUCCH here, so the scheduling request is the random access itself.
    if (!regularBsrTriggered_)
        return;

    NrMacUe::checkRAC();

    if (raRespTimer_ > 0)
        emit(ntnRacPreamblesSignal_, 1); // the response window opens only when a preamble is sent
}

bool NtnNrMacUe::hasUplinkData() const
{
    for (const auto& [cid, connection] : connDescOut_) {
        if (!connection.buffer->isEmpty())
            return true;
    }
    return false;
}

void NtnNrMacUe::triggerRegularBsr()
{
    bsrTriggered_ = true;
    regularBsrTriggered_ = true;
}

void NtnNrMacUe::checkBsrTimers()
{
    if (retxBsrExpiry_ > SIMTIME_ZERO && NOW >= retxBsrExpiry_) {
        retxBsrExpiry_ = SIMTIME_ZERO;
        if (hasUplinkData()) {
            EV_INFO << "NtnNrMacUe::checkBsrTimers - UE " << nodeId_ << " retxBSR-Timer expired" << endl;
            triggerRegularBsr();
        }
    }

    // Goes into the next PDU, if any, but never requests resources by itself.
    if (periodicBsrExpiry_ > SIMTIME_ZERO && NOW >= periodicBsrExpiry_) {
        periodicBsrExpiry_ = SIMTIME_ZERO;
        bsrTriggered_ = true;
    }
}

bool NtnNrMacUe::bufferizePacket(cPacket *pkt)
{
    // Read before the parent deletes the packet. The model has neither logical channel
    // priorities nor per-LCG reports, so only the "no data so far" condition applies.
    bool firstData = check_and_cast<inet::Packet *>(pkt)->findTag<LteRlcNewDataTag>() != nullptr && !hasUplinkData();

    bool buffered = NrMacUe::bufferizePacket(pkt);

    if (firstData && buffered)
        triggerRegularBsr();

    return buffered;
}

bool NtnNrMacUe::addBsrInPadding()
{
    for (const auto& [carrierFrequency, pdus] : macPduList_) {
        const auto& grant = schedulingGrant_.at(carrierFrequency);

        for (const auto& [destination, builtPdu] : pdus) {
            const auto& [destinationId, cw] = destination;

            // builtPdu is not used: the parent has already deleted it if no process was free.
            // Otherwise the buffer returns the process it was just put into.
            LteHarqBufferTx *harqBuffer = harqTxBuffers_.at(carrierFrequency).at(destinationId);
            unsigned char acid = harqBuffer->firstAvailable().first;
            if (acid == HARQ_NONE || !harqBuffer->getProcess(acid)->isUnitMarked(cw))
                continue;

            inet::Packet *pkt = harqBuffer->getProcess(acid)->getPdu(cw);
            if ((int64_t)grant->getGrantedCwBytes(cw) - pkt->getByteLength() < SHORT_BSR_BYTES)
                continue;

            // Zero if the grant took all the data; otherwise the space left was too small for
            // another RLC PDU.
            int64_t size = 0;
            for (const auto& [cid, connection] : connDescOut_) {
                if (!connection.buffer->isEmpty())
                    size += connection.buffer->getQueueOccupancy()
                        + (connection.flowInfo.getRlcType() == AM ? RLC_HEADER_AM : RLC_HEADER_UM);
            }

            auto bsr = new MacBsr();
            bsr->setTimestamp(NOW.dbl());
            bsr->setSize(size);

            // Not transmitted yet, so retransmissions will carry the report too.
            auto pdu = pkt->removeAtFront<LteMacPdu>();
            pdu->pushCe(bsr);
            pkt->insertAtFront(pdu);

            EV_INFO << "NtnNrMacUe::addBsrInPadding - UE " << nodeId_ << " reports " << size << " bytes" << endl;
            return true; // at most one report, and one covers all the data
        }
    }
    return false;
}

bool NtnNrMacUe::prepareHarqBuffers()
{
    bool processFree = true;

    for (const auto& [carrierFrequency, connections] : scheduleList_) {
        if (connections->empty())
            continue;

        // One grant, hence one PDU, per carrier. RLC AM recovers losses by itself; anything else
        // needs retransmissions here, and so does Msg3, which carries the report the gNodeB waits
        // for. This plays the role of TS 38.331 allowedHARQ-mode.
        bool feedbackPreferred = contentionResolutionDeadline_ > SIMTIME_ZERO;
        for (const auto& [connection, sdus] : *connections) {
            auto descriptor = connDescOut_.find(connection.first);
            if (descriptor != connDescOut_.end() && descriptor->second.flowInfo.getRlcType() != AM)
                feedbackPreferred = true;
        }

        MacNodeId destinationId = connections->begin()->first.first.getNodeId();
        auto& buffer = harqTxBuffers_[carrierFrequency][destinationId];
        if (buffer == nullptr)
            buffer = createNtnHarqBufferTx(binder_, this, binder_->getMacFromMacNodeId(destinationId), UL, carrierFrequency);

        auto ntnBuffer = check_and_cast<NtnHarqBufferTx *>(buffer);
        ntnBuffer->setFeedbackPreferred(feedbackPreferred);
        processFree = processFree && ntnBuffer->hasFreeProcess();
    }
    return processFree;
}

void NtnNrMacUe::macPduMake(MacCid cid)
{
    bool processFree = prepareHarqBuffers();
    bool triggered = bsrTriggered_;

    // The parent sets this only if it put a report into the PDU.
    bsrRtxTimer_ = 0;
    NrMacUe::macPduMake(cid);
    bool reported = bsrRtxTimer_ > 0 && processFree;
    bsrRtxTimer_ = 0;

    // Regular and Periodic BSRs come first. The parent never sends one that reports zero, so
    // that case ends up here as well.
    if (!reported && addBsrInPadding()) {
        reported = true;
        emit(ntnPaddingBsrSentSignal_, 1);
    }

    if (reported) {
        bsrTriggered_ = false;
        regularBsrTriggered_ = false;
        retxBsrExpiry_ = NOW + retxBsrTimer_;
        if (periodicBsrTimer_ > SIMTIME_ZERO)
            periodicBsrExpiry_ = NOW + periodicBsrTimer_;
        emit(ntnBsrSentSignal_, 1);
    }
    else if (triggered) {
        // Not reported: cancelled if the grant took all the data, otherwise still pending. The
        // parent clears it in either case when nothing could be scheduled.
        bsrTriggered_ = hasUplinkData();
        regularBsrTriggered_ = regularBsrTriggered_ && bsrTriggered_;
    }
}

void NtnNrMacUe::deleteQueues(MacNodeId nodeId)
{
    NrMacUe::deleteQueues(nodeId);

    bsrTriggered_ = false;
    regularBsrTriggered_ = false;
    retxBsrExpiry_ = SIMTIME_ZERO;
    periodicBsrExpiry_ = SIMTIME_ZERO;
    contentionResolutionDeadline_ = SIMTIME_ZERO;
    currentRacTry_ = 0;
    racBackoffTimer_ = 0;
    raRespTimer_ = 0;
}

void NtnNrMacUe::refreshNtnCounters()
{
    // binder_ is the reference LteMacBase already resolves from its own binderModule parameter.
    simtime_t roundTripDelay = ntnCellRoundTripDelay(binder_.get(), cellId_);

    if (roundTripDelay <= SIMTIME_ZERO)
        throw cRuntimeError("NtnNrMacUe::refreshNtnCounters - UE %hu is served by cell %hu, which has no NTN "
                "association. Either this UE is not on a satellite path -- in which case it should not use "
                "this MAC type -- or the association was never registered.", num(nodeId_), num(cellId_));

    // Everything below depends on the round-trip delay and on constants only, and the delay
    // almost never changes, so the every-slot call normally ends here.
    if (roundTripDelay == derivedRoundTripDelay_)
        return;

    derivedRoundTripDelay_ = roundTripDelay;

    // TS 38.321 clause 5.1.5: the timer starts at the end of Msg3 plus the UE-gNB round trip.
    contentionResolutionWait_ = roundTripDelay + par("ntnRaContentionResolutionTimer").doubleValue();

    // 3GPP splits the wait into an offset that delays the start of the RAR window and the window
    // itself (TR 38.821 clause 7.2.1.1.1.2). Simu5G has a single counter, so they are summed
    // here -- the only place the two are combined.
    simtime_t responseWindowOffset = par("ntnRaResponseWindowOffset").doubleValue();
    if (responseWindowOffset < SIMTIME_ZERO)
        responseWindowOffset = roundTripDelay;

    retxBsrTimer_ = par("ntnRetxBsrTimer").doubleValue();
    if (retxBsrTimer_ < SIMTIME_ZERO)
        retxBsrTimer_ = ntn38331Ceil(roundTripDelay, Ntn38331Timer::RetxBsrTimer);

    periodicBsrTimer_ = par("ntnPeriodicBsrTimer").doubleValue();

    simtime_t racBackoffMax = par("ntnRacBackoffMax").doubleValue();
    if (racBackoffMax < SIMTIME_ZERO)
        racBackoffMax = ntn38331Floor(roundTripDelay * 2, Ntn38331Timer::BackoffIndicator);

    raRespWinStart_ = ntnDurationToSlots(responseWindowOffset.dbl() + par("ntnRaResponseWindow").doubleValue(), ttiPeriod_);
    bsrRtxTimerStart_ = ntnDurationToSlots(retxBsrTimer_.dbl(), ttiPeriod_);
    minRacBackoff_ = ntnDurationToSlots(par("ntnRacBackoffMin").doubleValue(), ttiPeriod_);
    maxRacBackoff_ = ntnDurationToSlots(racBackoffMax.dbl(), ttiPeriod_);

    // Reported on change, at INFO because a counter silently left at its terrestrial value is
    // indistinguishable from a working one, and the resulting preamble storm looks like a channel
    // problem rather than a configuration one.
    EV_INFO << "NtnNrMacUe::refreshNtnCounters - UE " << nodeId_ << " in cell " << cellId_
            << ", round-trip delay[" << roundTripDelay.dbl() * 1000.0 << "ms], slot "
            << ttiPeriod_ * 1000.0 << "ms: raResponseWindow[" << raRespWinStart_ << " slots = "
            << responseWindowOffset.dbl() * 1000.0 << "ms offset + "
            << par("ntnRaResponseWindow").doubleValue() * 1000.0 << "ms window]"
            << ", retxBsrTimer[" << retxBsrTimer_.dbl() * 1000.0 << "ms]"
            << ", periodicBsrTimer[" << periodicBsrTimer_.dbl() * 1000.0 << "ms]"
            << ", racBackoff[" << minRacBackoff_ << ".." << maxRacBackoff_ << " slots]" << endl;
}

void NtnNrMacUe::macHandleGrant(cPacket *pktAux)
{
    // Read before the parent deletes the packet.
    auto pkt = check_and_cast<inet::Packet *>(pktAux);
    auto userInfo = pkt->getTag<UserControlInfo>();
    GHz carrierFrequency = userInfo->getCarrierFrequency();
    simtime_t activationTime = userInfo->getGrantActivationTime();

    NrMacUe::macHandleGrant(pktAux);

    // Clause 5.4.5: a grant for new data restarts the timer if it is running. Grants for
    // retransmissions cannot be told apart here and restart it as well.
    if (retxBsrExpiry_ > SIMTIME_ZERO)
        retxBsrExpiry_ = NOW + retxBsrTimer_;

    if (contentionResolutionDeadline_ > SIMTIME_ZERO) {
        if (msg3Time_ == SIMTIME_ZERO) {
            // First grant after the response: this is the one for Msg3.
            msg3Time_ = std::max(activationTime, NOW);
            contentionResolutionDeadline_ = msg3Time_ + contentionResolutionWait_;
        }
        else if (NOW > msg3Time_) {
            if (isMsg3Nacked()) {
                // The grant is for retransmitting Msg3, which restarts the timer.
                msg3Time_ = std::max(activationTime, NOW);
                contentionResolutionDeadline_ = msg3Time_ + contentionResolutionWait_;
            }
            else {
                // Clause 5.1.5: Msg3 carried the C-RNTI, so a grant addressed to it for a new
                // transmission resolves contention and completes the random access.
                contentionResolutionDeadline_ = SIMTIME_ZERO;
                currentRacTry_ = 0;
            }
        }
    }

    // Zero = valid on receipt, the terrestrial default. Nothing to hold.
    if (activationTime == SIMTIME_ZERO)
        return;

    auto it = schedulingGrant_.find(carrierFrequency);
    if (it == schedulingGrant_.end() || it->second == nullptr)
        return;

    if (activationTime < NOW) {
        // Causality failure: the gNodeB booked blocks this UE could not reach in time.
        // No opt-out -- using it would transmit on another slot's blocks.
        throw cRuntimeError("NtnNrMacUe::macHandleGrant - UE %hu received a grant at t=%gs whose "
                "activation time was t=%gs, %gms in the past. The uplink grant offset does not cover "
                "this UE's round-trip delay, so the gNodeB is booking resource blocks for a slot the "
                "UE cannot transmit in. Raise ntnGrantOffsetSlots on the gNodeB.",
                 num(nodeId_), NOW.dbl(), activationTime.dbl(), (NOW - activationTime).dbl() * 1000.0);
    }

    if (activationTime == NOW)
        return; // usable now, no need to hold it

    auto& pending = pendingGrants_[carrierFrequency];

    if (!pending.insert({activationTime, it->second}).second)
        throw cRuntimeError("NtnNrMacUe::macHandleGrant - UE %hu already holds a grant activating at "
                "t=%gs. Two grants cannot be valid in the same slot on one carrier: the gNodeB booked "
                "one reception slot twice.", num(nodeId_), activationTime.dbl());

    ++heldGrants_;

    it->second = nullptr; // parked here; flushHarqBuffers() only clears the active slot

    emit(ntnGrantHoldTimeSignal_, activationTime - NOW);
}

void NtnNrMacUe::promoteDueGrants()
{
    // Positive: refreshNtnCounters() already validated the NTN association this slot.
    simtime_t cellRoundTripDelay = ntnCellRoundTripDelay(binder_.get(), cellId_);

    unsigned int outstanding = 0;

    for (auto& [carrierFrequency, pending] : pendingGrants_) {
        // Everything before upper_bound(NOW) is due.
        auto notYetDue = pending.upper_bound(NOW);

        if (notYetDue != pending.begin()) {
            auto due = std::prev(notYetDue);

            // Exactly one grant may come due per tick: consecutive grants for a carrier
            // activate one carrier-slot apart, and this UE ticks at least that often.
            // More than one means a missed tick, not something to arbitrate between --
            // using the newest would transmit on blocks a discarded grant owned.
            unsigned int dueCount = std::distance(pending.begin(), notYetDue);
            if (dueCount > 1)
                throw cRuntimeError("NtnNrMacUe::promoteDueGrants - UE %hu has %u grants due at once on "
                        "carrier %gGHz, activating between t=%gs and t=%gs. Only one can be: the gNodeB "
                        "books one reception slot per slot of that carrier, using that carrier's exact "
                        "current geometry each time, and this UE ticks at least as often as the carrier "
                        "does. This UE most likely missed a tick.",
                        num(nodeId_), dueCount, carrierFrequency.get(),
                        pending.begin()->first.dbl(), due->first.dbl());

            schedulingGrant_[carrierFrequency] = due->second;
            pending.erase(pending.begin(), notYetDue);
        }

        // Runaway detector, derived not configured: at most D grants (the carrier's
        // offset, ~NtnNrMacGnb) are ever legitimately outstanding, doubled for margin
        // (start-up transients, k2 this UE cannot see directly).
        double slotDuration = binder_->getSlotDurationFromNumerologyIndex(
                binder_->getNumerologyIndexFromCarrierFreq(carrierFrequency));
        unsigned int limit = 2 * ntnDurationToSlots(cellRoundTripDelay.dbl(), slotDuration);

        if (pending.size() > limit)
            throw cRuntimeError("NtnNrMacUe::promoteDueGrants - UE %hu holds %u grants on carrier %gGHz "
                    "that have not become valid, above the %u legitimately possible for a %gms round trip "
                    "at a %gms slot. Grants are being issued and never consumed, which means their "
                    "activation times are not arriving -- check the uplink grant offset on the gNodeB.",
                    num(nodeId_), (unsigned int)pending.size(), carrierFrequency.get(), limit,
                    cellRoundTripDelay.dbl() * 1000.0, slotDuration * 1000.0);

        outstanding += pending.size();
    }

    heldGrants_ = outstanding;

    emit(ntnPendingGrantsSignal_, outstanding);
}

void NtnNrMacUe::emitNtnHarqTxState()
{
    unsigned int occupied = 0;
    unsigned int total = 0;

    // Summed over all transmit buffers; fine on the NTN path (one carrier, one
    // destination -- would need splitting for D2D or carrier aggregation).
    for (const auto& [carrierFrequency, buffers] : harqTxBuffers_) {
        for (const auto& [destinationId, buffer] : buffers) {
            unsigned int processes = buffer->getNumProcesses();
            total += processes;
            for (unsigned int process = 0; process < processes; ++process) {
                if (!buffer->getProcess(process)->isEmpty())
                    ++occupied;
            }
        }
    }

    emit(ntnHarqTxOccupancySignal_, occupied);

    // A UE with no grant is waiting on the grant loop, not stalled on HARQ.
    bool holdsGrant = false;
    for (const auto& [carrierFrequency, grant] : schedulingGrant_) {
        if (grant != nullptr) {
            holdsGrant = true;
            break;
        }
    }

    if (holdsGrant && total > 0)
        emit(ntnHarqTxStallSignal_, occupied == total ? 1 : 0);
}

} //namespace
