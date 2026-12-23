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

#include "simu5g/ntn/common/NtnTimers.h"
#include "simu5g/ntn/stack/mac/scheduler/NtnSchedulerGnbUl.h"
#include "simu5g/stack/mac/packet/LteSchedulingGrant.h"

namespace simu5g {

using namespace omnetpp;

Define_Module(NtnNrMacGnb);

simsignal_t NtnNrMacGnb::ntnGrantActivationLeadSignal_ = registerSignal("ntnGrantActivationLead");

void NtnNrMacGnb::initialize(int stage)
{
    NrMacGnb::initialize(stage);
    if (stage == inet::INITSTAGE_LOCAL)
        ntnBinder_.reference(this, "ntnBinderModule", true);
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
            EV << "NtnNrMacGnb::sendLowerPackets - grant to UE " << info->getDestId() << " for a transmission at " << activationTime << endl;
        }
    }
    NrMacGnb::sendLowerPackets(pktAux);
}

} // namespace simu5g
