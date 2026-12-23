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

#ifndef _NTNPHYGNB_H_
#define _NTNPHYGNB_H_

#include "simu5g/ntn/phy/feedback/ReferenceSignals.h"
#include "simu5g/stack/phy/PhyEnb.h"

namespace simu5g {

class NtnAirFrame;

/**
 * See the NED documentation of NtnPhyGnb.
 */
class NtnPhyGnb : public PhyEnb
{
  protected:
    cGate *ntnInGate_ = nullptr;
    cGate *ntnOutGate_ = nullptr;
    ReferenceSignalTimer csiRsTimer_;

  protected:
    void initialize(int stage) override;
    void handleMessage(cMessage *msg) override;

    void sendUnicast(AirFrame *frame, simtime_t duration) override;
    void sendBroadcast(AirFrame *frame, simtime_t duration) override;
    virtual void sendToAttachedUes(AirFrame *frame, simtime_t duration);

    /** Sends the frame to the satellite, which transmits a copy to each of the UEs. */
    virtual void sendToUes(AirFrame *frame, simtime_t duration, const std::vector<MacNodeId>& ues);

    /** A frame from the radio: only the beacons of other cells can get here. */
    void handleAirFrame(cMessage *msg) override;

    /** A frame from the NTN gateway. */
    virtual void handleNtnAirFrame(NtnAirFrame *frame);

    void handleSelfMessage(cMessage *msg) override;
    virtual void sendCsiRs();

    bool handleControlPkt(UserControlInfo *lteinfo, AirFrame *frame) override;
    virtual void handleSrs(UserControlInfo *lteinfo, NtnAirFrame *frame);
    void requestFeedback(UserControlInfo *lteinfo, AirFrame *frame, inet::Packet *pkt) override;

  public:
    /** How often the UEs of the cell send their SRS; zero if they do not. */
    virtual simtime_t getSrsPeriod() const { return par("srsPeriod").intValue() * TTI; }
};

} // namespace simu5g

#endif
