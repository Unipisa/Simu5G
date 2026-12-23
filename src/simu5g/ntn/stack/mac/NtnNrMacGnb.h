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

  protected:
    void initialize(int stage) override;
    void sendGrants(std::map<GHz, LteMacScheduleList> *scheduleList) override;
    void sendLowerPackets(cPacket *pkt) override;

    /**
     * The slot of the given carrier in which the transmissions granted now start to arrive,
     * counted from the start of the simulation.
     */
    virtual int64_t getReceptionSlot(GHz carrierFrequency);

    /** When the given UE has to transmit to be received in that slot. */
    virtual simtime_t computeGrantActivationTime(MacNodeId ueId, GHz carrierFrequency);

  public:
    /** Whether the cell is served through a satellite. */
    virtual bool isSatelliteCell() const { return ntnBinder_->getGnbAssociation(nodeId_) != nullptr; }
};

} // namespace simu5g

#endif
