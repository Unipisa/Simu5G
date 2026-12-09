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

#include "simu5g/stack/phy/PhyEnb.h"
#include "simu5g/stack/phy/channelmodel/PathLossModel.h"
#include "simu5g/stack/phy/packet/LteFeedbackPkt.h"
#include "simu5g/common/LteCommon.h"
#include "simu5g/common/LteControlInfoTags_m.h"
#include "simu5g/common/RxTrace.h"

#include <inet/common/packet/chunk/ByteCountChunk.h>

namespace simu5g {

Define_Module(PhyEnb);

using namespace omnetpp;
using namespace inet;


PhyEnb::~PhyEnb()
{
    cancelAndDelete(beaconStarter_);
    delete lteFeedbackComputation_;
}

void PhyEnb::initialize(int stage)
{
    PhyBase::initialize(stage);

    if (stage == inet::INITSTAGE_LOCAL) {
        // get local id
        nodeId_ = MacNodeId(par("macNodeId").intValue());
        EV << "Local MacNodeId: " << nodeId_ << endl;

        nodeType_ = NODEB;

        // the deployment of the cell is the node's
        scenario_ = aToDeploymentScenario(hostModule_->par("scenario").stringValue());
        buildingHeight_ = hostModule_->par("buildingHeight");
        streetWidth_ = hostModule_->par("streetWidth");
        clutterDensity_ = hostModule_->par("clutterDensity");
        clutterHeight_ = hostModule_->par("clutterHeight");
        clutterSize_ = hostModule_->par("clutterSize");
        PathLossModel::checkClutter(hostModule_, scenario_, clutterDensity_, clutterHeight_, clutterSize_);
        site_ = hostModule_->par("site").stdstringValue();

        // the base station node's txPower is read by nothing: setting it is an error
        if (hostModule_->hasPar("txPower") && !std::isnan(hostModule_->par("txPower").doubleValue()))
            throw cRuntimeError("The base station node's 'txPower' parameter is read by nothing: the base station transmits with the power of its PHY. "
                    "Set cellularNic.phy.eNodeBTxPower instead (cellularNic.phy.microTxPower in a micro cell)");
    }
    else if (stage == INITSTAGE_SIMU5G_BINDER_ACCESS) {
        cellInfo_ = binder_->getCellInfoByNodeId(nodeId_);
    }
    else if (stage == INITSTAGE_SIMU5G_PHYSICAL_LAYER) {
        initializeFeedbackComputation();

        //check eNb type and set TX power
        if (cellInfo_->getEnbType() == MICRO_ENB)
            txPower_ = microTxPower_;
        else
            txPower_ = eNodeBtxPower_;

        beaconInterval_ = cellInfo_->par("beaconInterval");
        if (beaconInterval_ <= 0)
            throw cRuntimeError("cellInfo.beaconInterval must be positive (got %gs); beacons are "
                    "switched off with enableBeacons=false, not with a zero interval", beaconInterval_);
        bool enableBeacons = par("enableBeacons");
        // Handover feasibility assessment (and radio link monitoring) in the UEs is driven by
        // these beacons, so handover cannot silently work without them.
        if (par("enableHandover").boolValue() && !enableBeacons)
            throw cRuntimeError("enableHandover=true requires enableBeacons=true: handover "
                    "feasibility assessment in the UEs is driven by the eNB's periodic beacons");
        if (enableBeacons) {
            beaconStarter_ = new cMessage("beaconStarter");
            scheduleAt(NOW, beaconStarter_);
        }
    }
}

void PhyEnb::handleSelfMessage(cMessage *msg)
{
    if (msg->isName("beaconStarter")) {
        AirFrame *frame = createBeaconMessage();
        sendBroadcast(frame, 0);  // beacons are modelled as taking no air time
        scheduleAt(NOW + beaconInterval_, msg);
    }
    else {
        throw cRuntimeError("Unexpected self-message %s", msg->getClassAndFullName().c_str());
    }
}

AirFrame *PhyEnb::createBeaconMessage()
{
    // broadcast airframe; it carries a packet, as every other frame, of the
    // size of a master information block (24 bits in both LTE and NR, TS 36.331
    // and TS 38.331) -- an approximation: the beacon stands for the cell's
    // synchronization and broadcast signals as a whole
    AirFrame *beaconAirFrame = new AirFrame("beaconMessage");
    beaconAirFrame->encapsulate(new Packet("beacon", makeShared<ByteCountChunk>(B(3))));
    UserControlInfo *cInfo = new UserControlInfo();
    cInfo->setSourceId(nodeId_);
    cInfo->setFrameType(BEACONPKT);
    cInfo->setTxPower(txPower_);
    cInfo->setCarrierFrequency(primaryChannelModel_->getCarrierFrequency());
    cInfo->setIsNr(isNr_);
    beaconAirFrame->setControlInfo(cInfo);
    beaconAirFrame->setSchedulingPriority(airFramePriority_);
    return beaconAirFrame;
}


bool PhyEnb::handleControlPkt(UserControlInfo *lteinfo, AirFrame *frame)
{
    EV << "Received control packet " << endl;
    MacNodeId senderMacNodeId = lteinfo->getSourceId();
    if (!binder_->nodeExists(senderMacNodeId)) {
        EV << "Sender (" << senderMacNodeId << ") does not exist anymore!" << std::endl;
        delete frame;
        return true;    // FIXME ? make sure that nodes that left the simulation do not send
    }
    if (lteinfo->getFrameType() == BEACONPKT) {
        // handover broadcast frames must not be relayed or processed by eNB
        delete frame;
        return true;
    }
    // send H-ARQ feedback up
    if (lteinfo->getFrameType() == HARQPKT
        || lteinfo->getFrameType() == RACPKT)
    {
        handleControlMsg(frame, lteinfo);
        return true;
    }
    //handle feedback packet
    if (lteinfo->getFrameType() == FEEDBACKPKT) {
        handleFeedbackPkt(lteinfo, frame);
        delete frame;
        return true;
    }
    return false;
}

void PhyEnb::handleAirFrame(cMessage *msg)
{
    AirFrame *frame = static_cast<AirFrame *>(msg);
    UserControlInfo *lteInfo = new UserControlInfo(frame->getAdditionalInfo());
    lteInfo->setReceptionStartTime(frame->getReceptionStartTime());

    EV << "Phy: received new AirFrame with ID " << frame->getId() << " from channel" << endl;

    // handle broadcast packet sent by another eNB
    if (lteInfo->getFrameType() == BEACONPKT) {
        EV << "PhyEnb::handleAirFrame - received beacon packet from another eNodeB. Ignore it." << endl;
        delete lteInfo;
        delete frame;
        return;
    }

    // check if the air frame was sent on a correct carrier frequency
    GHz carrierFreq = lteInfo->getCarrierFrequency();
    ChannelModelBase *channelModel = getChannelModel(carrierFreq);
    if (channelModel == nullptr) {
        EV << "Received packet on carrier frequency not supported by this node. Delete it." << endl;
        delete lteInfo;
        delete frame;
        return;
    }

    // Check if the frame is for us (the destination MacNodeId matches; for a
    // multicast frame, we must be enrolled in its multicast group)
    if (lteInfo->getDestId() != nodeId_) {
        EV << "ERROR: Frame is not for us. Delete it." << endl;
        EV << "Packet Type: " << phyFrameTypeToA((LtePhyFrameType)lteInfo->getFrameType()) << endl;
        EV << "Frame MacNodeId: " << lteInfo->getDestId() << endl;
        EV << "Local MacNodeId: " << nodeId_ << endl;
        delete lteInfo;
        delete frame;
        return;
    }

    if (lteInfo->getPacketMulticastGroupId() != NODEID_NONE && !(binder_->isInMulticastGroup(nodeId_, lteInfo->getPacketMulticastGroupId()))) {
        EV << "Frame is for a multicast group, but we do not belong to that group. Delete the frame." << endl;
        EV << "Packet Type: " << phyFrameTypeToA((LtePhyFrameType)lteInfo->getFrameType()) << endl;
        EV << "Frame MacNodeId: " << lteInfo->getDestId() << endl;
        EV << "Local MacNodeId: " << nodeId_ << endl;
        delete lteInfo;
        delete frame;
        return;
    }

    /*
     * This could happen if the ue associates with a new master while it has
     * already scheduled a packet for the old master: the packet is in the air
     * while the ue changes master.
     * Event timing:      TTI x: packet scheduled and sent by the UE (tx time = 1ms)
     *                     TTI x+0.1: ue changes master
     *                     TTI x+1: packet from UE arrives at the old master
     */
    if (binder_->getServingNodeOrSelf(lteInfo->getSourceId()) != nodeId_) {
        EV << "WARNING: frame from a UE that is leaving this cell (handover): deleted " << endl;
        EV << "Source MacNodeId: " << lteInfo->getSourceId() << endl;
        EV << "Master MacNodeId: " << nodeId_ << endl;
        delete lteInfo;
        delete frame;
        return;
    }

    if (!binder_->nodeExists(lteInfo->getSourceId()) || !binder_->nodeExists(lteInfo->getDestId())) {
        // either source or destination have left the simulation
        delete msg;
        return;
    }

    //handle all control packets
    if (handleControlPkt(lteInfo, frame))
        return; // If frame contains a control packet no further action is needed

    // DAS removed - single antenna only
    bool result = channelModel->isReceptionSuccessful(this, frame, lteInfo);
    if (result)
        numAirFrameReceived_++;
    else
        numAirFrameNotReceived_++;

    EV << "Handled LteAirframe with ID " << frame->getId() << " with result "
       << (result ? "RECEIVED" : "NOT RECEIVED") << endl;

    auto pkt = check_and_cast<inet::Packet *>(frame->decapsulate());

    // here frame has to be destroyed since it is no more useful
    delete frame;

    // attach the decider result to the packet as control info
    *(pkt->addTagIfAbsent<UserControlInfo>()) = *lteInfo;
    delete lteInfo;

    pkt->addTagIfAbsent<PhyReceptionInd>()->setDeciderResult(result);

    // send decapsulated message along with result control info to upperGateOut_
    send(pkt, upperGateOut_);

    if (getEnvir()->isGUI())
        updateDisplayString();
}

void PhyEnb::requestFeedback(UserControlInfo *lteinfo, AirFrame *frame, Packet *pktAux)
{
    EV << NOW << " PhyEnb::requestFeedback " << endl;
    LteFeedbackDoubleVector fb;

    // select the correct channel model according to the carrier frequency
    ChannelModelBase *channelModel = getChannelModel(lteinfo->getCarrierFrequency());
    if (channelModel == nullptr)
        throw cRuntimeError("PhyEnb::requestFeedback - channelModel is a null pointer");

    //get UE Position
    Coord sendersPos = frame->getStartPosition();
    cellInfo_->setUePosition(lteinfo->getSourceId(), sendersPos);

    std::vector<double> snr;
    auto header = pktAux->removeAtFront<LteFeedbackPkt>();

    //Apply analog model (path loss)
    //Get snr for UL direction
    if (channelModel != nullptr) {
        RxTrace::WhatIf whatIf(radioMedium_->getRxTrace(), "CQI", lteinfo->getCarrierFrequency(), UL);
        if (whatIf.isActive())
            whatIf.setLink(RxTrace::nameOf(binder_, lteinfo->getSourceId()), RxTrace::nameOf(this), RxTrace::ratOf(lteinfo->getSourceId()));
        snr = channelModel->getSINR(this, frame, lteinfo);
        whatIf.finish(snr);
    }
    else
        throw cRuntimeError("PhyEnb::requestFeedback - channelModel is a null pointer");

    FeedbackRequest req = lteinfo->getFeedbackReq();
    //Feedback computation
    fb.clear();
    // DAS removed - single antenna (remote 0) only
    int nRus = 0;
    TxMode txmode = req.txMode;
    FeedbackType type = req.type;
    RbAllocationType rbtype = req.rbAllocationType;
    std::map<Remote, int> antennaCws;
    antennaCws[MACRO] = 1;
    unsigned int numPreferredBand = cellInfo_->getNumPreferredBands();

    for (Direction dir = UL; dir != UNKNOWN_DIRECTION;
         dir = ((dir == UL) ? DL : UNKNOWN_DIRECTION))
    {
        // MIMO/DAS support removed. We only support MACRO and treat it as IDEAL for now.
        fb = lteFeedbackComputation_->computeFeedback(type, rbtype, txmode,
                antennaCws, numPreferredBand, nRus, snr,
                lteinfo->getSourceId());

        if (dir == UL) {
            header->setLteFeedbackDoubleVectorUl(fb);

            //Get snr for DL direction: what the UE would receive of a
            //transmission of this base station, starting now (a what-if)
            ASSERT(lteinfo->getDestId() == nodeId_);
            CellularTransmission dlCqiTransmission;
            dlCqiTransmission.transmitter = this;
            dlCqiTransmission.sourceId = nodeId_;
            dlCqiTransmission.destId = lteinfo->getSourceId();
            dlCqiTransmission.cellId = nodeId_;
            dlCqiTransmission.direction = DL;
            dlCqiTransmission.frameType = FEEDBACKPKT;
            dlCqiTransmission.carrierFrequency = lteinfo->getCarrierFrequency();
            dlCqiTransmission.grantedBlocks = lteinfo->getGrantedBlocks();
            dlCqiTransmission.txPower = txPower_;
            dlCqiTransmission.startPosition = getCoord();
            dlCqiTransmission.txDirection = getTxDirection();
            dlCqiTransmission.txAngle = getTxAngle();
            dlCqiTransmission.startTime = simTime();
            RxTrace::WhatIf whatIf(radioMedium_->getRxTrace(), "CQI", lteinfo->getCarrierFrequency(), DL);
            if (whatIf.isActive())
                whatIf.setLink(RxTrace::nameOf(this), RxTrace::nameOf(binder_, lteinfo->getSourceId()), RxTrace::ratOf(lteinfo->getSourceId()));
            snr = radioMedium_->computeSinr(radioMedium_->getRadio(lteinfo->getSourceId()), dlCqiTransmission);
            whatIf.finish(snr);
        }
        else
            header->setLteFeedbackDoubleVectorDl(fb);
    }

    // additional per-link feedback (none in the base implementation)
    appendExtraFeedback(header, lteinfo, frame, channelModel);
    EV << "PhyEnb::requestFeedback : Pisa Feedback Generated for nodeId: "
       << nodeId_ << " Feedback size: " << fb.size()
       << " Carrier: " << lteinfo->getCarrierFrequency() << endl;

    pktAux->insertAtFront(header);
}

void PhyEnb::handleFeedbackPkt(UserControlInfo *lteinfo,
        AirFrame *frame)
{
    EV << "Handled Feedback Packet with ID " << frame->getId() << endl;
    auto pktAux = check_and_cast<Packet *>(frame->decapsulate());
    auto header = pktAux->peekAtFront<LteFeedbackPkt>();

    *(pktAux->addTagIfAbsent<UserControlInfo>()) = *lteinfo;

    // if feedback was generated by dummy phy we can send up to mac else nodeb should generate the "real" feedback
    if (lteinfo->getFeedbackReq().request) {
        requestFeedback(lteinfo, frame, pktAux);

        // DEBUG
        bool debug = false;
        if (debug) {
            LteFeedbackDoubleVector vec = header->getLteFeedbackDoubleVectorDl();
            for (const auto& feedbackDouble : vec) {
                for (const auto& feedback : feedbackDouble) {
                    MacNodeId id = lteinfo->getSourceId();
                    EV << endl << "Node:" << id << endl;
                    TxMode t = feedback.getTxMode();
                    EV << "TXMODE: " << txModeToA(t) << endl;
                    if (feedback.hasBandCqi()) {
                        const std::vector<CqiVector>& bandCqiVec = feedback.getBandCqi();
                        for (const auto& bandCqi : bandCqiVec) {
                            int i;
                            for (i = 0; i < bandCqi.size(); ++i)
                                EV << "Band " << i << " CQI " << bandCqi[i] << endl;
                        }
                    }
                    else if (feedback.hasWbCqi()) {
                        const CqiVector& widebandCqi = feedback.getWbCqi();
                        for (const auto& cqi : widebandCqi)
                            EV << "wideband CQI " << cqi << endl;
                    }
                    if (feedback.hasRankIndicator()) {
                        EV << "Rank " << feedback.getRankIndicator() << endl;
                    }
                }
            }
        }
    }
    delete lteinfo;
    // send decapsulated message along with result control info to upperGateOut_
    send(pktAux, upperGateOut_);
}

void PhyEnb::initializeFeedbackComputation()
{
    const char *name = "REAL";

    double targetBler = par("targetBler");

    // compute feedback for the primary carrier only
    // TODO add support for feedback computation for all carriers
    lteFeedbackComputation_ = new LteFeedbackComputationRealistic(
            binder_,
            targetBler, cellInfo_->getPrimaryCarrierNumBands());

    EV << "Feedback Computation \"" << name << "\" loaded." << endl;
}

} //namespace
