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

#include "simu5g/ntn/binder/NtnBinder.h"

#include <sstream>

#include "simu5g/ntn/common/GeoUtils.h"
#include "simu5g/ntn/mobility/georeference/GeographicReferenceSystem.h"
#include "simu5g/stack/phy/channelmodel/IRadioEndpoint.h"

namespace simu5g {

using namespace omnetpp;

Define_Module(NtnBinder);

std::string GnbNtnAssociation::str() const
{
    std::ostringstream os;
    os << "gnb=" << gnbId << " gateway=" << ntnGatewayId << " satellite=" << satelliteId
       << " minElevation=" << minElevation << "deg minSatelliteAltitude=" << minSatelliteAltitude / 1000 << "km";
    return os.str();
}

void NtnBinder::initialize()
{
    binder_.reference(this, "binderModule", true);
    binder_->subscribe(Binder::nodeUnregisteredSignal_, this);
    WATCH(gnbAssociations_);
    WATCH(cellRoundTripDelays_);
}

void NtnBinder::receiveSignal(cComponent *source, simsignal_t signalID, intval_t nodeId, cObject *details)
{
    ASSERT(signalID == Binder::nodeUnregisteredSignal_);
    gnbAssociations_.erase(MacNodeId(nodeId));
    cellRoundTripDelays_.erase(MacNodeId(nodeId));
}

void NtnBinder::registerRelayNode(MacNodeId id, cModule *module, RanNodeType type)
{
    Enter_Method_Silent();

    if (getNodeTypeById(id) != type)
        throw cRuntimeError("Cannot register node %s: macNodeId %hu is not in the range Simu5G reserves for nodes of type %s",
                module->getFullPath().c_str(), num(id), nodeTypeToA(type));
    if (!relayNodes_.emplace(id, module).second)
        throw cRuntimeError("Cannot register node %s: macNodeId %hu is already occupied", module->getFullPath().c_str(), num(id));

    EV_INFO << "Registering " << nodeTypeToA(type) << " " << module->getFullPath() << " with macNodeId " << id << endl;
}

void NtnBinder::unregisterRelayNode(MacNodeId id, RanNodeType type)
{
    Enter_Method_Silent();

    if (getNodeTypeById(id) != type || relayNodes_.erase(id) == 0)
        throw cRuntimeError("Cannot unregister macNodeId %hu: there is no node of type %s with this id", num(id), nodeTypeToA(type));

    for (auto it = gnbAssociations_.begin(); it != gnbAssociations_.end(); ) {
        if (it->second.ntnGatewayId == id || it->second.satelliteId == id) {
            cellRoundTripDelays_.erase(it->first);
            it = gnbAssociations_.erase(it);
        }
        else
            ++it;
    }
}

cModule *NtnBinder::getRelayNode(MacNodeId id) const
{
    auto it = relayNodes_.find(id);
    return it == relayNodes_.end() ? nullptr : it->second.get();
}

void NtnBinder::setGnbAssociation(MacNodeId gnbId, MacNodeId gatewayId, MacNodeId satelliteId, double minElevation, double minSatelliteAltitude)
{
    Enter_Method_Silent();

    if (getNodeTypeById(gnbId) != NODEB || !binder_->nodeExists(gnbId))
        throw cRuntimeError("Cannot create NTN association: %hu is not the id of a registered gNodeB", num(gnbId));
    if (getNodeTypeById(gatewayId) != NTN_GATEWAY_NODE || getRelayNode(gatewayId) == nullptr)
        throw cRuntimeError("Cannot create NTN association of gNodeB %hu: %hu is not the id of a registered NTN gateway", num(gnbId), num(gatewayId));
    if (getNodeTypeById(satelliteId) != SATELLITE_NODE || getRelayNode(satelliteId) == nullptr)
        throw cRuntimeError("Cannot create NTN association of gNodeB %hu: %hu is not the id of a registered satellite", num(gnbId), num(satelliteId));
    if (!(minElevation >= 0 && minElevation <= 90))
        throw cRuntimeError("The lowest elevation of the satellite of gNodeB %hu is %g degrees, and it must be from 0 to 90", num(gnbId), minElevation);

    gnbAssociations_[gnbId] = GnbNtnAssociation{gnbId, gatewayId, satelliteId, minElevation, minSatelliteAltitude};
    cellRoundTripDelays_.erase(gnbId);    // the geometry is a new one
}

const GnbNtnAssociation *NtnBinder::getGnbAssociation(MacNodeId gnbId) const
{
    auto it = gnbAssociations_.find(gnbId);
    return it == gnbAssociations_.end() ? nullptr : &it->second;
}

MacNodeId NtnBinder::getOnlyPeer(MacNodeId relayId, MacNodeId GnbNtnAssociation::*own, MacNodeId GnbNtnAssociation::*peer) const
{
    MacNodeId peerId = NODEID_NONE;
    for (const auto& [gnbId, association] : gnbAssociations_) {
        if (association.*own != relayId)
            continue;
        if (peerId != NODEID_NONE && peerId != association.*peer)
            throw cRuntimeError("%s %hu is associated with both %hu and %hu", nodeTypeToA(getNodeTypeById(relayId)),
                    num(relayId), num(peerId), num(association.*peer));
        peerId = association.*peer;
    }
    if (peerId == NODEID_NONE)
        throw cRuntimeError("No gNodeB is associated with %s %hu", nodeTypeToA(getNodeTypeById(relayId)), num(relayId));
    return peerId;
}

MacNodeId NtnBinder::getSatelliteOfGateway(MacNodeId gatewayId) const
{
    return getOnlyPeer(gatewayId, &GnbNtnAssociation::ntnGatewayId, &GnbNtnAssociation::satelliteId);
}

MacNodeId NtnBinder::getGatewayOfSatellite(MacNodeId satelliteId) const
{
    return getOnlyPeer(satelliteId, &GnbNtnAssociation::satelliteId, &GnbNtnAssociation::ntnGatewayId);
}

GeographicReferenceSystem *NtnBinder::getReferenceSystem() const
{
    GeographicReferenceSystem *referenceSystem = GeographicReferenceSystemAccess().get();
    if (referenceSystem == nullptr)
        throw cRuntimeError("The network has no GeographicReferenceSystem module, which the NTN geometry needs");
    return referenceSystem;
}

const inet::Coord& NtnBinder::getRadioPosition(MacNodeId nodeId, bool serviceLink)
{
    cModule *phy = nullptr;
    if (cModule *relayNode = getRelayNode(nodeId)) {
        // A gateway has a radio on the feeder link only: its side towards the gNodeB is wired
        cModule *nic = relayNode->getSubmodule(serviceLink ? "serviceNic" : "feederNic");
        phy = nic != nullptr ? nic->getSubmodule("phy") : nullptr;
    }
    else
        phy = binder_->getPhyByNodeId(nodeId);

    if (phy == nullptr)
        throw cRuntimeError("Node %hu has no radio on the %s link: cannot compute the round-trip delay", num(nodeId), serviceLink ? "service" : "feeder");
    return check_and_cast<IRadioEndpoint *>(phy)->getCoord();
}

inet::Coord NtnBinder::getRadioEcefPosition(MacNodeId nodeId, bool serviceLink)
{
    return ecefFromWgs84(getReferenceSystem()->wgs84FromOmnet(getRadioPosition(nodeId, serviceLink)));
}

simtime_t NtnBinder::computeCellRoundTripDelay(const GnbNtnAssociation& association)
{
    double altitude = getReferenceSystem()->wgs84FromOmnet(getRadioPosition(association.satelliteId, true)).altitude.get();

    // Also catches a call before inet::INITSTAGE_SINGLE_MOBILITY, when the position of every radio
    // is still (0,0,0): a point on the ground, which nothing else would tell from a valid one
    if (altitude < association.minSatelliteAltitude)
        throw cRuntimeError("Satellite %hu is at an altitude of %g km, below the minimum of %g km of cell %hu: either it is misplaced, "
                "or the round-trip delay was queried before the initialization of the mobility modules",
                num(association.satelliteId), altitude / 1000, association.minSatelliteAltitude / 1000, num(association.gnbId));

    // The longest service link and the longest feeder link, both traversed twice. No margin is added:
    // the timers derived from this value are rounded up to the next one TS 38.331 allows.
    double maxSlantRange = computeSlantRangeAtElevation(altitude, association.minElevation);
    simtime_t roundTripDelay = 4 * maxSlantRange / SPEED_OF_LIGHT;

    EV_INFO << "Cell " << association.gnbId << " via satellite " << association.satelliteId << " at altitude " << altitude / 1000
            << " km: worst-case slant range " << maxSlantRange / 1000 << " km at elevation " << association.minElevation
            << " deg, round-trip delay " << roundTripDelay << endl;
    return roundTripDelay;
}

simtime_t NtnBinder::getCellRoundTripDelay(MacNodeId gnbId)
{
    const GnbNtnAssociation *association = getGnbAssociation(gnbId);
    if (association == nullptr)
        return SIMTIME_ZERO;

    auto it = cellRoundTripDelays_.find(gnbId);
    if (it == cellRoundTripDelays_.end())
        it = cellRoundTripDelays_.emplace(gnbId, computeCellRoundTripDelay(*association)).first;
    return it->second;
}

simtime_t NtnBinder::getRoundTripDelay(MacNodeId gnbId, MacNodeId ueId)
{
    const GnbNtnAssociation *association = getGnbAssociation(gnbId);
    if (association == nullptr)
        return SIMTIME_ZERO;

    double serviceRange = getRadioEcefPosition(ueId, true).distance(getRadioEcefPosition(association->satelliteId, true));
    double feederRange = getRadioEcefPosition(association->satelliteId, false).distance(getRadioEcefPosition(association->ntnGatewayId, false));

    // The delay of the wired fronthaul between gNodeB and gateway, if any, is that of its channel
    return 2 * (serviceRange + feederRange) / SPEED_OF_LIGHT;
}

} // namespace simu5g
