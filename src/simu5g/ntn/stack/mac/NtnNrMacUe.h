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

#ifndef _NTNNRMACUE_H_
#define _NTNNRMACUE_H_

#include <map>

#include <inet/common/ModuleRefByPar.h>

#include "simu5g/ntn/binder/NtnBinder.h"
#include "simu5g/stack/mac/NrMacUe.h"
#include "simu5g/stack/mac/packet/LteSchedulingGrant.h"

namespace simu5g {

class NtnNrMacGnb;

/**
 * See the NED documentation of NtnNrMacUe.
 */
class NtnNrMacUe : public NrMacUe
{
  protected:
    static simsignal_t ntnGrantHoldTimeSignal_;
    static simsignal_t ntnHeldGrantsSignal_;
    static simsignal_t ntnGrantDroppedSignal_;
    static simsignal_t ntnHarqTxOccupancySignal_;
    static simsignal_t ntnHarqTxStallSignal_;

    inet::ModuleRefByPar<NtnBinder> ntnBinder_;

    // The grants that are not valid yet, by the time from which they are. The base class
    // knows only the one of the current slot, in schedulingGrant_
    typedef std::map<simtime_t, inet::IntrusivePtr<const LteSchedulingGrant>> HeldGrants;
    std::map<GHz, HeldGrants> heldGrants_;

    // The round-trip delay of the cell that the timers are set for, zero for those of a terrestrial cell
    simtime_t timersRoundTripDelay_ = SIMTIME_ZERO;

    // Whether the PDUs being made should be given an H-ARQ process with feedback
    bool feedbackPreferred_ = true;

  protected:
    void initialize(int stage) override;
    void handleSelfMessage() override;
    void macHandleGrant(cPacket *pkt) override;
    void macPduMake(MacCid cid) override;
    LteHarqBufferTx *createTxHarqBuffer(MacNodeId destId, Direction dir) override;
    LteHarqBufferRx *createRxHarqBuffer(MacNodeId src, const UserControlInfo *userInfo) override;
    UnitList reserveTxHarqUnits(LteHarqBufferTx *txBuf, Direction dir) override;
    bool isUlGrantBlockedByHarq(GHz carrierFrequency) override;

    /** The MAC of the serving gNodeB, nullptr if the cell is not a satellite one. */
    virtual NtnNrMacGnb *findSatelliteCellMac() const;

    virtual void emitHarqOccupancy();

    /** Sets the timers of the random access and of the BSR for the cell that serves the UE. */
    virtual void updateTimers();

    /** Makes the grants for the current slot available to the base class. */
    virtual void activateGrants();

  public:
    void deleteQueues(MacNodeId nodeId) override;
    void doHandover(MacNodeId targetEnb) override;
};

} // namespace simu5g

#endif
