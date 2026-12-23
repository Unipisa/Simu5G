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

#include "simu5g/ntn/stack/mac/NtnNrMacGnb.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "simu5g/ntn/common/NtnTimers.h"
#include "simu5g/ntn/stack/mac/buffer/harq/NtnHarqBufferRx.h"
#include "simu5g/ntn/stack/mac/buffer/harq/NtnHarqBufferTx.h"
#include "simu5g/ntn/stack/mac/scheduler/NtnSchedulerGnbUl.h"
#include "simu5g/stack/mac/packet/LteSchedulingGrant.h"

namespace simu5g {

using namespace omnetpp;

Define_Module(NtnNrMacGnb);

simsignal_t NtnNrMacGnb::ntnGrantActivationLeadSignal_ = registerSignal("ntnGrantActivationLead");

// Reads the H-ARQ processes without feedback: "all", or numbers and ranges such as "0,4-7"
static std::vector<bool> readHarqFeedback(cComponent *mac, const char *parameterName)
{
    int numProcesses = mac->par("ntnHarqProcesses");
    if (numProcesses < 1 || numProcesses > 32)
        throw cRuntimeError(mac, "ntnHarqProcesses is %d, but a UE has from 1 to 32 H-ARQ processes", numProcesses);

    const char *value = mac->par(parameterName);
    if (!strcmp(value, "all"))
        return std::vector<bool>(numProcesses, false);

    std::vector<bool> feedback(numProcesses, true);
    cStringTokenizer tokenizer(value, ", ");
    while (const char *token = tokenizer.nextToken()) {
        int first, last, length = 0;
        if (sscanf(token, "%d-%d%n", &first, &last, &length) != 2 || token[length] != '\0') {
            length = 0;
            if (sscanf(token, "%d%n", &first, &length) != 1 || token[length] != '\0')
                throw cRuntimeError(mac, "%s: '%s' is neither an H-ARQ process nor a range such as 1-31", parameterName, token);
            last = first;
        }
        if (first < 0 || first > last || last >= numProcesses)
            throw cRuntimeError(mac, "%s: '%s' is not within the %d H-ARQ processes, which are numbered from 0", parameterName, token, numProcesses);
        std::fill(feedback.begin() + first, feedback.begin() + last + 1, false);
    }
    return feedback;
}

void NtnNrMacGnb::initialize(int stage)
{
    if (stage == inet::INITSTAGE_LOCAL) {
        ntnBinder_.reference(this, "ntnBinderModule", true);
        dlHarqFeedback_ = readHarqFeedback(this, "ntnDownlinkHarqFeedbackDisabled");
        ulHarqFeedback_ = readHarqFeedback(this, "ntnUplinkHarqModeB");
        if (par("ntnGrantProcessingDelay").doubleValue() < 0)
            throw cRuntimeError("ntnGrantProcessingDelay cannot be negative");
    }
    NrMacGnb::initialize(stage);
}

LteHarqBufferTx *NtnNrMacGnb::createTxHarqBuffer(MacNodeId destId)
{
    if (!isSatelliteCell())
        return NrMacGnb::createTxHarqBuffer(destId);
    auto buffer = new NtnHarqBufferTx(binder_, this, binder_->getMacFromMacNodeId(destId), dlHarqFeedback_);
    buffer->setFeedbackPreferred(feedbackPreferred_);
    return buffer;
}

LteHarqBufferRx *NtnNrMacGnb::createRxHarqBuffer(MacNodeId src, const UserControlInfo *userInfo)
{
    if (!isSatelliteCell())
        return NrMacGnb::createRxHarqBuffer(src, userInfo);
    return new NtnHarqBufferRx(this, binder_, src, ulHarqFeedback_);
}

simtime_t NtnNrMacGnb::getHarqRoundTripDelay()
{
    return ntnBinder_->getCellRoundTripDelay(nodeId_) + par("ntnGrantProcessingDelay");
}

void NtnNrMacGnb::handleSelfMessage()
{
    if (isSatelliteCell())
        nackMissingHarqFeedback(harqTxBuffers_, getHarqRoundTripDelay());
    NrMacGnb::handleSelfMessage();
}

void NtnNrMacGnb::macPduMake(MacCid cid)
{
    if (isSatelliteCell()) {
        // the losses are recovered by RLC AM, but not by the other modes
        feedbackPreferred_ = getLogicalChannelConfig(cid).rlcMode != AM;
        for (auto& [carrierFrequency, buffers] : harqTxBuffers_) {
            auto it = buffers.find(cid.getNodeId());
            if (it != buffers.end())
                check_and_cast<NtnHarqBufferTx *>(it->second)->setFeedbackPreferred(feedbackPreferred_);
        }
    }
    NrMacGnb::macPduMake(cid);
}

bool NtnNrMacGnb::hasFreeUlHarqProcess(MacNodeId ueId, GHz carrierFrequency) const
{
    auto ueIt = ulHarqBusyUntil_.find(ueId);
    if (ueIt == ulHarqBusyUntil_.end())
        return true;
    auto it = ueIt->second.find(carrierFrequency);
    return it == ueIt->second.end() || *std::min_element(it->second.begin(), it->second.end()) <= NOW;
}

void NtnNrMacGnb::bookUlHarqProcess(MacNodeId ueId, GHz carrierFrequency)
{
    auto& busyUntil = ulHarqBusyUntil_[ueId][carrierFrequency];
    busyUntil.resize(ulHarqFeedback_.size()); // zero for the new ones

    // The UE may take another process than this. What matters is how many are free
    int selected = -1;
    for (size_t i = 0; i < busyUntil.size(); i++)
        if (busyUntil[i] <= NOW && (selected == -1 || (ulHarqFeedback_[i] && !ulHarqFeedback_[selected])))
            selected = i;
    if (selected == -1)
        return; // a grant for a random access or for a retransmission, which does not need a free process

    double slotDuration = binder_->getSlotDurationFromNumerologyIndex(binder_->getNumerologyIndexFromCarrierFreq(carrierFrequency));
    int decodingSlots = getHarqDecodingSlots(this);
    if (ulHarqFeedback_[selected])
        busyUntil[selected] = (getReceptionSlot(carrierFrequency) + decodingSlots) * slotDuration; // when the feedback leaves
    else
        busyUntil[selected] = NOW + decodingSlots * slotDuration; // when a grant for the next PDU can leave
}

void NtnNrMacGnb::deleteQueues(MacNodeId nodeId)
{
    NrMacGnb::deleteQueues(nodeId);
    ulHarqBusyUntil_.erase(nodeId);
}

int64_t NtnNrMacGnb::getReceptionSlot(GHz carrierFrequency)
{
    double slotDuration = binder_->getSlotDurationFromNumerologyIndex(binder_->getNumerologyIndexFromCarrierFreq(carrierFrequency));

    // With carriers of different numerologies, a round may start within a slot of this carrier
    int64_t slot = durationToSlots(NOW, slotDuration);

    // The grant is received one slot and one propagation delay after now, the transmission takes
    // another propagation delay. Each is a whole number of slots, as transmissions start with a slot.
    return slot + 1 + 2 * durationToSlots(ntnBinder_->getCellRoundTripDelay(nodeId_) / 2, slotDuration)
            + durationToSlots(par("ntnGrantProcessingDelay"), slotDuration);
}

simtime_t NtnNrMacGnb::computeGrantActivationTime(MacNodeId ueId, GHz carrierFrequency)
{
    double slotDuration = binder_->getSlotDurationFromNumerologyIndex(binder_->getNumerologyIndexFromCarrierFreq(carrierFrequency));
    int64_t propagationSlots = durationToSlots(ntnBinder_->getRoundTripDelay(nodeId_, ueId) / 2, slotDuration);
    return (getReceptionSlot(carrierFrequency) - propagationSlots) * slotDuration;
}

void NtnNrMacGnb::sendGrants(std::map<GHz, LteMacScheduleList> *scheduleList)
{
    NrMacGnb::sendGrants(scheduleList);

    // the size and the MCS of the grants come from the AMC, so those of Msg3 have to last until here
    if (auto *scheduler = dynamic_cast<NtnSchedulerGnbUl *>(enbSchedulerUl_))
        scheduler->restoreTxParams();
}

void NtnNrMacGnb::sendLowerPackets(cPacket *pktAux)
{
    if (isSatelliteCell()) {
        auto pkt = check_and_cast<inet::Packet *>(pktAux);
        auto info = pkt->getTagForUpdate<UserControlInfo>();
        if (info->getFrameType() == GRANTPKT && pkt->peekAtFront<LteSchedulingGrant>()->getDirection() == UL) {
            simtime_t activationTime = computeGrantActivationTime(info->getDestId(), info->getCarrierFrequency());
            info->setGrantActivationTime(activationTime);
            emit(ntnGrantActivationLeadSignal_, activationTime - NOW);
            bookUlHarqProcess(info->getDestId(), info->getCarrierFrequency());
            EV << "NtnNrMacGnb::sendLowerPackets - grant to UE " << info->getDestId() << " for a transmission at " << activationTime << endl;
        }
    }
    NrMacGnb::sendLowerPackets(pktAux);
}

} // namespace simu5g
