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

#include "simu5g/ntn/phy/channelmodel/NtnStochasticChannelModel.h"

#include <cmath>
#include <numeric>

#include "simu5g/ntn/common/GeoUtils.h"
#include "simu5g/ntn/mobility/georeference/GeographicReferenceSystem.h"
#include "simu5g/ntn/phy/INtnRadioEndpoint.h"
#include "simu5g/ntn/phy/antennamodel/AntennaPointing.h"
#include "simu5g/ntn/phy/medium/NtnRadioMedium.h"
#include "simu5g/ntn/phy/packet/NtnAirFrame_m.h"
#include "simu5g/stack/phy/radio/CellularReceiver.h"

namespace simu5g {

using namespace omnetpp;
using inet::Coord;

Define_Module(NtnStochasticChannelModel);

void NtnStochasticChannelModel::initialize(int stage)
{
    StochasticChannelModel::initialize(stage);
    if (stage == inet::INITSTAGE_LOCAL) {
        feederLink_ = par("feederLink");
        useBuildingPenetrationHighLossModel_ = par("useBuildingPenetrationHighLossModel");

        // The medium looks for the transmissions of the slot in which a frame arrives, while those that
        // arrive together left as many slots earlier as each propagation delay lasts
        for (const char *name : { "uplinkInterference", "downlinkInterference", "bgCellInterference", "extCellInterference" })
            if (par(name))
                throw cRuntimeError("The '%s' parameter is not supported on satellite links: the interference is computed from the "
                        "transmissions of the current slot, regardless of the propagation delay, and would come from the wrong ones. "
                        "To enable it for the terrestrial links only, set it on the channelModel and nrChannelModel submodules of the medium", name);
    }
    else if (stage == INITSTAGE_SIMU5G_POSTLOCAL) {
        ntnBinder_.reference(this, "ntnBinderModule", true);
        ntnRadioMedium_ = check_and_cast<NtnRadioMedium *>(radioMedium_.get());
        referenceSystem_ = GeographicReferenceSystemAccess().get();
        if (referenceSystem_ == nullptr)
            throw cRuntimeError("The network has no GeographicReferenceSystem module, which the NTN geometry needs");

        linkFrequencyHz_ = carrierFrequencyHz_ + par("frequencyOffset").doubleValue();
        if (linkFrequencyHz_ <= 0)
            throw cRuntimeError("The frequencyOffset parameter gives the link a frequency of %g GHz", linkFrequencyHz_ / 1e9);
        propagation_ = NtnPropagation(linkFrequencyHz_);
    }
}

NtnStochasticChannelModel::HopGeometry NtnStochasticChannelModel::resolveGeometry(const RadioLink& link) const
{
    bool txIsSatellite = getNodeTypeById(link.txId) == SATELLITE_NODE;
    bool rxIsSatellite = getNodeTypeById(link.rxId) == SATELLITE_NODE;
    if (txIsSatellite == rxIsSatellite)
        throw cRuntimeError("Exactly one end of a satellite link must be a satellite, but the link is from node %hu to node %hu", num(link.txId), num(link.rxId));

    HopGeometry geometry;
    geometry.groundIsTransmitter = rxIsSatellite;
    geometry.txWgs84 = referenceSystem_->wgs84FromOmnet(link.txCoord);
    geometry.rxWgs84 = referenceSystem_->wgs84FromOmnet(link.rxCoord);
    geometry.txEcef = ecefFromWgs84(geometry.txWgs84);
    geometry.rxEcef = ecefFromWgs84(geometry.rxWgs84);
    geometry.distance = geometry.txEcef.distance(geometry.rxEcef);
    geometry.elevation = geometry.groundIsTransmitter
        ? computeElevationFromEcefEndpoints(geometry.txWgs84, geometry.txEcef, geometry.rxEcef)
        : computeElevationFromEcefEndpoints(geometry.rxWgs84, geometry.rxEcef, geometry.txEcef);
    return geometry;
}

DeploymentScenario NtnStochasticChannelModel::getScenario(const RadioLink& link) const
{
    // as for the terrestrial links, the scenario is that of the cell
    IRadioEndpoint *cell = radioMedium_->findRadio(link.cellId);
    if (cell == nullptr)
        throw cRuntimeError("The link from node %hu to node %hu cannot be evaluated: its cell %hu, whose scenario it takes, is not on the medium",
                num(link.txId), num(link.rxId), num(link.cellId));
    DeploymentScenario scenario = cell->getDeploymentScenario();
    if (!NtnPropagation::isNtnScenario(scenario))
        throw cRuntimeError("The 'scenario' parameter of gNodeB %hu must be one of the NTN_ ones, as its cell is served through a satellite", num(link.cellId));
    return scenario;
}

const IAntennaModel& NtnStochasticChannelModel::getAntenna(IRadioEndpoint *radio)
{
    auto *ntnRadio = dynamic_cast<INtnRadioEndpoint *>(radio);
    const IAntennaModel *antenna = ntnRadio != nullptr ? ntnRadio->getNtnAntennaModel() : nullptr;
    if (antenna == nullptr)
        throw cRuntimeError("Node %hu has no antenna for the satellite link", num(radio->getMacNodeId()));
    return *antenna;
}

double NtnStochasticChannelModel::getGroundDisplacement(const RadioLink& link, bool groundIsTransmitter, const Coord& positionA, const Coord& positionB)
{
    long groundEnd = groundIsTransmitter ? link.txEnd() : link.rxEnd();
    return getGroundPosition(link, groundIsTransmitter).distance(groundEnd == link.stateKey().a ? positionA : positionB);
}

bool NtnStochasticChannelModel::resolveLosState(const RadioLink& link, const HopGeometry& geometry, DeploymentScenario scenario)
{
    if (scenario == NTN_OPEN)
        return true;
    if (!dynamicLos_)
        return fixedLos_;

    auto [it, inserted] = losMap().emplace(link.stateKey(), ChannelState::LosSample());
    ChannelState::LosSample& sample = it->second;
    if (inserted || getGroundDisplacement(link, geometry.groundIsTransmitter, sample.positionA, sample.positionB) > correlationDistance_) {
        sample.positionA = link.positionA();
        sample.positionB = link.positionB();
        sample.los = uniform(0.0, 1.0) <= NtnPropagation::computeLosProbability(scenario, geometry.elevation);
    }
    return sample.los;
}

double NtnStochasticChannelModel::resolveShadowing(const RadioLink& link, const HopGeometry& geometry, DeploymentScenario scenario, bool los)
{
    if (!shadowing_ || scenario == NTN_OPEN)
        return 0.0;

    double stdDev = propagation_.getShadowingStdDev(scenario, geometry.elevation, los);
    auto it = shadowingMap().find(link.stateKey());
    if (it == shadowingMap().end())
        it = shadowingMap().emplace(link.stateKey(), ShadowingSample{simTime(), link.positionA(), link.positionB(), normal(0.0, stdDev)}).first;
    else {
        double space = getGroundDisplacement(link, geometry.groundIsTransmitter, it->second.positionA, it->second.positionB);
        if (space > correlationDistance_) {
            double a = std::exp(-0.5 * (space / correlationDistance_));
            double shadowing = a * it->second.value + std::sqrt(1 - a * a) * normal(0.0, stdDev);
            it->second = ShadowingSample{simTime(), link.positionA(), link.positionB(), shadowing};
        }
    }
    return it->second.value;
}

double NtnStochasticChannelModel::getResourceBlockBandwidth() const
{
    return 12.0 * 15000.0 * (1u << getNumerologyIndex());
}

double NtnStochasticChannelModel::getRelayTxPower(IRadioEndpoint *relay) const
{
    return getAntenna(relay).getTxPower(getResourceBlockBandwidth());
}

std::vector<double> NtnStochasticChannelModel::getBandCenterFrequencies() const
{
    double bandWidth = getResourceBlockBandwidth();
    double centerOffset = 0.5 * (numBands_ - 1);
    std::vector<double> frequencies(numBands_);
    for (unsigned int i = 0; i < numBands_; ++i)
        frequencies[i] = linkFrequencyHz_ + (i - centerOffset) * bandWidth;
    return frequencies;
}

std::vector<double> NtnStochasticChannelModel::resolveFading(const RadioLink& link, const HopGeometry& geometry, DeploymentScenario scenario, bool los)
{
    if (!fading_ || scenario == NTN_OPEN)
        return std::vector<double>(numBands_, 0.0);

    const Coord& groundPosition = getGroundPosition(link, geometry.groundIsTransmitter);
    auto [it, inserted] = fadingMap_.try_emplace(link.stateKey());
    LinkFading& fading = it->second;
    if (inserted || !propagation_.isFadingStateValid(fading.state, scenario, geometry.elevation, los)
        || fading.groundPosition.distance(groundPosition) > NtnPropagation::getFadingCorrelationDistance(scenario, los))
    {
        // TODO only the speed of the ground end counts, not that of the satellite
        double speed = (geometry.groundIsTransmitter ? link.txRadio : link.rxRadio)->getSpeed();
        double maxDoppler = speed * linkFrequencyHz_ / SPEED_OF_LIGHT;
        fading.state = propagation_.drawFadingState(this, scenario, geometry.elevation, los, maxDoppler, link.startTime);
        fading.groundPosition = groundPosition;
    }
    return NtnPropagation::computeFadingGain(fading.state, link.startTime, getBandCenterFrequencies());
}

double NtnStochasticChannelModel::computeAttenuation(const RadioLink& link, const HopGeometry& geometry, DeploymentScenario scenario, bool los)
{
    IRadioEndpoint *groundEnd = geometry.groundIsTransmitter ? link.txRadio : link.rxRadio;
    double pathLoss = propagation_.computePathLoss(scenario, geometry.distance, geometry.elevation, los);
    double penetrationLoss = scenario != NTN_OPEN && groundEnd->isInsideBuilding()
        ? propagation_.computeBuildingPenetrationLoss(geometry.elevation, groundEnd->getPenetrationLossDeviate(), useBuildingPenetrationHighLossModel_)
        : 0.0;
    double atmosphericLoss = propagation_.computeAtmosphericLoss(geometry.elevation);
    double scintillationLoss = propagation_.computeScintillationLoss(geometry.elevation);
    double shadowing = resolveShadowing(link, geometry, scenario, los);

    EV_DEBUG << "NtnStochasticChannelModel: link " << link.linkKey << " at " << linkFrequencyHz_ / 1e9 << " GHz, distance " << geometry.distance / 1000
             << " km, elevation " << geometry.elevation << " deg, " << (los ? "LOS" : "NLOS") << ": path loss " << pathLoss << " dB, building penetration "
             << penetrationLoss << " dB, atmosphere " << atmosphericLoss << " dB, scintillation " << scintillationLoss << " dB, shadowing " << shadowing << " dB" << endl;
    return pathLoss + penetrationLoss + atmosphericLoss + scintillationLoss + shadowing;
}

double NtnStochasticChannelModel::getAttenuation(const RadioLink& link)
{
    HopGeometry geometry = resolveGeometry(link);
    DeploymentScenario scenario = getScenario(link);
    return computeAttenuation(link, geometry, scenario, resolveLosState(link, geometry, scenario));
}

void NtnStochasticChannelModel::reportSatelliteVisibility(const RadioLink& link, const HopGeometry& geometry)
{
    bool visible = geometry.elevation >= 0.0;
    auto [it, inserted] = satelliteVisible_.emplace(link.stateKey(), visible);
    if (!inserted && it->second == visible)
        return;
    it->second = visible;

    MacNodeId groundId = geometry.groundIsTransmitter ? link.txId : link.rxId;
    EV_INFO << "NtnStochasticChannelModel: the satellite is " << (visible ? "above" : "below") << " the horizon of node " << groundId
            << ", elevation " << geometry.elevation << " deg" << (visible ? "" : ". Nothing can be received until it rises") << endl;
}

std::vector<double> NtnStochasticChannelModel::getRSRP(const RadioLink& link, double txPower)
{
    if (link.txRadio == nullptr || link.rxRadio == nullptr)
        throw cRuntimeError("The link from node %hu to node %hu has an end that is not a radio on the medium", num(link.txId), num(link.rxId));

    HopGeometry geometry = resolveGeometry(link);
    reportSatelliteVisibility(link, geometry);
    if (geometry.elevation < 0.0)
        return std::vector<double>(numBands_, -INFINITY);

    const IAntennaModel& txAntenna = getAntenna(link.txRadio);
    const IAntennaModel& rxAntenna = getAntenna(link.rxRadio);
    double txAngle, rxAngle;
    if (geometry.groundIsTransmitter) {
        txAngle = computeGroundAntennaOffAxisAngle(txAntenna, geometry.txEcef, geometry.txWgs84, geometry.rxEcef);
        rxAngle = computeSatelliteAntennaOffAxisAngle(rxAntenna, geometry.rxEcef, geometry.txEcef);
    }
    else {
        txAngle = computeSatelliteAntennaOffAxisAngle(txAntenna, geometry.txEcef, geometry.rxEcef);
        rxAngle = computeGroundAntennaOffAxisAngle(rxAntenna, geometry.rxEcef, geometry.rxWgs84, geometry.txEcef);
    }
    double txGain = txAntenna.computeTxGain(txAngle, linkFrequencyHz_) - txAntenna.getTxFeederLoss();
    double rxGain = rxAntenna.computeRxGain(rxAngle, linkFrequencyHz_) - rxAntenna.getRxFeederLoss() - rxAntenna.getRxLumpedLoss();

    DeploymentScenario scenario = getScenario(link);
    bool los = resolveLosState(link, geometry, scenario);
    double attenuation = computeAttenuation(link, geometry, scenario, los);
    double rxPower = txPower + txGain - attenuation + rxGain;
    EV_DEBUG << "NtnStochasticChannelModel: link " << link.linkKey << ": transmit power " << txPower << " dBm, transmitter gain " << txGain
             << " dB, attenuation " << attenuation << " dB, receiver gain " << rxGain << " dB, received power " << rxPower << " dBm" << endl;

    std::vector<double> rsrp = resolveFading(link, geometry, scenario, los);
    for (double& value : rsrp)
        value += rxPower;
    return rsrp;
}

std::vector<double> NtnStochasticChannelModel::getSINR(const RadioLink& link, UserControlInfo *lteInfo, std::vector<double> rsrpVector)
{
    // noise over one resource block
    const IAntennaModel& antenna = getAntenna(link.rxRadio);
    double noise = antenna.getThermalNoise(getResourceBlockBandwidth()) + antenna.getNoiseFigure();

    RbMap rbmap = lteInfo->getGrantedBlocks();
    for (unsigned int i = 0; i < numBands_; i++) {
        bool used = lteInfo->getFrameType() != DATAPKT || rbmap[MACRO][i] != 0;
        rsrpVector[i] = used ? rsrpVector[i] - noise : 0.0;
    }
    return rsrpVector;
}

RadioLink NtnStochasticChannelModel::receptionLink(IRadioEndpoint *radio, AirFrame *frame, UserControlInfo *lteInfo) const
{
    Direction dir = lteInfo->getDirection();
    if (dir != DL && dir != UL)
        throw cRuntimeError("A frame in direction %s cannot be received over a satellite link", dirToA(dir).c_str());
    auto *ntnFrame = dynamic_cast<NtnAirFrame *>(frame);
    if (ntnFrame == nullptr || ntnFrame->getRadioTransmitterId() == NODEID_NONE)
        throw cRuntimeError("Frame '%s' does not name the node that transmitted it on the satellite link", frame->getName());

    RadioLink link;
    link.startTime = receptionStartTime(frame);
    link.dir = dir;
    link.txIsBaseStation = dir == DL;
    link.txId = ntnFrame->getRadioTransmitterId();
    link.rxId = radio->getMacNodeId();
    link.txCoord = transmissionStartPosition(frame);
    link.rxCoord = receptionPosition(radio, frame);
    link.txRadio = ntnRadioMedium_->findRadioOnLink(link.txId, feederLink_);
    link.rxRadio = radio;
    link.stateNodeId = getNodeTypeById(link.txId) == SATELLITE_NODE ? link.rxId : link.txId;
    link.linkKey = LinkKey(link.txId, link.rxId);
    link.cellId = dir == DL ? lteInfo->getSourceId() : lteInfo->getDestId();
    return link;
}

std::vector<double> NtnStochasticChannelModel::getSINR(IRadioEndpoint *radio, AirFrame *frame, UserControlInfo *lteInfo)
{
    RadioLink link = receptionLink(radio, frame, lteInfo);
    return getSINR(link, lteInfo, getRSRP(link, lteInfo->getTxPower()));
}

std::vector<double> NtnStochasticChannelModel::getFirstHopSinr(AirFrame *frame, size_t numBands)
{
    // Going on with the last hop alone would give a plausible but optimistic result
    auto *ntnFrame = dynamic_cast<NtnAirFrame *>(frame);
    if (ntnFrame == nullptr || !ntnFrame->hasRelayHopSinr())
        throw cRuntimeError("Frame '%s' does not carry the SINR of its first hop, which the satellite must evaluate", frame->getName());
    std::vector<double> sinr = ntnFrame->getRelayHopSinrVector();
    if (sinr.size() != numBands)
        throw cRuntimeError("Frame '%s' carries the SINR of its first hop on %d bands instead of %d", frame->getName(), (int)sinr.size(), (int)numBands);
    return sinr;
}

std::vector<double> NtnStochasticChannelModel::getReceptionSinr(IRadioEndpoint *radio, AirFrame *frame, UserControlInfo *lteInfo,
        const std::vector<double>& rsrpVector)
{
    std::vector<double> firstHopSinr = getFirstHopSinr(frame, numBands_);
    std::vector<double> sinr = getSINR(radio, frame, lteInfo);
    RbMap rbmap = lteInfo->getGrantedBlocks();
    for (unsigned int i = 0; i < numBands_; i++) {
        if (lteInfo->getFrameType() == DATAPKT && rbmap[MACRO][i] == 0)
            continue;
        double secondHopSinr = sinr[i];
        sinr[i] = NtnPropagation::combineHopSinr(firstHopSinr[i], secondHopSinr);
        EV_DEBUG << "NtnStochasticChannelModel: band " << i << ": SINR " << firstHopSinr[i] << " dB on the first hop, " << secondHopSinr
                 << " dB on the second, " << sinr[i] << " dB over both" << endl;
    }
    return sinr;
}

std::vector<double> NtnStochasticChannelModel::computeReceptionRsrp(IRadioEndpoint *receiver, AirFrame *frame)
{
    auto *lteInfo = check_and_cast<UserControlInfo *>(frame->getControlInfo());
    std::vector<double> firstHopSinr = getFirstHopSinr(frame, numBands_);
    std::vector<double> rsrp = getRSRP(receptionLink(receiver, frame, lteInfo), lteInfo->getTxPower());
    for (unsigned int i = 0; i < numBands_; i++)
        rsrp[i] = NtnPropagation::combineHopRsrp(firstHopSinr[i], rsrp[i]);
    return rsrp;
}

RadioLink NtnStochasticChannelModel::whatIfHop(const CellularTransmission& transmission, IRadioEndpoint *tx, IRadioEndpoint *rx) const
{
    RadioLink link;
    link.startTime = transmission.startTime;
    link.dir = transmission.direction;
    link.txIsBaseStation = transmission.direction == DL;
    link.txId = tx->getMacNodeId();
    link.rxId = rx->getMacNodeId();
    link.txCoord = tx->getCoord();
    link.rxCoord = rx->getCoord();
    link.txRadio = tx;
    link.rxRadio = rx;
    link.stateNodeId = getNodeTypeById(link.txId) == SATELLITE_NODE ? link.rxId : link.txId;
    link.linkKey = LinkKey(link.txId, link.rxId);
    link.cellId = transmission.cellId;
    return link;
}

NtnStochasticChannelModel::WhatIfPath NtnStochasticChannelModel::evaluateWhatIf(IRadioEndpoint *receiver, const CellularTransmission& transmission)
{
    Direction dir = transmission.direction;
    if (dir != DL && dir != UL)
        throw cRuntimeError("A what-if in direction %s cannot be evaluated over a satellite path", dirToA(dir).c_str());
    const GnbNtnAssociation *association = ntnBinder_->getGnbAssociation(transmission.cellId);
    if (association == nullptr)
        throw cRuntimeError("Cell %hu is not served through a satellite", num(transmission.cellId));

    auto radioOf = [&] (MacNodeId nodeId, bool feederLink) {
        IRadioEndpoint *radio = ntnRadioMedium_->findRadioOnLink(nodeId, feederLink);
        if (radio == nullptr)
            throw cRuntimeError("Node %hu has no radio on the %s link", num(nodeId), feederLink ? "feeder" : "service");
        return radio;
    };
    IRadioEndpoint *gateway = radioOf(association->ntnGatewayId, true);
    IRadioEndpoint *satelliteOnFeeder = radioOf(association->satelliteId, true);
    IRadioEndpoint *satelliteOnService = radioOf(association->satelliteId, false);
    NtnStochasticChannelModel *feederModel = ntnRadioMedium_->getNtnChannelModel(transmission.carrierFrequency, true);
    NtnStochasticChannelModel *serviceModel = ntnRadioMedium_->getNtnChannelModel(transmission.carrierFrequency, false);
    if (feederModel == nullptr || serviceModel == nullptr)
        throw cRuntimeError("The network has no carrier at %g GHz", transmission.carrierFrequency.get());

    WhatIfPath path;
    UserControlInfo info = whatIfControlInfo(transmission);
    if (dir == DL) {
        RadioLink firstHop = feederModel->whatIfHop(transmission, gateway, satelliteOnFeeder);
        path.firstHopSinr = feederModel->getSINR(firstHop, &info, feederModel->getRSRP(firstHop, feederModel->getRelayTxPower(gateway)));
        path.secondHopModel = serviceModel;
        path.secondHop = serviceModel->whatIfHop(transmission, satelliteOnService, receiver);
        path.secondHopTxPower = serviceModel->getRelayTxPower(satelliteOnService);
    }
    else {
        RadioLink firstHop = serviceModel->whatIfHop(transmission, transmission.transmitter, satelliteOnService);
        path.firstHopSinr = serviceModel->getSINR(firstHop, &info, serviceModel->getRSRP(firstHop, transmission.txPower));
        path.secondHopModel = feederModel;
        path.secondHop = feederModel->whatIfHop(transmission, satelliteOnFeeder, gateway);
        path.secondHopTxPower = feederModel->getRelayTxPower(satelliteOnFeeder);
    }
    return path;
}

std::vector<double> NtnStochasticChannelModel::computeRsrp(IRadioEndpoint *receiver, const CellularTransmission& transmission)
{
    WhatIfPath path = evaluateWhatIf(receiver, transmission);
    std::vector<double> rsrp = path.secondHopModel->getRSRP(path.secondHop, path.secondHopTxPower);
    for (size_t i = 0; i < rsrp.size(); i++)
        rsrp[i] = NtnPropagation::combineHopRsrp(path.firstHopSinr[i], rsrp[i]);
    return rsrp;
}

std::vector<double> NtnStochasticChannelModel::computeSinr(IRadioEndpoint *receiver, const CellularTransmission& transmission)
{
    WhatIfPath path = evaluateWhatIf(receiver, transmission);
    UserControlInfo info = whatIfControlInfo(transmission);
    std::vector<double> sinr = path.secondHopModel->getSINR(path.secondHop, &info, path.secondHopModel->getRSRP(path.secondHop, path.secondHopTxPower));
    RbMap rbmap = transmission.grantedBlocks;
    for (size_t i = 0; i < sinr.size(); i++)
        if (transmission.frameType != DATAPKT || rbmap[MACRO][i] != 0)
            sinr[i] = NtnPropagation::combineHopSinr(path.firstHopSinr[i], sinr[i]);

    // the statistic is the UE's in both directions, as for the terrestrial links
    if (collectSinrStatistics_ && transmission.frameType == FEEDBACKPKT) {
        double mean = std::accumulate(sinr.begin(), sinr.end(), 0.0) / sinr.size();
        CellularReceiver *ueReceiver = (transmission.direction == DL ? receiver : transmission.transmitter)->getReceiver();
        if (ueReceiver != nullptr && std::isfinite(mean))
            ueReceiver->emitMeasuredSinr(transmission.direction, transmission.carrierFrequency, mean);
    }
    return sinr;
}

void NtnStochasticChannelModel::emitRcvdSinr(IRadioEndpoint *radio, Direction dir, MacNodeId ueId, GHz carrierFrequency, double sinr)
{
    // With the satellite below the horizon there is no SINR to average. An uplink frame may arrive
    // when the UE that sent it, whose statistic this is, has already left.
    if (!std::isfinite(sinr) || (dir == UL && radioMedium_->findRadio(ueId) == nullptr))
        return;
    StochasticChannelModel::emitRcvdSinr(radio, dir, ueId, carrierFrequency, sinr);
}

} // namespace simu5g
