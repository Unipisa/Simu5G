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

#ifndef _NTNNRMACGNB_H_
#define _NTNNRMACGNB_H_

#include <map>
#include <vector>

#include <inet/common/ModuleRefByPar.h>

#include "simu5g/ntn/binder/NtnBinder.h"
#include "simu5g/stack/mac/NrMacGnb.h"

namespace simu5g {

/**
 * See the NED documentation of NtnNrMacGnb.
 */
class NtnNrMacGnb : public NrMacGnb
{
  protected:
    static simsignal_t ntnGrantActivationLeadSignal_;

    inet::ModuleRefByPar<NtnBinder> ntnBinder_;

    // Whether each H-ARQ process of a satellite cell has feedback, for downlink and for uplink data
    std::vector<bool> dlHarqFeedback_;
    std::vector<bool> ulHarqFeedback_;

    // Whether the PDUs being made should be given a process with feedback
    bool feedbackPreferred_ = true;

    // Until when the uplink processes of each UE on each carrier are taken by the grants sent so far
    std::map<MacNodeId, std::map<GHz, std::vector<simtime_t>>> ulHarqBusyUntil_;

  protected:
    void initialize(int stage) override;
    void handleSelfMessage() override;
    void macPduMake(MacCid cid) override;
    LteHarqBufferTx *createTxHarqBuffer(MacNodeId destId) override;
    LteHarqBufferRx *createRxHarqBuffer(MacNodeId src, const UserControlInfo *userInfo) override;
    void sendGrants(std::map<GHz, LteMacScheduleList> *scheduleList) override;
    void sendLowerPackets(cPacket *pkt) override;

    /**
     * The slot of the given carrier in which the transmissions granted now start to arrive,
     * counted from the start of the simulation.
     */
    virtual int64_t getReceptionSlot(GHz carrierFrequency);

    /** Takes an uplink H-ARQ process of the UE for a grant that is being sent. */
    virtual void bookUlHarqProcess(MacNodeId ueId, GHz carrierFrequency);

    /** When the given UE has to transmit to be received in that slot. */
    virtual simtime_t computeGrantActivationTime(MacNodeId ueId, GHz carrierFrequency);

  public:
    /** Whether the cell is served through a satellite. */
    virtual bool isSatelliteCell() const { return ntnBinder_->getGnbAssociation(nodeId_) != nullptr; }

    /**
     * Whether each H-ARQ process has feedback, for the data in the given direction. The UEs of a
     * satellite cell take the configuration of the processes from here.
     */
    virtual const std::vector<bool>& getHarqFeedback(Direction dir) const { return dir == UL ? ulHarqFeedback_ : dlHarqFeedback_; }

    /** The longest time that a PDU and its H-ARQ feedback take to travel, without that for decoding. */
    virtual simtime_t getHarqRoundTripDelay();

    /** Whether the UE will have a free uplink H-ARQ process for a grant sent now. */
    virtual bool hasFreeUlHarqProcess(MacNodeId ueId, GHz carrierFrequency) const;

    void deleteQueues(MacNodeId nodeId) override;
};

} // namespace simu5g

#endif
