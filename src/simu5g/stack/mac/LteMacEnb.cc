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

#include <string>

#include <inet/common/ModuleAccess.h>
#include <inet/common/TimeTag_m.h>

#include "simu5g/common/LteCommon.h"
#include "simu5g/stack/mac/LteMacEnb.h"
#include "simu5g/stack/mac/LteMacUe.h"
#include "simu5g/stack/mac/buffer/harq/LteHarqBufferRx.h"
#include "simu5g/stack/mac/buffer/LteMacBuffer.h"
#include "simu5g/stack/mac/buffer/LteMacQueue.h"
#include "simu5g/stack/phy/packet/LteFeedbackPkt.h"
#include "simu5g/stack/mac/scheduler/LteSchedulerEnbDl.h"
#include "simu5g/stack/mac/scheduler/LteSchedulerEnbUl.h"
#include "simu5g/stack/mac/packet/LteSchedulingGrant.h"
#include "simu5g/stack/mac/allocator/LteAllocationModule.h"
#include "simu5g/stack/mac/amc/LteAmc.h"
#include "simu5g/stack/mac/amc/UserTxParams.h"
#include "simu5g/stack/mac/packet/LteRac_m.h"
#include "simu5g/stack/mac/packet/LteMacSduRequest.h"
#include "simu5g/stack/phy/PhyBase.h"
#include "simu5g/stack/rlc/packet/LteRlcPdu_m.h"
#include "simu5g/stack/rlc/packet/LteRlcPdu_m.h"
#include "simu5g/stack/packetFlowObserver/PacketFlowSignals.h"
#include "simu5g/stack/rlc/packet/LteRlcNewDataTag_m.h"
#include "simu5g/stack/rlc/packet/PdcpTrackingTag_m.h"
#include "simu5g/stack/rlc/RlcMux.h"
#include "simu5g/stack/rrc/BearerManagement.h"
#include <inet/networklayer/common/NetworkInterface.h>

