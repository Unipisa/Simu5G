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

#ifndef _NTNPHYBASE_H_
#define _NTNPHYBASE_H_

#include "simu5g/ntn/binder/NtnBinder.h"
#include "simu5g/ntn/phy/INtnRadioEndpoint.h"
#include "simu5g/ntn/phy/NtnPropagationDelay.h"
#include "simu5g/ntn/phy/antennamodel/IAntennaModel.h"
#include "simu5g/ntn/phy/medium/NtnRadioMedium.h"
#include "simu5g/stack/phy/PhyBase.h"

namespace simu5g {

class NtnAirFrame;

/**
 * See the NED documentation of NtnPhyBase.
 */
class NtnPhyBase : public PhyBase, public INtnRadioEndpoint
{
  protected:
    bool feederLink_ = false;
    inet::ModuleRefByPar<NtnBinder> ntnBinder_;
    inet::ModuleRefByPar<IAntennaModel> antennaModel_;
    opp_component_ptr<NtnRadioMedium> ntnRadioMedium_;

    static simsignal_t ntnFrameOutOfCoverageSignal_;
    NtnPropagationDelay propagationDelay_;

  protected:
    void initialize(int stage) override;
    void initializeChannelModel() override;

    void handleAirFrame(cMessage *msg) override;
    void handleUpperMessage(cMessage *msg) override;
    void handleSelfMessage(cMessage *msg) override;

    /** Whether the satellite measures the first hop of a frame, for the receiver of the second one. */
    virtual bool isFirstHopMeasured(LtePhyFrameType type) const { return type == DATAPKT || type == BEACONPKT || type == CSIRSPKT || type == SRSPKT; }

    /** Evaluates the hop over which the frame arrived, and writes in the frame what the next nodes need. */
    virtual void evaluateHop(NtnAirFrame *frame);

    // Transmission over the feeder link and over the service link
    virtual void sendToPeerRelay(NtnAirFrame *frame);
    virtual void sendToUes(NtnAirFrame *frame);
    virtual void sendToUe(NtnAirFrame *frame, MacNodeId ueId);
    virtual void transmitOverHop(NtnAirFrame *frame, IRadioEndpoint *receiver, cGate *receiverGate);

    // A relay belongs to no cell: the frames it relays do
    MacCellId getCellId() const override { return NODEID_NONE; }

  public:
    double getTxPwr(Direction dir = UNKNOWN_DIRECTION) override { return antennaModel_->getTxPower(); }

    const IAntennaModel *getNtnAntennaModel() const override { return antennaModel_; }
    bool isFeederLinkRadio() const override { return feederLink_; }
};

} // namespace simu5g

#endif
