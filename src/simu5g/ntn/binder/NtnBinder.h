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

#ifndef _NTNBINDER_H_
#define _NTNBINDER_H_

#include <map>

#include <inet/common/ModuleRefByPar.h>

#include "simu5g/common/LteCommon.h"
#include "simu5g/common/binder/Binder.h"

namespace simu5g {

using namespace omnetpp;

class GeographicReferenceSystem;

/**
 * The transparent satellite path a gNodeB serves its cell through.
 */
struct GnbNtnAssociation
{
    MacNodeId gnbId = NODEID_NONE;
    MacNodeId ntnGatewayId = NODEID_NONE;
    MacNodeId satelliteId = NODEID_NONE;

    // Bounds the cell places on the satellite geometry it is willing to use, kept here so that
    // everything derived from them, at the gNodeB and at its UEs, reads one set of values
    double minElevation = 0;            // deg
    double minSatelliteAltitude = 0;    // m

    std::string str() const;
    friend std::ostream& operator<<(std::ostream& os, const GnbNtnAssociation& a) { return os << a.str(); }
};

/**
 * Global holder of the NTN-specific network state, separate from the core Binder.
 *
 * It keeps the registered NTN gateways and satellites, which are not nodes of the
 * core Binder as they have no protocol stack above the PHY, and the gateway and
 * satellite each gNodeB is associated with. The round-trip delays of the cells and
 * of their UEs are derived from these associations.
 *
 * It listens to the Binder's node-unregistered notification, to drop the
 * association of a gNodeB that leaves mid-simulation.
 */
class NtnBinder : public cSimpleModule, public cListener
{
  private:
    // reference to the core Binder, used for node lookups
    inet::ModuleRefByPar<Binder> binder_;

    // the registered NTN gateways and satellites, told apart by the range of their ids
    std::map<MacNodeId, opp_component_ptr<cModule>> relayNodes_;

    // by gNodeB
    std::map<MacNodeId, GnbNtnAssociation> gnbAssociations_;

    // Worst-case round-trip delay by gNodeB, computed at the first query. It depends on the altitude
    // of the satellite but not on where it currently is, so it is constant for a circular orbit.
    // An eccentric orbit would need it to be computed again from time to time.
    std::map<MacNodeId, simtime_t> cellRoundTripDelays_;

  protected:
    void initialize() override;
    void handleMessage(cMessage *msg) override {}

    void receiveSignal(cComponent *source, simsignal_t signalID, intval_t nodeId, cObject *details) override;

    virtual void registerRelayNode(MacNodeId id, cModule *module, RanNodeType type);
    virtual void unregisterRelayNode(MacNodeId id, RanNodeType type);

    // The only gateway of a satellite's associations, or the only satellite of a gateway's
    virtual MacNodeId getOnlyPeer(MacNodeId relayId, MacNodeId GnbNtnAssociation::*own, MacNodeId GnbNtnAssociation::*peer) const;

    // Position of the radio that a node uses on the service link or on the feeder link
    virtual const inet::Coord& getRadioPosition(MacNodeId nodeId, bool serviceLink);
    virtual inet::Coord getRadioEcefPosition(MacNodeId nodeId, bool serviceLink);

    virtual GeographicReferenceSystem *getReferenceSystem() const;
    virtual simtime_t computeCellRoundTripDelay(const GnbNtnAssociation& association);

  public:
    virtual void registerSatellite(MacNodeId satelliteId, cModule *module) { registerRelayNode(satelliteId, module, SATELLITE_NODE); }
    virtual void registerNtnGateway(MacNodeId gatewayId, cModule *module) { registerRelayNode(gatewayId, module, NTN_GATEWAY_NODE); }

    /** Also removes the associations that use the node. */
    virtual void unregisterSatellite(MacNodeId satelliteId) { unregisterRelayNode(satelliteId, SATELLITE_NODE); }
    virtual void unregisterNtnGateway(MacNodeId gatewayId) { unregisterRelayNode(gatewayId, NTN_GATEWAY_NODE); }

    /** The module of a registered gateway or satellite; nullptr if there is none with the given id. */
    virtual cModule *getRelayNode(MacNodeId id) const;

    /**
     * Associates a gNodeB with the gateway and the satellite it serves its cell through, replacing
     * its previous association if there is one. All three nodes must be registered.
     */
    virtual void setGnbAssociation(MacNodeId gnbId, MacNodeId gatewayId, MacNodeId satelliteId, double minElevation, double minSatelliteAltitude);

    /** The association of the given gNodeB; nullptr for a terrestrial one. */
    virtual const GnbNtnAssociation *getGnbAssociation(MacNodeId gnbId) const;

    /**
     * The satellite a gateway transmits to, and the gateway a satellite transmits to. Several
     * gNodeBs may share them, but it is an error if the node has no association, or if its
     * associations name different peers.
     */
    virtual MacNodeId getSatelliteOfGateway(MacNodeId gatewayId) const;
    virtual MacNodeId getGatewayOfSatellite(MacNodeId satelliteId) const;

    /**
     * Worst-case round-trip delay of the given cell: the longest round trip any UE it serves can
     * have, with both the service and the feeder link at the lowest elevation the cell accepts.
     * Zero for a gNodeB with no NTN association.
     *
     * Like getRoundTripDelay(), it may only be called when the radios have their positions, i.e.
     * after inet::INITSTAGE_SINGLE_MOBILITY.
     */
    virtual simtime_t getCellRoundTripDelay(MacNodeId gnbId);

    /**
     * Whether a hop with the given one-way delay is not longer than the longest service or feeder link
     * of the cell, i.e. whether the satellite is above the lowest elevation that the cell accepts. The
     * cell does not use a longer one, as its timing does not cover it. False if the cell has no
     * NTN association.
     */
    virtual bool isHopInCoverage(MacNodeId gnbId, simtime_t hopDelay) { return hopDelay <= getCellRoundTripDelay(gnbId) / 4 && getGnbAssociation(gnbId) != nullptr; }

    /**
     * Current round-trip delay between the given gNodeB and one of its UEs, from the positions of
     * the UE, the satellite and the gateway. Zero for a gNodeB with no NTN association. It follows
     * the satellite's motion.
     */
    virtual simtime_t getRoundTripDelay(MacNodeId gnbId, MacNodeId ueId);
};

} // namespace simu5g

#endif
