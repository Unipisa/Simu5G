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

#include "simu5g/stack/mac/scheduler/NtnSchedulerGnbUl.h"

#include "simu5g/stack/mac/NtnNrMacGnb.h"
#include "simu5g/stack/mac/amc/LteAmc.h"

namespace simu5g {

using namespace omnetpp;

Define_Module(NtnSchedulerGnbUl);

simsignal_t NtnSchedulerGnbUl::ntnRtxGrantsSuppressedSignal_ = registerSignal("ntnRtxGrantsSuppressed");

void NtnSchedulerGnbUl::initialize(int stage)
{
    NrSchedulerGnbUl::initialize(stage);

    // mac_ is null before INITSTAGE_SIMU5G_AMC_SETUP, where the parent resolves it.
    if (stage == INITSTAGE_SIMU5G_AMC_SETUP) {
        if (dynamic_cast<NtnNrMacGnb *>(mac_.get()) == nullptr)
            throw cRuntimeError("NtnSchedulerGnbUl::initialize - %s is used by a MAC that is not an "
                    "NtnNrMacGnb. This scheduler suppresses a retransmission grant until the previous "
                    "one has had time to arrive, and it measures that in the reception slots only that "
                    "MAC books. Use NrSchedulerGnbUl on a terrestrial cell.", getFullPath().c_str());
    }
}

bool NtnSchedulerGnbUl::racschedule(GHz carrierFrequency, BandLimitVector *bandLim)
{
    auto pending = racStatus_.find(carrierFrequency);
    if (pending == racStatus_.end() || pending->second.empty())
        return NrSchedulerGnbUl::racschedule(carrierFrequency, bandLim);

    // CQI 1 maps to MCS 0, the most robust one and always within the sixteen MCS indices a
    // random-access response can signal (TS 38.213 clause 8.2).
    static const std::vector<Cqi> msg3Cqi = {1};

    LteAmc *amc = mac_->getAmc();
    size_t firstSaved = savedTxParams_.size();

    // The AMC keeps the parameters it is given, so the allocation in the parent, the grant
    // size and the MCS in the grant all follow from this one replacement.
    for (const auto& [nodeId, requested] : pending->second) {
        savedTxParams_.push_back({nodeId, carrierFrequency, amc->computeTxParams(nodeId, UL, carrierFrequency)});
        UserTxParams msg3Params = savedTxParams_.back().txParams;
        msg3Params.writeCqi(msg3Cqi);
        amc->setTxParams(nodeId, UL, msg3Params, carrierFrequency);
    }

    bool spaceEnded = NrSchedulerGnbUl::racschedule(carrierFrequency, bandLim);

    // The parent has cleared the requests, served or not.
    const LteMacScheduleList& scheduled = scheduleList_[carrierFrequency];
    for (size_t i = firstSaved; i < savedTxParams_.size(); ++i) {
        MacNodeId nodeId = savedTxParams_[i].nodeId;
        if (scheduled.find({MacCid(nodeId, SHORT_BSR), 0}) != scheduled.end())
            // Nothing else for this UE in this slot: one grant is sent per UE and slot, so
            // retransmissions or data would end up in it, at the MCS chosen for Msg3.
            allocatedCws_[nodeId] = savedTxParams_[i].txParams.getLayers().size();
        else
            signalRac(nodeId, carrierFrequency); // no block left: every response needs a grant
    }

    return spaceEnded;
}

void NtnSchedulerGnbUl::restoreTxParams()
{
    for (auto& saved : savedTxParams_)
        mac_->getAmc()->setTxParams(saved.nodeId, UL, saved.txParams, saved.carrierFrequency);

    savedTxParams_.clear();
}

unsigned int NtnSchedulerGnbUl::schedulePerAcidRtx(MacNodeId nodeId, GHz carrierFrequency, Codeword cw,
        unsigned char acid, std::vector<BandLimit> *bandLim, Remote antenna, bool limitBl)
{
    auto mac = check_and_cast<NtnNrMacGnb *>(mac_.get());

    if (!mac->ntnGrantTimingReady())
        return NrSchedulerGnbUl::schedulePerAcidRtx(nodeId, carrierFrequency, cw, acid, bandLim, antenna, limitBl);

    int64_t target = mac->ntnTargetSlotFor(carrierFrequency);
    auto& granted = ntnGrantedRtx_[carrierFrequency][nodeId];
    auto key = std::make_pair(acid, cw);
    auto outstanding = granted.find(key);

    if (outstanding != granted.end()) {
        if (target < outstanding->second) {
            EV << NOW << " NtnSchedulerGnbUl::schedulePerAcidRtx - UE " << nodeId << " acid " << (int)acid
               << " cw " << cw << " already has a retransmission granted; suppressed until reception slot "
               << outstanding->second << endl;
            emit(ntnRtxGrantsSuppressedSignal_, 1);
            return 0;
        }

        granted.erase(outstanding); // heard by now; parent re-grants below if still corrupted
    }

    unsigned int rtxBytes = NrSchedulerGnbUl::schedulePerAcidRtx(nodeId, carrierFrequency, cw, acid,
            bandLim, antenna, limitBl);

    if (rtxBytes > 0)
        granted[key] = target + mac->ntnGrantOffsetSlotsFor(carrierFrequency); // known by one offset later

    return rtxBytes;
}

} //namespace
