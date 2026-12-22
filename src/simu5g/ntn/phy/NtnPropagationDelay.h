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

#ifndef _NTNPROPAGATIONDELAY_H_
#define _NTNPROPAGATIONDELAY_H_

#include <map>
#include <utility>

#include <omnetpp.h>

#include <inet/common/geometry/common/Coord.h>
#include <inet/common/geometry/common/GeographicCoordinateSystem.h>

#include "simu5g/common/LteCommon.h"

namespace simu5g {

using namespace omnetpp;

class GeographicReferenceSystem;

/**
 * Computes the propagation delay of the radio hops of a transparent satellite path,
 * on behalf of the PHY that sends the frames.
 *
 * The owner declares the parameters useGeometricPropagationDelay, maxHopPropagationDelay
 * and propagationDelayReportThreshold, and the signals ntnHopPropagationDelay and
 * ntnHopSlantRange.
 */
class NtnPropagationDelay
{
  private:
    // One radio's position in the two frames this class needs: WGS84 for the elevation
    // report, ECEF for the range.
    struct Endpoint {
        inet::GeoCoord wgs84 = inet::GeoCoord::NIL;
        inet::Coord ecef;
    };

    opp_component_ptr<cComponent> owner_;
    GeographicReferenceSystem *referenceSystem_ = nullptr;
    bool enabled_ = true;
    simtime_t maxHopDelay_;
    simtime_t reportThreshold_;
    std::map<std::pair<MacNodeId, MacNodeId>, simtime_t> lastReportedDelay_;

    static simsignal_t hopPropagationDelaySignal_;
    static simsignal_t hopSlantRangeSignal_;

    Endpoint resolveEndpoint(const inet::Coord& omnetPosition) const;

    // Reports a hop the first time it is used, and afterwards only once its delay has moved
    // by more than reportThreshold_.
    void reportHop(MacNodeId transmitterId, MacNodeId receiverId, double range, simtime_t delay,
            const Endpoint& transmitter, const Endpoint& receiver);

  public:
    /** To be called from the owner's initialize(), at INITSTAGE_LOCAL. */
    void initialize(cComponent *owner, GeographicReferenceSystem *referenceSystem);

    /**
     * One-way light time between two radios at the given positions, in the coordinates of the
     * simulation. Reports the hop and emits the per-hop statistics. Zero when disabled. It is an
     * error if the range is zero or not finite, or if the delay exceeds maxHopPropagationDelay.
     */
    simtime_t computeHopDelay(const inet::Coord& txPosition, const inet::Coord& rxPosition, MacNodeId transmitterId, MacNodeId receiverId);
};

} // namespace simu5g

#endif
