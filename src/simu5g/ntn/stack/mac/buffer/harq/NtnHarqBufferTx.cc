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

#include "simu5g/ntn/stack/mac/buffer/harq/NtnHarqBufferTx.h"

#include <algorithm>

#include "simu5g/common/binder/Binder.h"

namespace simu5g {

using namespace omnetpp;
using namespace inet;

NtnHarqProcessTx::NtnHarqProcessTx(Binder *binder, unsigned char acid, unsigned int numProcesses, LteMacBase *owner, LteMacBase *dstMac, bool feedbackEnabled)
    : LteHarqProcessTx(binder, acid, MAX_CODEWORDS, numProcesses, owner, dstMac), feedbackEnabled_(feedbackEnabled)
{
}

Packet *NtnHarqProcessTx::extractPdu(Codeword cw)
{
    Packet *pdu = LteHarqProcessTx::extractPdu(cw); // a copy
    if (!feedbackEnabled_)
        forceDropUnit(cw);
    return pdu;
}

NtnHarqBufferTx::NtnHarqBufferTx(Binder *binder, LteMacBase *owner, LteMacBase *dstMac, const std::vector<bool>& feedbackEnabled)
    : LteHarqBufferTx(binder, feedbackEnabled.size(), owner), binder_(binder), feedbackEnabled_(feedbackEnabled), decodingSlots_(getHarqDecodingSlots(dstMac))
{
    nodeId_ = dstMac->getMacNodeId();
    for (unsigned int i = 0; i < numProc_; i++)
        processes_[i] = new NtnHarqProcessTx(binder, i, numProc_, owner, dstMac, feedbackEnabled_[i]);
}

unsigned char NtnHarqBufferTx::findFreeProcess(bool withFeedback) const
{
    for (unsigned int n = 0; n < numProc_; n++) {
        unsigned int i = withFeedback ? n : (nextAcid_ + n) % numProc_;
        if (feedbackEnabled_[i] != withFeedback || !processes_[i]->isEmpty())
            continue;
        if (withFeedback)
            return i;

        simtime_t lastTxTime;
        for (Codeword cw = 0; cw < MAX_CODEWORDS; cw++)
            lastTxTime = std::max(lastTxTime, processes_[i]->getTxTime(cw));
        if (lastTxTime == SIMTIME_ZERO || NOW - lastTxTime >= decodingTime_)
            return i;
    }
    return HARQ_NONE;
}

UnitList NtnHarqBufferTx::firstAvailable()
{
    if (selectedAcid_ != HARQ_NONE)
        return LteHarqBufferTx::firstAvailable();

    unsigned char acid = findFreeProcess(feedbackPreferred_);
    if (acid == HARQ_NONE)
        acid = findFreeProcess(!feedbackPreferred_);
    if (acid == HARQ_NONE)
        return { HARQ_NONE, {} };
    return { acid, processes_[acid]->emptyUnitsIds() };
}

void NtnHarqBufferTx::insertPdu(unsigned char acid, Codeword cw, Packet *pkt)
{
    if (!feedbackEnabled_[acid]) {
        nextAcid_ = (acid + 1) % numProc_;

        // the carrier is always the same
        GHz carrierFrequency = pkt->getTag<UserControlInfo>()->getCarrierFrequency();
        decodingTime_ = decodingSlots_ * binder_->getSlotDurationFromNumerologyIndex(binder_->getNumerologyIndexFromCarrierFreq(carrierFrequency));
    }
    LteHarqBufferTx::insertPdu(acid, cw, pkt);
}

int getHarqDecodingSlots(LteMacBase *receiver)
{
    return receiver->par("harqFbEvaluationTimer").intValue() + 1;
}

} // namespace simu5g