namespace simu5g {

Define_Module(LteMacEnb);

using namespace omnetpp;

/*********************
* PUBLIC FUNCTIONS
*********************/

LteMacEnb::LteMacEnb() :
    LteMacBase()
{
    nodeType_ = NODEB;
}

LteMacEnb::~LteMacEnb()
{
    for (auto &[preamble, pkts] : pendingRacRequests_)
        for (auto *pkt : pkts)
            delete pkt;
}

/***********************
* PROTECTED FUNCTIONS
***********************/

CellInfo *LteMacEnb::getCellInfo()
{
    // Get local cellInfo
    return cellInfo_.get();
}

int LteMacEnb::getNumAntennas()
{
    // 0 remote antenna units, +1 is for MACRO
    return 1;
}

SchedDiscipline LteMacEnb::getSchedDiscipline(Direction dir)
{
    if (dir == DL)
        return aToSchedDiscipline(
                par("schedulingDisciplineDl").stdstringValue());
    else if (dir == UL)
        return aToSchedDiscipline(
                par("schedulingDisciplineUl").stdstringValue());
    else {
        throw cRuntimeError("LteMacEnb::getSchedDiscipline(): unrecognized direction %d", (int)dir);
    }
}

void LteMacEnb::deleteQueues(MacNodeId nodeId)
{
    Enter_Method_Silent();

    LteMacBase::deleteQueues(nodeId);

    ulBacklog_.eraseForNode(nodeId);

    // remove active connections from the schedulers
    enbSchedulerDl_->removeActiveConnections(nodeId);
    enbSchedulerUl_->removeActiveConnections(nodeId);

    // remove pending RAC requests
    enbSchedulerUl_->removePendingRac(nodeId);
}

void LteMacEnb::initialize(int stage)
{
    LteMacBase::initialize(stage);
    if (stage == inet::INITSTAGE_LOCAL) {
        nodeId_ = MacNodeId(par("macNodeId").intValue());

        // display node ID above module icon
        getDisplayString().setTagArg("t", 0, opp_stringf("nodeId=%d", num(nodeId_)).c_str());

        cellId_ = nodeId_;

        numPreambles_ = par("numPreambles");

        cellInfo_.reference(this, "cellInfoModule", true);

        eNodeBCount = par("eNodeBCount");
        WATCH(drbQosMap_);
        WATCH(needRtx_);
        WATCH_EXPR("ulBacklog", ulBacklog_.mirrors());
    }
    else if (stage == INITSTAGE_SIMU5G_REGISTRATIONS) {
        // Insert EnbInfo in the Binder
        EnbInfo *info = new EnbInfo();
        info->id = nodeId_;            // local MAC ID
        info->isNr = isNr_;            // eNB or gNB
        info->type = MACRO_ENB;        // eNB Type
        info->eNodeB = getContainingNode(this);  // reference to the eNodeB module
        binder_->addEnbInfo(info);
    }
    else if (stage == INITSTAGE_SIMU5G_AMC_SETUP) {
        // Cache pointer to AMC submodule (it initializes itself)
        amc_ = check_and_cast<LteAmc *>(getSubmodule("amc"));
    }
    else if (stage == INITSTAGE_SIMU5G_MAC_SCHEDULER_CREATION) {
        // Cache pointers to scheduler submodules (they initialize themselves)
        enbSchedulerDl_ = check_and_cast<LteSchedulerEnbDl *>(getSubmodule("schedulerDl"));
        enbSchedulerUl_ = check_and_cast<LteSchedulerEnbUl *>(getSubmodule("schedulerUl"));

        // reported backlog wakes the UL scheduler's interest in the pseudo-connection
        ulBacklog_.setBacklogCallback([this](MacCid cid) { enbSchedulerUl_->backlog(cid); });

        // one background traffic generator per carrier
        const CarrierInfoMap& carriers = cellInfo_->getCarrierInfoMap();
        cModule *firstGenerator = getParentModule()->getSubmodule("bgTrafficGenerator", 0);
        int numGenerators = firstGenerator == nullptr ? 0 : firstGenerator->getVectorSize();
        if (numGenerators != (int)carriers.size())
            throw cRuntimeError("%s: the cell has %d carriers (phy.componentCarrierModules) but %d background traffic generators: "
                    "set the NIC's numCarriers to the number of carriers",
                    getFullPath().c_str(), (int)carriers.size(), numGenerators);
        int i = 0;
        for (const auto& [carrierKey, carrierInfo] : carriers) {
            GHz carrierFrequency = carrierInfo.carrierFrequency;
            bgTrafficManager_[carrierFrequency] = check_and_cast<IBackgroundTrafficManager *>(getParentModule()->getSubmodule("bgTrafficGenerator", i)->getSubmodule("manager"));
            bgTrafficManager_[carrierFrequency]->setCarrierFrequency(carrierFrequency);
            ++i;
        }
    }
    else if (stage == INITSTAGE_SIMU5G_TTI_SETUP) {
        // Start TTI tick
        // the period is equal to the minimum period according to the numerologies used by the carriers in this node
        ttiTick_ = new cMessage("ttiTick_");
        ttiTick_->setSchedulingPriority(1);                                              // TTI TICK after other messages
        ttiPeriod_ = binder_->getSlotDurationFromNumerologyIndex(cellInfo_->getMaxNumerologyIndex());
        scheduleAt(NOW + ttiPeriod_, ttiTick_);

        const CarrierInfoMap& carriers = cellInfo_->getCarrierInfoMap();
        for (const auto& [carrierKey, carrierInfo] : carriers) {
            // set periodicity for this carrier according to its numerology
            NumerologyPeriodCounter info;
            info.max = 1 << (cellInfo_->getMaxNumerologyIndex() - carrierInfo.numerologyIndex); // 2^(maxNumerologyIndex - numerologyIndex)
            info.current = info.max - 1;
            numerologyPeriodCounter_[carrierInfo.numerologyIndex] = info;
        }

        // set the periodicity for each scheduler
        enbSchedulerDl_->initializeSchedulerPeriodCounter(cellInfo_->getMaxNumerologyIndex());
        enbSchedulerUl_->initializeSchedulerPeriodCounter(cellInfo_->getMaxNumerologyIndex());
    }
}

void LteMacEnb::configureDrbQos(DrbKey key, const DrbQosProfile& qos)
{
    Enter_Method("configureDrbQos(%s)", key.str().c_str());
    EV << "LteMacEnb::configureDrbQos - " << key << " " << qos << endl;
    drbQosMap_[key] = qos;
}

void LteMacEnb::handleMessage(cMessage *msg)
{
    if (msg->isSelfMessage()) {
        if (strcmp(msg->getName(), "flushHarqMsg") == 0) {
            flushHarqBuffers();
            delete msg;
            return;
        }
    }
    LteMacBase::handleMessage(msg);
}

void LteMacEnb::macSduRequest()
{
    EV << "----- START LteMacEnb::macSduRequest -----\n";

    // the requests of the previous slot have all been answered and built into MAC PDUs
    checkSduRequestsAnswered();
    sduRequests_.clear();

    // Ask for a MAC SDU for each scheduled user on each carrier and each codeword
    for (const auto& [carrierFreq, scheduleList] : *scheduleListDl_) { // loop on carriers

        for (const auto& item : scheduleList) { // loop on CIDs
            MacCid destCid = item.first.first;
            Codeword cw = item.first.second;
            MacNodeId destId = destCid.getNodeId();

            // the bytes allocated to this UE on the carrier's bands (should be by CID):
            // the size of the MAC PDU it gets on this carrier
            unsigned int allocatedBytes = 0;
            Band firstBand = getCellInfo()->getCarrierStartingBand(carrierFreq);
            Band lastBand = getCellInfo()->getCarrierLastBand(carrierFreq);
            for (Band b = firstBand; b <= lastBand; b++)
                allocatedBytes += enbSchedulerDl_->allocator_->getBytes(MACRO, b, destId);

            // NR-SO DL connections fill the grant with several one-SDU/segment PDUs;
            // issue one request per planned PDU so the MAC PDU multiplexes them.
            // LTE-FI uses one request. Each request is recorded with its carrier and
            // codeword, so that its answer goes into the MAC PDU it was requested for.
            const std::vector<unsigned int> *soSizes = enbSchedulerDl_->getScheduledSoPduSizes(carrierFreq, destCid);
            std::vector<unsigned int> reqSizes;
            if (soSizes != nullptr && !soSizes->empty())
                reqSizes = *soSizes;
            else {
                // discount MAC header size from grant; clamp to zero if grant is smaller than MAC header
                //TODO maybe simply skip sending if grant<=MAC_HEADER (i.e. no room for SDU)
                unsigned int sduSize = (allocatedBytes > MAC_HEADER) ? (allocatedBytes - MAC_HEADER) : 0;
                reqSizes.push_back(sduSize);
            }

            for (unsigned int reqSize : reqSizes) {
                recordSduRequest(destCid, carrierFreq, cw);
                // send the request message to the upper layer
                auto pkt = new Packet("LteMacSduRequest");
                auto macSduRequest = makeShared<LteMacSduRequest>(); //TODO this should be a tag on a Message, not a packet
                macSduRequest->setUeId(destId);
                macSduRequest->setChunkLength(b(1)); // TODO: should be 0
                macSduRequest->setUeId(destId);
                macSduRequest->setLcid(destCid.getLcid());
                macSduRequest->setSduSize(reqSize);
                pkt->insertAtFront(macSduRequest);
                if (queueSize_ != 0 && queueSize_ < macSduRequest->getSduSize()) {
                    throw cRuntimeError("LteMacEnb::macSduRequest: configured queueSize too low - requested SDU will not fit in queue!"
                                        " (queue size: %d, SDU request requires: %d)", queueSize_, macSduRequest->getSduSize());
                }
                auto tag = pkt->addTag<FlowControlInfo>();
                *tag = connDescOut_[destCid].flowInfo.toFlowControlInfo();
                sendUpperPackets(pkt);
            }
        }
    }
    EV << "------ END LteMacEnb::macSduRequest ------\n";
}

void LteMacEnb::bufferizeBsr(const MacBsr *bsr, const UserControlInfo *lteInfo)
{
    MacNodeId ueId = lteInfo->getSourceId();
    LogicalCid reportType = lteInfo->getPacketLcid();

    if (reportType == SHORT_BSR && bsr->getLcgSizeArraySize() == NUM_LCGS) {
        // uplink report: one figure per logical channel group, one mirror each
        for (unsigned short g = 0; g < NUM_LCGS; g++)
            ulBacklog_.update(MacCid(ueId, bsrLcidForLcg(Lcg(g))), bsr->getLcgSize(g), bsr->getTimestamp());
    }
    else {
        // D2D-typed report: a single figure under the report type's own key
        ulBacklog_.update(MacCid(ueId, reportType), bsr->getSize(), bsr->getTimestamp());
    }
}

LteMacEnb::PerUeGrantBlocks LteMacEnb::foldScheduleEntries(const LteMacScheduleList& entries) const
{
    PerUeGrantBlocks perUeGrants;
    for (const auto& [scListId, blocks] : entries) {
        MacCid cid = scListId.first;
        Direction dir = grantDirection(cid.getLcid());
        perUeGrants[{ cid.getNodeId(), dir }][scListId.second] += blocks;
    }
    return perUeGrants;
}

LteMacEnb::GrantBlocks LteMacEnb::grantBlocksOf(MacNodeId nodeId, const std::map<Codeword, unsigned int>& cwBlocks) const
{
    GrantBlocks granted;
    for (const auto& [cw, blocks] : cwBlocks) {
        if (blocks == 0)
            continue;
        if (cw != granted.codewords)
            throw cRuntimeError("LteMacEnb::grantBlocksOf - UE %hu was allocated %u blocks on codeword "
                    "%hu while codeword %u got none: a grant can only carry a dense codeword range",
                    num(nodeId), blocks, cw, granted.codewords);
        granted.totalBlocks += blocks;
        ++granted.codewords;
    }
    return granted;
}

void LteMacEnb::sendGrants(std::map<GHz, LteMacScheduleList> *scheduleList)
{
    EV << NOW << "LteMacEnb::sendGrants " << endl;

    for (auto& [carrierFreq, carrierScheduleList] : *scheduleList) {
        PerUeGrantBlocks perUeGrants = foldScheduleEntries(carrierScheduleList);
        carrierScheduleList.clear();

        for (const auto& [ueDir, cwBlocks] : perUeGrants) {
            MacNodeId nodeId = ueDir.first;
            Direction dir = ueDir.second;

            GrantBlocks granted = grantBlocksOf(nodeId, cwBlocks);

            if (granted.totalBlocks == 0)
                continue; // avoiding transmission of 0 grant (0 grant should not be created)

            EV << NOW << " LteMacEnb::sendGrants Node[" << getMacNodeId() << "] - "
               << granted.totalBlocks << " blocks to grant for user " << nodeId << " on "
               << granted.codewords << " codewords, carrier[" << carrierFreq << "]" << endl;

            // TODO Grant is set aperiodic as default
            // TODO: change to tag instead of header
            auto pkt = new Packet("LteGrant");
            auto grant = makeShared<LteSchedulingGrant>();
            grant->setDirection(dir);
            grant->setCodewords(granted.codewords);

            // the blocks of every codeword the UE was allocated, not just the first's
            grant->setTotalGrantedBlocks(granted.totalBlocks);
            grant->setChunkLength(grantChunkLength());

            pkt->addTagIfAbsent<UserControlInfo>()->setSourceId(getMacNodeId());
            pkt->addTagIfAbsent<UserControlInfo>()->setDestId(nodeId);
            pkt->addTagIfAbsent<UserControlInfo>()->setFrameType(GRANTPKT);
            pkt->addTagIfAbsent<UserControlInfo>()->setCarrierFrequency(carrierFreq);

            const UserTxParams& ui = getAmc()->computeTxParams(nodeId, dir, carrierFreq);
            UserTxParams *txPara = new UserTxParams(ui);
            // FIXME: possible memory leak
            grant->setUserTxParams(txPara);

            // acquiring remote antennas set from user info
            const std::set<Remote>& antennas = ui.readAntennaSet();

            // get bands for this carrier
            const unsigned int firstBand = cellInfo_->getCarrierStartingBand(carrierFreq);
            const unsigned int lastBand = cellInfo_->getCarrierLastBand(carrierFreq);

            //  HANDLE MULTICW
            for (Codeword cw = 0; cw < granted.codewords; ++cw) {
                unsigned int grantedBytes = 0;

                for (Band b = firstBand; b <= lastBand; ++b) {
                    unsigned int bandAllocatedBlocks = 0;
                    for (const auto& antenna : antennas) {
                        bandAllocatedBlocks += enbSchedulerUl_->readPerUeAllocatedBlocks(nodeId, antenna, b);
                    }
                    grantedBytes += amc_->computeBytesOnNRbs(nodeId, b, cw, bandAllocatedBlocks, dir, carrierFreq);
                }

                grant->setGrantedCwBytes(cw, grantedBytes);
                EV << NOW << " LteMacEnb::sendGrants - granting " << grantedBytes << " on cw " << cw << endl;
            }
            RbMap map;

            enbSchedulerUl_->readRbOccupation(nodeId, carrierFreq, map);

            grant->setGrantedBlocks(map);

            /*
             * @author Alessandro Noferi
             * Notify the packet flow manager about the successful arrival of a TB from a UE.
             * From ETSI TS 138314 V16.0.0 (2020-07)
             *   tSched: the point in time when the UL MAC SDU i is scheduled as
             *   per the scheduling grant provided
             */
            if (hasListeners(grantSentSignal_)) {
                GrantSignalInfo grantInfo(nodeId, grant->getGrantId());
                emit(grantSentSignal_, &grantInfo);
            }

            // send grant to PHY layer
            pkt->insertAtFront(grant);
            sendLowerPackets(pkt);
        }
    }
}

void LteMacEnb::macHandleRac(cPacket *pktAux)
{
    auto pkt = check_and_cast<Packet *>(pktAux);
    auto racPkt = pkt->peekAtFront<LteRac>();
    int preamble = racPkt->getPreambleIndex();

    EV << NOW << "LteMacEnb::macHandleRac - buffering RAC from UE "
       << pkt->getTag<UserControlInfo>()->getSourceId()
       << " preamble=" << preamble << endl;

    pendingRacRequests_[preamble].push_back(pkt);
}

void LteMacEnb::resolveRacCollisions()
{
    if (pendingRacRequests_.empty())
        return;

    EV << NOW << "LteMacEnb::resolveRacCollisions - resolving "
       << pendingRacRequests_.size() << " preamble groups" << endl;

    for (auto& [preamble, pkts] : pendingRacRequests_) {
        bool collision = (pkts.size() > 1);

        if (collision) {
            EV << NOW << "LteMacEnb::resolveRacCollisions - COLLISION on preamble "
               << preamble << " (" << pkts.size() << " UEs)" << endl;
        }

        for (auto *pkt : pkts) {
            auto uinfo = pkt->getTagForUpdate<UserControlInfo>();
            MacNodeId ueId = uinfo->getSourceId();

            // a UE this cell no longer serves (it has left it, e.g. by a
            // handover, since sending the request) gets no response
            if (binder_->getServingNode(ueId) != nodeId_) {
                EV << NOW << "LteMacEnb::resolveRacCollisions - UE " << ueId
                   << " is no longer served by this cell, RAC dropped" << endl;
                delete pkt;
                continue;
            }

            auto racPkt = pkt->removeAtFront<LteRac>();
            if (collision) {
                // preamble collision: RAC fails
                racPkt->setSuccess(false);
                EV << NOW << "LteMacEnb::resolveRacCollisions - UE " << ueId
                   << " RAC FAILED (preamble collision)" << endl;
            }
            else {
                // unique preamble: RAC succeeds
                racPkt->setSuccess(true);
                enbSchedulerUl_->signalRac(ueId, uinfo->getCarrierFrequency());
                EV << NOW << "LteMacEnb::resolveRacCollisions - UE " << ueId
                   << " RAC SUCCESS" << endl;
            }

            pkt->insertAtFront(racPkt);

            uinfo->setDestId(ueId);
            uinfo->setSourceId(nodeId_);
            uinfo->setDirection(DL);

            sendLowerPackets(pkt);
        }
    }
    pendingRacRequests_.clear();
}

void LteMacEnb::macPduMake(MacCid cid)
{
    EV << "----- START LteMacEnb::macPduMake -----\n";
    // Finalizes the scheduling decisions according to the schedule list,
    // detaching SDUs from real buffers.

    macPduList_.clear();

    // Build a MAC PDU for each scheduled user on each codeword
    for (auto& [carrierFreq, scheduleList] : *scheduleListDl_) {
        for (auto& it : scheduleList) {
            Packet *macPacket = nullptr;
            MacCid destCid = it.first.first;

            if (destCid != cid)
                continue;

            // the SDUs RLC sent for this carrier and codeword; none if it answered every
            // request for them empty (e.g. nothing to send, or no room beyond the headers)
            Codeword cw = it.first.second;
            unsigned int numSdus = getNumAnsweredSdus(destCid, carrierFreq, cw);
            if (numSdus == 0)
                continue;

            MacNodeId destId = destCid.getNodeId();
            std::pair<MacNodeId, Codeword> pktId = {destId, cw};
            unsigned int grantedBlocks = 0;
            TxMode txmode;

            if (macPduList_.find(carrierFreq) == macPduList_.end()) {
                MacPduList newList;
                macPduList_[carrierFreq] = newList;
            }

            // Add SDUs to PDU
            auto pit = macPduList_[carrierFreq].find(pktId);

            // No packets for this user on this codeword
            if (pit == macPduList_[carrierFreq].end()) {
                auto pkt = new Packet("LteMacPdu");
                pkt->addTagIfAbsent<UserControlInfo>()->setSourceId(getMacNodeId());
                pkt->addTagIfAbsent<UserControlInfo>()->setDestId(destId);
                pkt->addTagIfAbsent<UserControlInfo>()->setDirection(DL);
                pkt->addTagIfAbsent<UserControlInfo>()->setCarrierFrequency(carrierFreq);

                const UserTxParams& txInfo = amc_->computeTxParams(destId, DL, carrierFreq);

                UserTxParams *txPara = new UserTxParams(txInfo);

                pkt->addTagIfAbsent<UserControlInfo>()->setUserTxParams(txPara);
                txmode = txInfo.readTxMode();
                RbMap rbMap;

                pkt->addTagIfAbsent<UserControlInfo>()->setTxMode(txmode);
                pkt->addTagIfAbsent<UserControlInfo>()->setCw(cw);

                grantedBlocks = enbSchedulerDl_->readRbOccupation(destId, carrierFreq, rbMap);

                pkt->addTagIfAbsent<UserControlInfo>()->setGrantedBlocks(rbMap);
                pkt->addTagIfAbsent<UserControlInfo>()->setTotalGrantedBlocks(grantedBlocks);
                macPacket = pkt;

                auto macPkt = makeShared<LteMacPdu>();
                macPkt->setHeaderLength(MAC_HEADER);
                macPkt->addTagIfAbsent<CreationTimeTag>()->setCreationTime(NOW);
                macPacket->insertAtFront(macPkt);
                macPduList_[carrierFreq][pktId] = macPacket;
            }
            else {
                macPacket = pit->second;
            }

            // the queue holds the answered SDUs in request order, and the requests were
            // sent in the order of this loop
            for (unsigned int i = 0; i < numSdus; i++) {
                if (connDescOut_[destCid].queue->isEmpty())
                    throw cRuntimeError("LteMacEnb::macPduMake: the MAC queue of cid %s has fewer SDUs than RLC answered with", destCid.str().c_str());

                auto pkt = check_and_cast<Packet *>(connDescOut_[destCid].queue->popFront());
                ASSERT(pkt != nullptr);

                drop(pkt);

                // Remove PdcpTrackingTag as it's no longer needed below MAC layer
                // TODO It won't succeed if tag is on a packet *inside* an lteRlcFragment,
                // but removing those would be very complicated. Tag will be removed anyway
                // on the receiver side.
                pkt->removeTagIfPresent<PdcpTrackingTag>();

                auto macPkt = macPacket->removeAtFront<LteMacPdu>();

                macPkt->pushSdu(pkt, destCid.getLcid());
                macPacket->insertAtFront(macPkt);
            }
        }
    }
    if (!connDescOut_[cid].queue->isEmpty())
        throw cRuntimeError("LteMacEnb::macPduMake: %d SDUs of cid %s are left in the MAC queue, which no request of this slot was for",
                connDescOut_[cid].queue->getQueueLength(), cid.str().c_str());

    for (const auto& [carrierFreq, macPduListPerCarrier] : macPduList_) {
        if (harqTxBuffers_.find(carrierFreq) == harqTxBuffers_.end()) {
            HarqTxBuffers newHarqTxBuffers;
            harqTxBuffers_[carrierFreq] = newHarqTxBuffers;
        }
        HarqTxBuffers& harqTxBuffers = harqTxBuffers_[carrierFreq];

        for (const auto& pit : macPduListPerCarrier) {
            MacNodeId destId = pit.first.first;
            Codeword cw = pit.first.second;

            LteHarqBufferTx *txBuf;
            auto hit = harqTxBuffers.find(destId);
            if (hit != harqTxBuffers.end()) {
                txBuf = hit->second;
            }
            else {
                // FIXME: possible memory leak
                LteHarqBufferTx *hb = createTxHarqBuffer(destId);
                harqTxBuffers[destId] = hb;
                txBuf = hb;
            }
            UnitList txList = (txBuf->firstAvailable());

            auto macPacket = pit.second;
            EV << "LteMacBase: PDU Maker created PDU: " << macPacket->str() << endl;

            // PDU transmission here (if any)
            // the scheduler does not grant a UE without a free process (checkEligibility())
            if (txList.second.empty())
                throw cRuntimeError("LteMacEnb::macPduMake(): no free H-ARQ process for the MAC PDU to UE %hu, codeword %u", num(destId), (unsigned int)cw);
            if (txList.first == HARQ_NONE)
                throw cRuntimeError("LteMacBase: PDU Maker sending to an incorrect void H-ARQ process");
            txBuf->insertPdu(txList.first, cw, macPacket);
        }
    }
    EV << "------ END LteMacEnb::macPduMake ------\n";
}

LteHarqBufferTx *LteMacEnb::createTxHarqBuffer(MacNodeId destId)
{
    return new LteHarqBufferTx(binder_, harqProcesses_, this, binder_->getMacFromMacNodeId(destId));
}

void LteMacEnb::macPduUnmake(cPacket *cpkt)
{
    auto pkt = check_and_cast<Packet *>(cpkt);
    auto macPdu = pkt->removeAtFront<LteMacPdu>();
    auto userInfo = pkt->getTag<UserControlInfo>();

    // Notify the packet flow manager about the successful arrival of a TB from a UE.
    // From ETSI TS 138314 V16.0.0 (2020-07)
    if (hasListeners(ulMacPduArrivedSignal_)) {
        GrantSignalInfo ulInfo(userInfo->getSourceId(), userInfo->getGrantId());
        emit(ulMacPduArrivedSignal_, &ulInfo);
    }

    while (macPdu->hasSdu()) {
        // Extract and send SDU
        LogicalCid lcid;
        auto upPkt = macPdu->popSdu(lcid);
        take(upPkt);

        EV << "LteMacEnb: pduUnmaker extracted SDU" << endl;

        MacNodeId senderId = userInfo->getSourceId();
        MacCid cid = MacCid(senderId, lcid);

        // For RLC-AM, status reports arrive in the reverse direction and may not
        // have an incoming connection. Create one from the stored outgoing connection.
        if (connDescIn_.find(cid) == connDescIn_.end()) {
            if (connDescOut_.find(cid) != connDescOut_.end()) {
                FlowDescriptor desc = connDescOut_.at(cid).flowInfo;
                desc.setSourceId(senderId);
                desc.setDestId(getMacNodeId());
                desc.setDirection(UL);
                createIncomingConnection(cid, desc);
            }
        }
        ASSERT(connDescIn_.find(cid) != connDescIn_.end());
        *upPkt->addTag<FlowControlInfo>() = connDescIn_[cid].toFlowControlInfo();

        EV << "LteMacEnb: Lcid --->" << (int)lcid << " Cid: " << cid << endl;

        sendUpperPackets(upPkt);
    }

    while (macPdu->hasCe()) {
        // Extract CE. bufferizeBsr() copies what it needs and never retains
        // the CE, so it is deleted here on every path.
        MacBsr *bsr = check_and_cast<MacBsr *>(macPdu->popCe());
        auto lteInfo = pkt->getTag<UserControlInfo>();
        bufferizeBsr(bsr, lteInfo.get());
        delete bsr;
    }
    pkt->insertAtFront(macPdu);

    ASSERT(pkt->getOwner() == this);
    delete pkt;
}

bool LteMacEnb::bufferizePacket(cPacket *cpkt)
{
    auto pkt = check_and_cast<Packet *>(cpkt);

    pkt->setTimestamp();        // Add timestamp with current time to packet

    auto lteInfo = pkt->getTagForUpdate<FlowControlInfo>();

    // obtain the cid from the packet information
    MacCid cid = ctrlInfoToMacCid(lteInfo.get());

    // For RLC-AM, status reports may arrive in the reverse direction before the
    // outgoing connection is explicitly created (e.g., a UL-only AM flow needs a
    // DL outgoing connection for its status reports). Create it on demand.
    if (connDescOut_.find(cid) == connDescOut_.end()) {
        FlowDescriptor desc = FlowDescriptor::fromFlowControlInfo(*lteInfo);
        createOutgoingConnection(cid, desc);
    }

    OutgoingConnectionInfo& connInfo = connDescOut_.at(cid);
    LteMacQueue *queue = connInfo.queue;
    LteMacBuffer *vqueue = connInfo.buffer;

    // this packet is used to signal the arrival of new data in the RLC buffers
    if (pkt->findTag<LteRlcNewDataTag>()) {
        // update the virtual buffer for this connection
        // build the virtual packet corresponding to this incoming packet
        // remove the tag since it's just a notification
        pkt->removeTag<LteRlcNewDataTag>();
        auto pdcpTag = pkt->getTag<PdcpTrackingTag>();
        PacketInfo vpkt(pdcpTag->getOriginalPacketLength(), pkt->getTimestamp());
        vqueue->pushBack(vpkt);

        delete pkt;
        return true; // this is only a new packet indication - only buffered in virtual queue
    }

    if (pkt->getBitLength() <= 1) { // no data in this packet
        delete cpkt;
        return false;
    }

    // this is a MAC SDU, buffer it in the MAC buffer
    bool dropped = !queue->pushBack(pkt);

    if (dropped) {
        // unable to buffer the packet (packet is not enqueued and will be dropped): update statistics
        EV << "LteMacBuffers : queue" << cid << " is full - cannot buffer packet " << pkt->getId() << "\n";

        totalOverflowedBytes_ += pkt->getByteLength();

        double sample = (double)totalOverflowedBytes_ / (NOW - getSimulation()->getWarmupPeriod());
        // eNB connections carry only DL/UL traffic; the D2D direction occurs solely on UE-side connections
        simsignal_t signal;
        if (lteInfo->getDirection() == DL)
            signal = macBufferOverflowDlSignal_;
        else if (lteInfo->getDirection() == UL)
            signal = macBufferOverflowUlSignal_;
        else
            throw cRuntimeError("LteMacEnb::bufferizePacket: unexpected direction %d for a buffer-overflow packet (eNB connections are DL/UL only)", (int)lteInfo->getDirection());
        emit(signal, sample);

        // discard the RLC
        if (hasListeners(rlcPduDiscardedSignal_)) {
            unsigned int rlcSno = pkt->peekAtFront<LteRlcDataPdu>()->getPduSequenceNumber();
            RlcDiscardSignalInfo discardInfo(ctrlInfoToTxDrbKey(lteInfo.get()), rlcSno);
            emit(rlcPduDiscardedSignal_, &discardInfo);
        }

        delete pkt;
        return false;
    }

    int64_t spaceLeft = queue->getQueueSize() - queue->getByteLength();
    EV << "LteMacBuffers : Using buffer for " << cid << ", Space left in the Queue: " << spaceLeft << "\n";

    return true;
}

void LteMacEnb::handleUpperMessage(cPacket *pktAux)
{
    auto pkt = check_and_cast<Packet *>(pktAux);
    auto lteInfo = pkt->getTag<FlowControlInfo>();
    MacCid cid = MacCid(lteInfo->getDestId(), drbIdToLcid(lteInfo->getDrbId()));

    bool isLteRlcPduNewData = (pkt->findTag<LteRlcNewDataTag>() != nullptr);

    bool packetIsBuffered = bufferizePacket(pkt);  // will buffer (or destroy if the queue is full)

    if (!isLteRlcPduNewData) {
        // RLC's answer to an SDU request of this slot: an SDU, or empty (not buffered).
        // Several requests may be out for the connection: one per carrier it is
        // scheduled on, and for an NR-SO cid one per planned PDU. Build the MAC PDUs
        // once all of them have been answered.
        if (recordSduAnswer(cid, packetIsBuffered)) {
            // creates PDUs from the schedule list and puts them in HARQ buffers
            macPduMake(cid);
            sduRequests_.erase(cid);
        }
    }
    else {
        // new data - inform scheduler of the active connection
        enbSchedulerDl_->backlog(cid);
    }
}

void LteMacEnb::handleSelfMessage()
{
    /***************
    *  MAIN LOOP  *
    ***************/

    EV << "-----" << "ENB MAIN LOOP -----" << endl;

    // Resolve any RAC requests buffered since the last TTI (preamble collision detection)
    resolveRacCollisions();

    // Reception

    // extract PDUs from all HARQ RX buffers and pass them to unmaker
    for (auto& [carrierFreq, harqRxBuffer] : harqRxBuffers_) {
        if (getNumerologyPeriodCounter(binder_->getNumerologyIndexFromCarrierFreq(carrierFreq)) > 0)
            continue;

        for (auto& hit : harqRxBuffer) {
            auto pduList = hit.second->extractCorrectPdus();
            while (!pduList.empty()) {
                auto pdu = pduList.front();
                pduList.pop_front();
                macPduUnmake(pdu);
            }
        }
    }

    // UPLINK
    EV << "============================================== UPLINK ==============================================" << endl;
    enbSchedulerUl_->updateHarqDescs();

    std::map<GHz, LteMacScheduleList> *scheduleListUl = enbSchedulerUl_->schedule();
    // send uplink grants to PHY layer
    sendGrants(scheduleListUl);
    EV << "============================================ END UPLINK ============================================" << endl;

    EV << "============================================ DOWNLINK ==============================================" << endl;
    // DOWNLINK

    // use this flag to enable/disable scheduling...don't look at me, this is very useful!!!
    bool activation = true;

    if (activation) {
        // clear previous schedule list
        if (scheduleListDl_ != nullptr) {
            for (auto& [carrierFreq, scheduleList] : *scheduleListDl_)
                scheduleList.clear();
            scheduleListDl_->clear();
        }

        // perform Downlink scheduling
        scheduleListDl_ = enbSchedulerDl_->schedule();

        // requests SDUs to the RLC layer
        macSduRequest();
    }
    EV << "========================================== END DOWNLINK ============================================" << endl;

    // purge from corrupted PDUs all RX HARQ buffers for all users
    for (auto& [carrierFreq, harqRxBuffer] : harqRxBuffers_) {
        if (getNumerologyPeriodCounter(binder_->getNumerologyIndexFromCarrierFreq(carrierFreq)) > 0)
            continue;

        // with synchronous H-ARQ, a PDU is kept until its retransmission arrives or it is given up
        if (enbSchedulerUl_->isHarqSynchronous())
            continue;

        for (auto& hit : harqRxBuffer)
            hit.second->purgeCorruptedPdus();
    }

    // Message that triggers flushing of TX HARQ buffers for all users
    // This way, flushing is performed after the (possible) reception of new MAC PDUs
    cMessage *flushHarqMsg = new cMessage("flushHarqMsg");
    flushHarqMsg->setSchedulingPriority(1);        // after other messages
    scheduleAt(NOW, flushHarqMsg);

    decreaseNumerologyPeriodCounter();

    EV << "--- END ENB MAIN LOOP ---" << endl;
}

void LteMacEnb::signalProcessForRtx(MacNodeId nodeId, GHz carrierFrequency, Direction dir, bool rtx)
{
    auto it = needRtx_.find(carrierFrequency);
    if (it == needRtx_.end()) {
        if (!rtx)
            return;
        it = needRtx_.insert({carrierFrequency, std::map<Direction, int>()}).first;
    }

    if (!rtx) {
        auto dirIt = it->second.find(dir);
        if (dirIt == it->second.end())
            return;
        dirIt->second--;
    }
    else
        it->second[dir]++;
}

int LteMacEnb::getProcessForRtx(GHz carrierFrequency, Direction dir)
{
    auto it = needRtx_.find(carrierFrequency);
    if (it == needRtx_.end())
        return 0;

    auto dirIt = it->second.find(dir);
    if (dirIt == it->second.end())
        return 0;

    return dirIt->second;
}

int LteMacEnb::getPendingRtxOtherThan(GHz carrierFrequency, Direction excluded)
{
    auto it = needRtx_.find(carrierFrequency);
    if (it == needRtx_.end())
        return 0;

    int total = 0;
    for (const auto& [dir, count] : it->second) {
        if (dir != excluded)
            total += count;
    }
    return total;
}

void LteMacEnb::flushHarqBuffers()
{
    for (auto& [carrierFreq, harqTxBuffer] : harqTxBuffers_) {
        for (auto& [nodeId, harqBuffer] : harqTxBuffer)
            harqBuffer->sendSelectedDown();
    }
}

void LteMacEnb::macHandleFeedbackPkt(cPacket *pktAux)
{
    auto pkt = check_and_cast<Packet *>(pktAux);
    auto fbPk = pkt->peekAtFront<LteFeedbackPkt>();

    LteFeedbackDoubleVector fbMapDl = fbPk->getLteFeedbackDoubleVectorDl();
    LteFeedbackDoubleVector fbMapUl = fbPk->getLteFeedbackDoubleVectorUl();
    MacNodeId srcNodeId = fbPk->getSourceNodeId();

    auto lteInfo = pkt->getTag<UserControlInfo>();

    for (auto& fbv : fbMapDl) {
        for (auto& fb : fbv) {
            if (!fb.isEmptyFeedback()) {
                amc_->pushFeedback(srcNodeId, DL, fb, lteInfo->getCarrierFrequency());
            }
        }
    }
    for (auto& fbv : fbMapUl) {
        for (auto& fb : fbv) {
            if (!fb.isEmptyFeedback())
                amc_->pushFeedback(srcNodeId, UL, fb, lteInfo->getCarrierFrequency());
        }
    }
    delete pkt;
}

void LteMacEnb::updateUserTxParam(cPacket *pktAux)
{

    auto pkt = check_and_cast<Packet *>(pktAux);
    auto lteInfo = pkt->getTagForUpdate<UserControlInfo>();

    if (lteInfo->getFrameType() != DATAPKT)
        return; // TODO check if this should be removed.

    auto dir = lteInfo->getDirection();

    const UserTxParams& newParam = amc_->computeTxParams(lteInfo->getDestId(), dir, lteInfo->getCarrierFrequency());
    UserTxParams *tmp = new UserTxParams(newParam);

    lteInfo->setUserTxParams(tmp);
    RbMap rbMap;
    lteInfo->setTxMode(newParam.readTxMode());
    LteSchedulerEnb *scheduler = ((dir == DL) ? static_cast<LteSchedulerEnb *>(enbSchedulerDl_) : static_cast<LteSchedulerEnb *>(enbSchedulerUl_));

    int grantedBlocks = scheduler->readRbOccupation(lteInfo->getDestId(), lteInfo->getCarrierFrequency(), rbMap);

    lteInfo->setGrantedBlocks(rbMap);
    lteInfo->setTotalGrantedBlocks(grantedBlocks);
}

ActiveSet *LteMacEnb::getActiveSet(Direction dir)
{
    if (dir == DL)
        return enbSchedulerDl_->readActiveConnections();
    else
        return enbSchedulerUl_->readActiveConnections();
}

double LteMacEnb::getUtilization(Direction dir)
{
    if (dir == DL) {
        return enbSchedulerDl_->getUtilization() * 100;
    }
    else if (dir == UL) {
        return enbSchedulerUl_->getUtilization() * 100;
    }
    else {
        throw cRuntimeError("LteMacEnb::getSchedDiscipline(): unrecognized direction %d", (int)dir);
    }
}

int LteMacEnb::getActiveUesNumber(Direction dir)
{
    std::set<MacNodeId> activeUeSet;

    /*
     * According to ETSI 136 314:
     * Active UEs in DL are users where there is
     * buffered data in MAC, RLC, and PDCP, plus data in HARQ
     * transmissions not yet terminated.
     */
    if (dir == DL) {
        // from macCid to NodeId
        for (auto& item : connDescOut_) {
            if (item.second.queue->getQueueLength() != 0)
                activeUeSet.insert(item.first.getNodeId()); // active users in MAC
        }

        std::map<GHz, HarqTxBuffers> *harqBuffers = getHarqTxBuffers();

        for (const auto& [carrierFreq, harqBuffer] : *harqBuffers) {
            for (const auto& [nodeId, harqBufferPtr] : harqBuffer) {
                if (harqBufferPtr->isHarqBufferActive()) {
                    activeUeSet.insert(nodeId); // active users in HARQ
                }
            }
        }

        // every time an RLC SDU enters the layer, a newPktData is sent to
        // mac to inform the presence of data in RLC.
        for (const auto& [cid, connInfo] : connDescOut_) {
            if (!connInfo.buffer->isEmpty())
                activeUeSet.insert(cid.getNodeId()); // active users in RLC
        }
    }
    else if (dir == UL) {
        // extract PDUs from all harqRxBuffers and pass them to unmaker
        for (const auto& [carrierFreq, harqRxBuffer] : harqRxBuffers_) {
            for (const auto& [nodeId, harqBufferPtr] : harqRxBuffer) {
                if (harqBufferPtr->isHarqBufferActive()) {
                    activeUeSet.insert(nodeId); // active users in HARQ
                }
            }
        }

        // check for active UEs in RLC
        auto *rlcMux = inet::findModuleFromPar<RlcMux>(par("rlcMuxModule"), this);
        if (rlcMux != nullptr) {
            std::set<MacNodeId> activeRlcUe;
            rlcMux->activeUeUL(&activeRlcUe);
            for (auto ue : activeRlcUe) {
                activeUeSet.insert(ue); // active users in RLC
            }
        }

        // With a split bearer the PDCP layer can hold SDUs too, in the reordering
        // buffer of its NR entities. Only those report non-empty (LtePdcpRxEntity
        // never buffers), so this needs no NR guard of its own.
        auto *bm = inet::getModuleFromPar<BearerManagement>(par("bearerManagementModule"), this);
        std::set<MacNodeId> activePdcpUe;
        bm->pdcpActiveUeUL(&activePdcpUe);
        for (auto ue : activePdcpUe) {
            activeUeSet.insert(ue); // active users in PDCP
        }
    }
    else {
        throw cRuntimeError("LteMacEnb::getSchedDiscipline(): unrecognized direction %d", (int)dir);
    }

    return activeUeSet.size();
}

void LteMacEnb::clearBsrBuffers(MacNodeId ueId)
{
    EV << NOW << "LteMacEnb::clearBsrBuffers - Clear BSR buffers of UE " << ueId << endl;
    ulBacklog_.clearForNode(ueId);
}

} //namespace
