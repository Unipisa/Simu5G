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

#include "simu5g/ntn/phy/NtnPropagationDelay.h"

#include <cmath>

#include "simu5g/ntn/common/GeoUtils.h"
#include "simu5g/ntn/mobility/georeference/GeographicReferenceSystem.h"

namespace simu5g {

simsignal_t NtnPropagationDelay::hopPropagationDelaySignal_ = cComponent::registerSignal("ntnHopPropagationDelay");
simsignal_t NtnPropagationDelay::hopSlantRangeSignal_ = cComponent::registerSignal("ntnHopSlantRange");

void NtnPropagationDelay::initialize(cComponent *owner, GeographicReferenceSystem *referenceSystem)
{
    if (referenceSystem == nullptr)
        throw cRuntimeError(owner, "NtnPropagationDelay::initialize(): the network has no GeographicReferenceSystem");
    owner_ = owner;
    referenceSystem_ = referenceSystem;
    enabled_ = owner->par("useGeometricPropagationDelay");
    maxHopDelay_ = owner->par("maxHopPropagationDelay");
    reportThreshold_ = owner->par("propagationDelayReportThreshold");

    // A silently zero-delay NTN path is indistinguishable from a broken one
    if (!enabled_)
        EV_INFO << "NtnPropagationDelay::initialize - geometric propagation delay is DISABLED on "
                << owner->getFullPath() << "; its NTN radio hops will be instantaneous" << endl;
}

NtnPropagationDelay::Endpoint NtnPropagationDelay::resolveEndpoint(const inet::Coord& omnetPosition) const
{
    Endpoint endpoint;
    endpoint.wgs84 = referenceSystem_->wgs84FromOmnet(omnetPosition);
    endpoint.ecef = ecefFromWgs84(endpoint.wgs84);
    return endpoint;
}

simtime_t NtnPropagationDelay::computeHopDelay(const inet::Coord& txPosition, const inet::Coord& rxPosition, MacNodeId transmitterId, MacNodeId receiverId)
{
    // Note there is deliberately no horizon check here. The slant range is well defined for any
    // relative position, and whether a frame below the horizon is received is up to the channel model.
    if (!enabled_)
        return SIMTIME_ZERO;

    Endpoint transmitter = resolveEndpoint(txPosition);
    Endpoint receiver = resolveEndpoint(rxPosition);
    double range = transmitter.ecef.distance(receiver.ecef);

    if (!std::isfinite(range) || range <= 0.0)
        throw cRuntimeError(owner_.get(), "NtnPropagationDelay::computeHopDelay(): hop %hu -> %hu has a slant range of %g m, "
                "which is not a usable distance. Either the two radios are co-located, or one of their positions "
                "was never initialised.", num(transmitterId), num(receiverId), range);

    simtime_t delay = range / SPEED_OF_LIGHT;

    if (maxHopDelay_ > SIMTIME_ZERO && delay > maxHopDelay_)
        throw cRuntimeError(owner_.get(), "NtnPropagationDelay::computeHopDelay(): hop %hu -> %hu spans %g km, i.e. a one-way "
                "propagation delay of %g ms, which exceeds maxHopPropagationDelay (%g ms). Either the scenario "
                "places a radio implausibly far away, or a radio position was never initialised. Raise the "
                "parameter if the geometry is intended.",
                num(transmitterId), num(receiverId), range / 1000.0, delay.dbl() * 1000.0, maxHopDelay_.dbl() * 1000.0);

    reportHop(transmitterId, receiverId, range, delay, transmitter, receiver);

    owner_->emit(hopPropagationDelaySignal_, delay);
    owner_->emit(hopSlantRangeSignal_, range);
    return delay;
}

void NtnPropagationDelay::reportHop(MacNodeId transmitterId, MacNodeId receiverId, double range, simtime_t delay,
        const Endpoint& transmitter, const Endpoint& receiver)
{
    auto [it, inserted] = lastReportedDelay_.insert({{transmitterId, receiverId}, delay});
    if (!inserted) {
        if (reportThreshold_ > SIMTIME_ZERO && std::fabs((delay - it->second).dbl()) < reportThreshold_.dbl())
            return;
        it->second = delay;
    }

    EV_INFO << "NtnPropagationDelay::reportHop - radio hop " << transmitterId << " -> " << receiverId
            << ": slantRange[" << range / 1000.0 << "km], oneWayDelay[" << delay.dbl() * 1000.0 << "ms]";

    // The elevation is the one seen from the end that is not the satellite
    bool txIsSatellite = getNodeTypeById(transmitterId) == SATELLITE_NODE;
    bool rxIsSatellite = getNodeTypeById(receiverId) == SATELLITE_NODE;
    if (txIsSatellite != rxIsSatellite) {
        const Endpoint& terrestrial = txIsSatellite ? receiver : transmitter;
        const Endpoint& satellite = txIsSatellite ? transmitter : receiver;
        double elevation = computeElevationFromEcefEndpoints(terrestrial.wgs84, terrestrial.ecef, satellite.ecef);
        EV_INFO << ", elevation[" << elevation << "deg]";
    }

    EV_INFO << endl;
}

} // namespace simu5g
