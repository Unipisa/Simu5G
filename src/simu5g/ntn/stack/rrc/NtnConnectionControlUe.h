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

#ifndef _NTNCONNECTIONCONTROLUE_H_
#define _NTNCONNECTIONCONTROLUE_H_

#include <map>

#include "simu5g/ntn/binder/NtnBinder.h"
#include "simu5g/stack/ip2nic/HandoverPacketHolderUe.h"
#include "simu5g/stack/mac/LteMacUe.h"
#include "simu5g/stack/phy/feedback/LteDlFeedbackGenerator.h"
#include "simu5g/stack/rrc/ConnectionControlUe.h"

namespace simu5g {

using namespace omnetpp;

/**
 * See the NED documentation of NtnConnectionControlUe.
 */
class NtnConnectionControlUe : public ConnectionControlUe
{
  protected:
    inet::ModuleRefByPar<NtnBinder> ntnBinder_;

    simtime_t beaconCollectionTime_;

    /** Scheduled while the beacons are collected: the UE chooses its cell when it expires */
    cMessage *beaconCollectionTimer_ = nullptr;

    simtime_t servingCellTimeout_;

    /** Scheduled while the UE is in a satellite cell: the cell is lost when it expires. Each beacon of the cell restarts it */
    cMessage *servingCellTimer_ = nullptr;

    struct Measurement { double sinr; simtime_t time; };

    /** The last measurement of each other cell that the UE may go to from the serving one */
    std::map<MacNodeId, Measurement> measuredCells_;

  protected:
    void initialize(int stage) override;
    void handleMessage(cMessage *msg) override;

    virtual bool isSatelliteCell(MacNodeId cellId) const { return ntnBinder_->getGnbAssociation(cellId) != nullptr; }

    virtual bool isHandoverInProgress() const { return handoverStarter_->isScheduled() || handoverTrigger_ != nullptr; }

    virtual void servingCellMeasured(double sinr);
    virtual void otherCellMeasured(MacNodeId cellId, double sinr);

    /** Whether the cell is better than the serving one by the hysteresis; any is if the serving one is lost or there is none. */
    virtual bool isBetterThanServingCell(double sinr) const { return sinr > servingNodeRssi_ + hysteresisThreshold_; }

    virtual void startBeaconCollection();
    virtual void restartServingCellTimer();

    /** The beacons of the serving cell have stopped: leaves it for the best of the other cells, or detaches. */
    virtual void servingCellSilent();

    /** Has any other cell be better than the serving one. */
    virtual void servingCellLost();

    /**
     * Hands over to the best of the cells measured since the given time, if it is better than the serving one.
     * If the serving one is lost, all the cells measured within servingCellTimeout count.
     */
    virtual void chooseCell(simtime_t since);

    /** Adds the round trip of the new cell to the time that the attachment takes. */
    void startHandover() override;
    void doHandover() override;

  public:
    ~NtnConnectionControlUe() override;

    void beaconReceived(AirFrame *frame, UserControlInfo *lteInfo) override;
    void forceHandover() override;
};

} // namespace simu5g

#endif
