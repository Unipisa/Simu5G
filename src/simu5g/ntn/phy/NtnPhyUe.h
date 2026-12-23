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

#ifndef _NTNPHYUE_H_
#define _NTNPHYUE_H_

#include "simu5g/ntn/binder/NtnBinder.h"
#include "simu5g/ntn/phy/INtnRadioEndpoint.h"
#include "simu5g/ntn/phy/NtnPropagationDelay.h"
#include "simu5g/ntn/phy/antennamodel/IAntennaModel.h"
#include "simu5g/ntn/phy/feedback/ReferenceSignals.h"
#include "simu5g/ntn/phy/medium/NtnRadioMedium.h"
#include "simu5g/stack/phy/PhyUe.h"

namespace simu5g {

class NtnPhyGnb;

/**
 * See the NED documentation of NtnPhyUe.
 */
class NtnPhyUe : public PhyUe, public INtnRadioEndpoint
{
  protected:
    inet::ModuleRefByPar<NtnBinder> ntnBinder_;
    inet::ModuleRefByPar<IAntennaModel> ntnAntennaModel_;
    opp_component_ptr<NtnRadioMedium> ntnRadioMedium_;

    static simsignal_t ntnFrameOutOfCoverageSignal_;
    NtnPropagationDelay propagationDelay_;

    // when the frame from the satellite that is being handled left the gNodeB; -1 if none is
    simtime_t ntnFrameTransmissionTime_ = -1;

    ReferenceSignalTimer srsTimer_;

    // whether the UE has a measurement of its serving cell to compare the other cells with
    bool servingCellMeasured_ = false;

  protected:
    void initialize(int stage) override;

    void sendUnicast(AirFrame *frame, simtime_t duration) override;
    void handleAirFrame(cMessage *msg) override;
    void frameAccepted(UserControlInfo *lteInfo) override;
    bool interceptIncomingFrame(AirFrame *frame, UserControlInfo *lteInfo) override;
    void handleSelfMessage(cMessage *msg) override;

    /** Whether the frame is a beacon of another cell that arrives before the first one of the serving satellite cell. */
    virtual bool isEarlyNeighbourBeacon(const UserControlInfo& info) const;

    virtual void handleCsiRs(AirFrame *frame, UserControlInfo *lteInfo);
    virtual void sendSrs();

    /** Sends a frame of the PHY's own to the serving cell. */
    virtual void sendToServingCell(AirFrame *frame, LtePhyFrameType type, GHz carrierFrequency);

    /** The PHY of the given cell if it is served through a satellite; nullptr if it is terrestrial. */
    virtual NtnPhyGnb *findNtnCellPhy(MacNodeId cellId) const;

  public:
    /** The model of the service link while a frame from the satellite is handled, else the terrestrial one. */
    ChannelModelBase *getChannelModel(GHz carrierFreq = GHz(0.0)) override;

    void changeServingNode(MacNodeId servingNodeId) override;
    double computeReceivedBeaconPacketRssi(AirFrame *frame, UserControlInfo *lteInfo) override;
    void sendFeedback(LteFeedbackDoubleVector fbDl, LteFeedbackDoubleVector fbUl, FeedbackRequest req) override;

    const IAntennaModel *getNtnAntennaModel() const override { return ntnAntennaModel_; }
    bool isFeederLinkRadio() const override { return false; }
};

} // namespace simu5g

#endif
