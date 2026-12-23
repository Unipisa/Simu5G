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
    static simsignal_t ntnRacPreambleSignal_;
    static simsignal_t ntnRacProblemSignal_;
    static simsignal_t ntnBsrSentSignal_;
    static simsignal_t ntnPaddingBsrSentSignal_;

    inet::ModuleRefByPar<NtnBinder> ntnBinder_;

    // The grants that are not valid yet, by the time from which they are. The base class
    // knows only the one of the current slot, in schedulingGrant_
    typedef std::map<simtime_t, inet::IntrusivePtr<const LteSchedulingGrant>> HeldGrants;
    std::map<GHz, HeldGrants> heldGrants_;

    // The round-trip delay of the cell that the timers are set for, zero for those of a terrestrial cell
    simtime_t timersRoundTripDelay_ = SIMTIME_ZERO;

    // After a random access response: when Msg3 is sent (zero if the grant for it has not been received yet),
    // and until when the UE waits for the resolution of the contention (zero if it is not waiting)
    simtime_t msg3Time_ = SIMTIME_ZERO;
    simtime_t contentionResolutionDeadline_ = SIMTIME_ZERO;

    // Whether one of the BSRs waiting to be sent (bsrTriggered_) is a Regular one, for which the UE may do a random access
    bool regularBsrTriggered_ = false;

    // Timers of the BSRs, and when they expire (zero if they are not running)
    simtime_t retxBsrTimer_ = SIMTIME_ZERO;
    simtime_t retxBsrExpiry_ = SIMTIME_ZERO;
    simtime_t periodicBsrExpiry_ = SIMTIME_ZERO;

    // Whether the PDUs being made should be given an H-ARQ process with feedback
    bool feedbackPreferred_ = true;

  protected:
    void initialize(int stage) override;
    void handleSelfMessage() override;
    void macHandleGrant(cPacket *pkt) override;
    void macHandleRac(cPacket *pkt) override;
    void checkRAC() override;
    bool bufferizePacket(cPacket *pkt) override;
    void macPduMake(MacCid cid) override;
    LteHarqBufferTx *createTxHarqBuffer(MacNodeId destId, Direction dir) override;
    LteHarqBufferRx *createRxHarqBuffer(MacNodeId src, const UserControlInfo *userInfo) override;
    UnitList reserveTxHarqUnits(LteHarqBufferTx *txBuf, Direction dir) override;
    bool isUlGrantBlockedByHarq(GHz carrierFrequency) override;

    /** The MAC of the serving gNodeB, nullptr if the cell is not a satellite one. */
    virtual NtnNrMacGnb *findSatelliteCellMac() const;

    virtual void emitHarqOccupancy();

    bool isInSatelliteCell() const { return timersRoundTripDelay_ > SIMTIME_ZERO; }

    /** Counts a preamble with no success, and declares a radio link failure if it was the last one allowed. */
    virtual void handleFailedPreamble();

    /** Follows the contention resolution when a grant arrives that is valid from the given time. */
    virtual void updateContentionResolution(simtime_t grantActivationTime);

    virtual simtime_t computeContentionResolutionDeadline(simtime_t startTime) const;
    virtual bool isMsg3Nacked() const;

    /** Triggers the BSRs whose timer has expired. */
    virtual void checkBsrTimers();

    virtual void triggerRegularBsr();

    /** Puts a BSR in the space left by the data in the PDUs just made. Returns whether it did. */
    virtual bool addPaddingBsr();

    /** Abandons a random access in progress and the BSRs waiting to be sent. */
    virtual void resetRandomAccessAndBsr();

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
