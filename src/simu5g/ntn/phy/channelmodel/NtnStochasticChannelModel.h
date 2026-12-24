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

#ifndef _NTNSTOCHASTICCHANNELMODEL_H_
#define _NTNSTOCHASTICCHANNELMODEL_H_

#include <map>
#include <vector>

#include <inet/common/geometry/common/GeographicCoordinateSystem.h>

#include "simu5g/ntn/binder/NtnBinder.h"
#include "simu5g/ntn/phy/channelmodel/NtnPropagation.h"
#include "simu5g/stack/phy/channelmodel/StochasticChannelModel.h"

namespace simu5g {

class GeographicReferenceSystem;
class IAntennaModel;
class NtnRadioMedium;

/**
 * The channel model of one of the two links of a transparent satellite path (see the NED
 * documentation). The formulas are in NtnPropagation; this class applies them to the radios on the
 * medium, keeps the state of each link and assembles the SINR.
 */
class NtnStochasticChannelModel : public StochasticChannelModel
{
  protected:
    /** Where the two ends of a hop are. */
    struct HopGeometry {
        bool groundIsTransmitter = false;
        inet::GeoCoord txWgs84 = inet::GeoCoord::NIL;
        inet::GeoCoord rxWgs84 = inet::GeoCoord::NIL;
        inet::Coord txEcef;
        inet::Coord rxEcef;
        double distance = 0;     // m
        double elevation = 0;    // deg, of the satellite seen from the ground end
    };

    /** The two hops of a what-if. */
    struct WhatIfPath {
        std::vector<double> firstHopSinr;
        NtnStochasticChannelModel *secondHopModel = nullptr;
        RadioLink secondHop;
        double secondHopTxPower = 0;
    };

    struct LinkFading {
        NtnPropagation::FadingState state;
        inet::Coord groundPosition;    // where the ground end was when the state was drawn
    };

    bool feederLink_ = false;
    double linkFrequencyHz_ = 0;    // the carrier's, translated on the feeder link
    NtnPropagation propagation_;

    inet::ModuleRefByPar<NtnBinder> ntnBinder_;
    opp_component_ptr<NtnRadioMedium> ntnRadioMedium_;
    opp_component_ptr<GeographicReferenceSystem> referenceSystem_;

    std::map<ChannelEndsKey, LinkFading> fadingMap_;     // by link; the medium keeps the other state
    std::map<ChannelEndsKey, bool> satelliteVisible_;    // to report the changes only

  protected:
    HopGeometry resolveGeometry(const RadioLink& link) const;
    DeploymentScenario getScenario(const RadioLink& link) const;
    static const IAntennaModel& getAntenna(IRadioEndpoint *radio);

    // The state of a link depends on how far its ground end has moved, not on the satellite, which
    // moves by kilometers from one frame to the next
    static const Coord& getGroundPosition(const RadioLink& link, bool groundIsTransmitter) { return groundIsTransmitter ? link.txCoord : link.rxCoord; }
    static double getGroundDisplacement(const RadioLink& link, bool groundIsTransmitter, const Coord& positionA, const Coord& positionB);

    virtual bool resolveLosState(const RadioLink& link, const HopGeometry& geometry, DeploymentScenario scenario);
    virtual double resolveShadowing(const RadioLink& link, const HopGeometry& geometry, DeploymentScenario scenario, bool los);
    virtual std::vector<double> resolveFading(const RadioLink& link, const HopGeometry& geometry, DeploymentScenario scenario, bool los);
    virtual double computeAttenuation(const RadioLink& link, const HopGeometry& geometry, DeploymentScenario scenario, bool los);

    /** In Hz: 12 subcarriers, whose spacing depends on the numerology of the carrier. */
    double getResourceBlockBandwidth() const;
    std::vector<double> getBandCenterFrequencies() const;
    void reportSatelliteVisibility(const RadioLink& link, const HopGeometry& geometry);

    /** The link over which the frame arrived at the radio. */
    RadioLink receptionLink(IRadioEndpoint *radio, AirFrame *frame, UserControlInfo *lteInfo) const;

    /** Evaluates the first hop of a what-if and builds the second, at the current positions of the nodes. */
    WhatIfPath evaluateWhatIf(IRadioEndpoint *receiver, const CellularTransmission& transmission);
    RadioLink whatIfHop(const CellularTransmission& transmission, IRadioEndpoint *tx, IRadioEndpoint *rx) const;

    static std::vector<double> getFirstHopSinr(AirFrame *frame, size_t numBands);

    void emitRcvdSinr(IRadioEndpoint *radio, Direction dir, MacNodeId ueId, GHz carrierFrequency, double sinr) override;

  public:
    void initialize(int stage) override;

    bool isFeederLink() const { return feederLink_; }

    /** The power, per resource block, with which a gateway or a satellite transmits on the link. That of a UE is not of its antenna. */
    double getRelayTxPower(IRadioEndpoint *relay) const;

    /** The attenuation of one hop. */
    double getAttenuation(const RadioLink& link) override;

    /** The power received over one hop; minus infinity if the satellite is below the horizon. */
    std::vector<double> getRSRP(const RadioLink& link, double txPower) override;

    /**
     * The SINR of the hop over which the frame arrived at the radio. The satellite writes it in the
     * frame for the receiver of the second hop. 0 on the bands a data frame does not use.
     */
    std::vector<double> getSINR(IRadioEndpoint *radio, AirFrame *frame, UserControlInfo *lteInfo) override;
    std::vector<double> getSINR(const RadioLink& link, UserControlInfo *lteInfo, std::vector<double> rsrpVector) override;

    /** The SINR over both hops of a frame that carries the SINR of the first one. */
    std::vector<double> getReceptionSinr(IRadioEndpoint *radio, AirFrame *frame, UserControlInfo *lteInfo,
            const std::vector<double>& rsrpVector = {}) override;

    /** The reference signal power over both hops of a frame that carries the SINR of the first one. */
    std::vector<double> computeReceptionRsrp(IRadioEndpoint *receiver, AirFrame *frame) override;

    /**
     * A what-if between a gNodeB and a UE covers both hops, through the gateway and the satellite
     * of the cell. The relays transmit with their own power, whatever that of the gNodeB is.
     */
    std::vector<double> computeRsrp(IRadioEndpoint *receiver, const CellularTransmission& transmission) override;
    std::vector<double> computeSinr(IRadioEndpoint *receiver, const CellularTransmission& transmission) override;
};

} // namespace simu5g

#endif
