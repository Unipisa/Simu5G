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

#ifndef _LTE_LTE_SCHEDULER_ENB_UL_H_
#define _LTE_LTE_SCHEDULER_ENB_UL_H_

#include "simu5g/stack/mac/scheduler/LteSchedulerEnb.h"

namespace simu5g {

/**
 * LTE eNB uplink scheduler.
 */
class LteSchedulerEnbUl : public LteSchedulerEnb
{
  protected:

    Direction getDirection() const override { return UL; }

    typedef std::map<MacNodeId, unsigned char> HarqStatus;
    typedef std::map<MacNodeId, bool> RacStatus;


    //! Uplink Synchronous H-ARQ process counter - keeps track of currently active process on connected UEs.
    std::map<GHz, HarqStatus> harqStatus_;

    //! RAC request flags: signals whether a UE shall be granted the RAC allocation
    std::map<GHz, RacStatus> racStatus_;

    void initialize(int stage) override;

  protected:

    /**
     * Checks Harq Descriptors and returns the first free codeword.
     *
     * @param id
     * @param cw
     * @return
     */
    bool checkEligibility(MacNodeId id, Codeword& cw, GHz carrierFrequency) override;

    /// Hook for scheduling additional (non-UL) retransmissions (e.g. D2D mirror HARQ),
    /// called by rtxschedule() after the UL retransmission handling.
    /// Returns the number of bytes allocated.
    virtual unsigned int scheduleAdditionalRetransmissions(GHz carrierFrequency, BandLimitVector *bandLim = nullptr);

  public:

    //! Updates HARQ descriptor current process pointer (to be called every TTI by main loop).
    virtual void updateHarqDescs();

    /// Whether a retransmission is bound to the TTI in which its H-ARQ process comes
    /// round (synchronous H-ARQ). The PDU of a failed reception is then kept until that
    /// TTI is scheduled; otherwise the retransmission is granted in the TTI of the NACK.
    virtual bool isHarqSynchronous() const { return true; }

    /// The H-ARQ process of the UE that waits for a retransmission and comes round in
    /// the TTI that is being scheduled, HARQ_NONE if there is none.
    virtual unsigned char findProcessToRetransmit(MacNodeId nodeId, GHz carrierFrequency);

    /**
     * Updates current schedule list with RAC grant responses.
     * @return TRUE if OFDM space is exhausted.
     */
    bool racschedule(GHz carrierFrequency, BandLimitVector *bandLim = nullptr) override;
    virtual void racscheduleBackground(unsigned int& racAllocatedBlocks, GHz carrierFrequency, BandLimitVector *bandLim = nullptr);

    /**
     * Updates current schedule list with HARQ retransmissions.
     * @return TRUE if OFDM space is exhausted.
     */
    bool rtxschedule(GHz carrierFrequency, BandLimitVector *bandLim = nullptr) override;

    /**
     * Schedule retransmissions for background UEs
     * @return TRUE if OFDM space is exhausted.
     */

    /**
     * signals RAC request to the scheduler (called by e/gNb)
     */
    virtual void signalRac(MacNodeId nodeId, GHz carrierFrequency)
    {
        if (racStatus_.find(carrierFrequency) == racStatus_.end()) {
            RacStatus newMap;
            racStatus_[carrierFrequency] = newMap;
        }
        racStatus_.at(carrierFrequency)[nodeId] = true;
    }

    /**
     * Schedules retransmission for the Harq Process of the given UE on a set of logical bands.
     * Each band has also assigned a band limit amount of bytes: no more than the specified
     * amount will be served on the given band for the acid.
     *
     * @param nodeId The node ID
     * @param carrierFrequency carrier frequency
     * @param cw The codeword used to serve the acid process
     * @param bands A vector of logical bands
     * @param acid The ACID
     * @return The allocated bytes. 0 if retransmission was not possible
     */
    unsigned int schedulePerAcidRtx(MacNodeId nodeId, GHz carrierFrequency, Codeword cw, unsigned char acid,
            std::vector<BandLimit> *bandLim = nullptr, Remote antenna = MACRO, bool limitBl = false) override;


    virtual void removePendingRac(MacNodeId nodeId);
};

} //namespace

#endif // _LTE_LTE_SCHEDULER_ENB_UL_H_
