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

#ifndef _NTNSCHEDULER_GNB_UL_H_
#define _NTNSCHEDULER_GNB_UL_H_

#include <map>
#include <utility>
#include <vector>

#include "simu5g/stack/mac/amc/UserTxParams_m.h"
#include "simu5g/stack/mac/scheduler/NrSchedulerGnbUl.h"

namespace simu5g {

//
// NR gNodeB uplink scheduler for a cell on a transparent NTN path; see
// NtnSchedulerGnbUl.ned.
//
// It suppresses retransmission grants for a HARQ process that already has one in
// flight. Everything else is inherited unchanged.
//
class NtnSchedulerGnbUl : public NrSchedulerGnbUl
{
  protected:
    static omnetpp::simsignal_t ntnRtxGrantsSuppressedSignal_;

    // Per carrier, per UE, per (process, codeword): earliest reception slot at which a
    // further retransmission grant may be issued.
    std::map<inet::GHz, std::map<MacNodeId, std::map<std::pair<unsigned char, Codeword>, int64_t>>> ntnGrantedRtx_;

    // Transmission parameters replaced by the Msg3 ones in this slot, to be put back by
    // restoreTxParams(). Empty in every slot without a random access.
    struct SavedTxParams {
        MacNodeId nodeId;
        inet::GHz carrierFrequency;
        UserTxParams txParams;
    };
    std::vector<SavedTxParams> savedTxParams_;

    void initialize(int stage) override;

    // Grants Msg3 at a fixed robust MCS rather than at the UE's reported CQI.
    bool racschedule(inet::GHz carrierFrequency, BandLimitVector *bandLim = nullptr) override;

    // Returns zero ("not scheduled") while a retransmission grant for this process is
    // already in flight.
    unsigned int schedulePerAcidRtx(MacNodeId nodeId, GHz carrierFrequency, Codeword cw, unsigned char acid,
            std::vector<BandLimit> *bandLim = nullptr, Remote antenna = MACRO, bool limitBl = false) override;

  public:
    // Ends the effect of racschedule() on the AMC. Called once this slot's grants are sent.
    void restoreTxParams();
};

} //namespace

#endif // _NTNSCHEDULER_GNB_UL_H_
