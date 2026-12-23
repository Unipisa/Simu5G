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

#include "simu5g/ntn/stack/mac/scheduler/NtnSchedulerGnbUl.h"

#include "simu5g/ntn/stack/mac/NtnNrMacGnb.h"
#include "simu5g/stack/mac/amc/LteAmc.h"

namespace simu5g {

using namespace omnetpp;

Define_Module(NtnSchedulerGnbUl);

bool NtnSchedulerGnbUl::checkEligibility(MacNodeId id, Codeword& cw, GHz carrierFrequency)
{
    // the base class knows only the processes with a PDU that has already been received
    return NrSchedulerGnbUl::checkEligibility(id, cw, carrierFrequency)
           && check_and_cast<NtnNrMacGnb *>(mac_.get())->hasFreeUlHarqProcess(id, carrierFrequency);
}

bool NtnSchedulerGnbUl::racschedule(GHz carrierFrequency, BandLimitVector *bandLim)
{
    if (!check_and_cast<NtnNrMacGnb *>(mac_.get())->isSatelliteCell())
        return NrSchedulerGnbUl::racschedule(carrierFrequency, bandLim);

    // CQI 1 gives MCS 0, one of those that a random access response can grant (TS 38.213, 8.2)
    const std::vector<Cqi> msg3Cqi = { 1 };

    LteAmc *amc = mac_->getAmc();
    size_t first = replacedTxParams_.size();
    for (const auto& [nodeId, _] : racStatus_[carrierFrequency]) {
        if (allocatedCws(carrierFrequency, nodeId) > 0)
            continue; // the UE has a grant already, and its request waits for the next slot
        replacedTxParams_.push_back({ nodeId, carrierFrequency, amc->computeTxParams(nodeId, UL, carrierFrequency) });
        UserTxParams msg3TxParams = replacedTxParams_.back().txParams;
        msg3TxParams.writeCqi(msg3Cqi);
        amc->setTxParams(nodeId, UL, msg3TxParams, carrierFrequency);
    }

    bool spaceEnded = NrSchedulerGnbUl::racschedule(carrierFrequency, bandLim);

    const LteMacScheduleList& scheduled = scheduleList_[carrierFrequency];
    for (size_t i = first; i < replacedTxParams_.size(); i++) {
        MacNodeId nodeId = replacedTxParams_[i].nodeId;
        if (scheduled.find({ MacCid(nodeId, SHORT_BSR), 0 }) != scheduled.end())
            allocatedCws_[carrierFrequency][nodeId] = replacedTxParams_[i].txParams.getLayers().size();
        else
            signalRac(nodeId, carrierFrequency); // the base class has dropped the request
    }
    return spaceEnded;
}

void NtnSchedulerGnbUl::restoreTxParams()
{
    for (auto& [nodeId, carrierFrequency, txParams] : replacedTxParams_)
        mac_->getAmc()->setTxParams(nodeId, UL, txParams, carrierFrequency);
    replacedTxParams_.clear();
}

} // namespace simu5g
