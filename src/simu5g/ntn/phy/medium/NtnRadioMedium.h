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

#ifndef _NTNRADIOMEDIUM_H_
#define _NTNRADIOMEDIUM_H_

#include <map>

#include <inet/common/ModuleRefByPar.h>

#include "simu5g/ntn/binder/NtnBinder.h"
#include "simu5g/stack/phy/medium/CellularRadioMedium.h"

namespace simu5g {

class NtnAirFrame;
class NtnStochasticChannelModel;

/**
 * See the NED documentation of NtnRadioMedium.
 */
class NtnRadioMedium : public CellularRadioMedium
{
  public:
    /**
     * A random variable of a satellite link, whose distribution does not depend on the elevation, and
     * where the ground end was when it was drawn.
     */
    struct LinkDeviate
    {
        inet::Coord groundPosition;
        double value = 0;
    };
    typedef std::map<ChannelEndsKey, LinkDeviate> LinkDeviateMap;

  protected:
    inet::ModuleRefByPar<NtnBinder> ntnBinder;
    std::map<MacNodeId, IRadioEndpoint *> feederRadios; // apart from the others, as a satellite has a radio on each link
    LinkDeviateMap losDeviates;       // for all carriers: uniform in [0, 1), compared with the LOS probability
    LinkDeviateMap shadowingDeviates; // for all carriers: standard normal, multiplied by the standard deviation of the shadowing

  protected:
    void initialize(int stage) override;

    /** For a cell served through a satellite, the model of the link that ends at the receiver. */
    ChannelModelBase *getWhatIfChannelModel(IRadioEndpoint *receiver, const CellularTransmission& transmission) const override;

  public:
    void addRadio(MacNodeId nodeId, IRadioEndpoint *radio, cModule *radioModule = nullptr) override;
    void removeRadio(IRadioEndpoint *radio) override;

    /** The radio a node has on the feeder link or on the service link; nullptr if there is none. */
    virtual IRadioEndpoint *findRadioOnLink(MacNodeId nodeId, bool feederLink) const;

    /**
     * The channel model of the feeder links or of the service links on the given carrier, the
     * service one also for the feeder link; nullptr if the network has no such carrier.
     */
    virtual NtnStochasticChannelModel *getNtnChannelModel(GHz carrierFrequency, bool feederLink) const;

    /**
     * Whether the reception of a frame can be evaluated: not if the node that transmitted it on the
     * given link, or the gNodeB of its cell, has left the network while the frame was in the air.
     */
    virtual bool isReceptionPossible(const NtnAirFrame *frame, bool feederLink) const;

    LinkDeviateMap& getLosDeviates() { return losDeviates; }
    LinkDeviateMap& getShadowingDeviates() { return shadowingDeviates; }

    std::vector<double> computeReceptionRsrp(IRadioEndpoint *receiver, AirFrame *frame) override;
};

} // namespace simu5g

#endif
