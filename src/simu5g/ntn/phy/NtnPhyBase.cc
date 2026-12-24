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

#include "simu5g/ntn/phy/NtnPhyBase.h"

#include "simu5g/common/carrierAggregation/ComponentCarrier.h"
#include "simu5g/ntn/mobility/georeference/GeographicReferenceSystem.h"
#include "simu5g/ntn/phy/channelmodel/NtnStochasticChannelModel.h"
#include "simu5g/ntn/phy/medium/NtnRadioMedium.h"
#include "simu5g/ntn/phy/packet/NtnAirFrame_m.h"
#include "simu5g/stack/phy/radio/CellularReceiver.h"
#include "simu5g/stack/phy/radio/RadioTransmissionRequest.h"

namespace simu5g {

using namespace omnetpp;

Define_Module(NtnPhyBase);

simsignal_t NtnPhyBase::ntnFrameOutOfCoverageSignal_ = registerSignal("ntnFrameOutOfCoverage");

void NtnPhyBase::initialize(int stage)
{
    if (stage == inet::INITSTAGE_LOCAL) {
        // before the base class registers the radio with the medium, which asks for the link
        feederLink_ = par("linkType").stdstringValue() == "feeder";
        nodeId_ = MacNodeId(par("macNodeId").intValue());
        nodeType_ = getNodeTypeById(nodeId_);
        if (nodeType_ != SATELLITE_NODE && !(nodeType_ == NTN_GATEWAY_NODE && feederLink_))
            throw cRuntimeError("Node %hu cannot have a radio on the %s link: only satellites, and NTN gateways on the feeder link, relay frames",
                    num(nodeId_), feederLink_ ? "feeder" : "service");
    }

    PhyBase::initialize(stage);

    if (stage == inet::INITSTAGE_LOCAL) {
        ntnBinder_.reference(this, "ntnBinderModule", true);
        antennaModel_.reference(this, "antennaModelModule", true);
        ntnRadioMedium_ = check_and_cast<NtnRadioMedium *>(radioMedium_.get());
        propagationDelay_.initialize(this, GeographicReferenceSystemAccess().get());
    }
}

void NtnPhyBase::initializeChannelModel()
{
    std::vector<GHz> carrierFrequencies;
    for (auto *carrier : componentCarriers_) {
        GHz carrierFrequency = carrier->getCarrierFrequency();
        ChannelModelBase *channelModel = ntnRadioMedium_->getNtnChannelModel(carrierFrequency, feederLink_);
        if (channelModel == nullptr)
            throw cRuntimeError("The radio medium has no NTN channel model for carrier %s", carrier->getFullPath().c_str());
        if (primaryChannelModel_ == nullptr)
            primaryChannelModel_ = channelModel;
        channelModel_[carrierFrequency] = channelModel;
        carrierFrequencies.push_back(carrierFrequency);
    }
    getReceiver()->setCarrierFrequencies(carrierFrequencies);
}

void NtnPhyBase::handleSelfMessage(cMessage *msg)
{
    throw cRuntimeError("Unexpected self-message %s", msg->getClassAndFullName().c_str());
}

void NtnPhyBase::handleAirFrame(cMessage *msg)
{
    auto *frame = dynamic_cast<NtnAirFrame *>(msg);
    if (frame == nullptr) {
        // the medium delivers the beacons of the terrestrial cells to every radio in range
        EV << "NtnPhyBase::handleAirFrame - " << msg->getName() << " is not of a satellite path: deleted" << endl;
        delete msg;
        return;
    }
    if (!ntnRadioMedium_->isReceptionPossible(frame, feederLink_)) {
        EV << "NtnPhyBase::handleAirFrame - the transmitter or the gNodeB of " << frame->getName() << " has left the network: deleted" << endl;
        delete frame;
        return;
    }

    evaluateHop(frame);
    send(frame, upperGateOut_);
}

void NtnPhyBase::evaluateHop(NtnAirFrame *frame)
{
    UserControlInfo info(frame->getAdditionalInfo());
    auto type = (LtePhyFrameType)info.getFrameType();

    // the satellite is the first receiver of the path in both directions, the gateway the last one of an uplink
    bool downlink = getNodeTypeById(info.getSourceId()) == NODEB;
    if (downlink != (nodeType_ == SATELLITE_NODE && feederLink_))
        throw cRuntimeError("Received %s frame of node %hu over the %s link, the wrong one for its direction",
                phyFrameTypeToA(type).c_str(), num(info.getSourceId()), feederLink_ ? "feeder" : "service");

    NtnStochasticChannelModel *channelModel = ntnRadioMedium_->getNtnChannelModel(info.getCarrierFrequency(), feederLink_);
    if (channelModel == nullptr)
        throw cRuntimeError("Cannot evaluate a hop of the satellite path: there is no channel model for the carrier at %g GHz", info.getCarrierFrequency().get());

    if (nodeType_ == SATELLITE_NODE) {
        if (isFirstHopMeasured(type))
            frame->setRelayHopSinrVector(channelModel->getSINR(this, frame, &info));
    }
    else if (type == DATAPKT) {
        bool result = channelModel->isReceptionSuccessful(this, frame, &info, {});
        (result ? numAirFrameReceived_ : numAirFrameNotReceived_)++;
        frame->setGatewayReceptionResultInfo(result);
        EV << "NtnPhyBase::evaluateHop - uplink frame of node " << info.getSourceId() << (result ? " RECEIVED" : " NOT RECEIVED") << endl;
    }
    else if (type == SRSPKT)
        frame->setEndToEndSinrVector(channelModel->getReceptionSinr(this, frame, &info));
}

double NtnPhyBase::getTxPwr(Direction dir)
{
    throw cRuntimeError("The transmit power of node %hu depends on the carrier: see NtnStochasticChannelModel::getRelayTxPower()", num(nodeId_));
}

void NtnPhyBase::handleUpperMessage(cMessage *msg)
{
    auto *frame = check_and_cast<NtnAirFrame *>(msg);
    UserControlInfo info(frame->getAdditionalInfo());
    NtnStochasticChannelModel *channelModel = ntnRadioMedium_->getNtnChannelModel(info.getCarrierFrequency(), feederLink_);
    if (channelModel == nullptr)
        throw cRuntimeError("Cannot relay %s: there is no channel model for the carrier at %g GHz", frame->getName(), info.getCarrierFrequency().get());
    info.setTxPower(channelModel->getRelayTxPower(this));
    frame->setAdditionalInfo(info);
    frame->setRadioTransmitterId(nodeId_);

    if (feederLink_)
        sendToPeerRelay(frame);
    else
        sendToUes(frame);
}

void NtnPhyBase::sendToPeerRelay(NtnAirFrame *frame)
{
    const GnbNtnAssociation *association = ntnBinder_->getGnbAssociation(frame->getCellId());
    if (association == nullptr) {
        EV << "NtnPhyBase::sendToPeerRelay - cell " << frame->getCellId() << " has no satellite path any more: " << frame->getName() << " deleted" << endl;
        delete frame;
        return;
    }
    MacNodeId peerId = nodeType_ == SATELLITE_NODE ? association->ntnGatewayId : association->satelliteId;
    transmitOverHop(frame, ntnRadioMedium_->findRadioOnLink(peerId, true), ntnBinder_->getRelayNode(peerId)->gate("feederLinkRadioIn"));
}

void NtnPhyBase::sendToUes(NtnAirFrame *frame)
{
    if (!frame->hasAttachedUes()) {
        sendToUe(frame, frame->getAdditionalInfo().getDestId());
        return;
    }

    // each UE receives the signal after a delay of its own
    std::vector<MacNodeId> ues = frame->getAttachedUesVector();
    frame->clearAttachedUes();
    for (MacNodeId ueId : ues) {
        NtnAirFrame *copy = frame->dup();
        UserControlInfo info(copy->getAdditionalInfo());
        info.setDestId(ueId);
        copy->setAdditionalInfo(info);
        sendToUe(copy, ueId);
    }
    delete frame;
}

void NtnPhyBase::sendToUe(NtnAirFrame *frame, MacNodeId ueId)
{
    cModule *ue = binder_->getNodeModule(ueId);
    IRadioEndpoint *receiver = ntnRadioMedium_->findRadioOnLink(ueId, false);
    if (ue == nullptr || receiver == nullptr) {
        EV << "NtnPhyBase::sendToUe - there is no UE " << ueId << " to send " << frame->getName() << " to: deleted" << endl;
        delete frame;
        return;
    }
    transmitOverHop(frame, receiver, ue->gate(getReceiverGateIndex(ue, ueId)));
}

void NtnPhyBase::transmitOverHop(NtnAirFrame *frame, IRadioEndpoint *receiver, cGate *receiverGate)
{
    simtime_t propagationDelay = propagationDelay_.computeHopDelay(getCoord(), receiver->getCoord(), nodeId_, receiver->getMacNodeId());
    if (!ntnBinder_->isHopInCoverage(frame->getCellId(), propagationDelay)) {
        EV << "NtnPhyBase::transmitOverHop - the satellite is too low between nodes " << nodeId_ << " and " << receiver->getMacNodeId()
           << ": " << frame->getName() << " lost" << endl;
        emit(ntnFrameOutOfCoverageSignal_, 1UL);
        delete frame;
        return;
    }

    auto *request = new RadioTransmissionRequest();
    request->sender = this;
    request->cellId = frame->getCellId();
    request->targets.push_back(receiverGate);
    request->duration = frame->getTransmissionDuration();
    request->propagationDelay = propagationDelay;
    EV << "NtnPhyBase::transmitOverHop - sending " << frame->getName() << " to node " << receiver->getMacNodeId()
       << " over the " << (feederLink_ ? "feeder" : "service") << " link, delay " << request->propagationDelay << endl;
    frame->setControlInfo(request);
    send(frame, radioOutGate_);
}

} // namespace simu5g
