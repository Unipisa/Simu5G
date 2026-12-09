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

#ifndef _LTE_LTEMACBASE_H_
#define _LTE_LTEMACBASE_H_

#include <inet/common/ModuleRefByPar.h>

#include "simu5g/common/binder/Binder.h"
#include "simu5g/common/LteCommon.h"
#include "simu5g/common/LteControlInfo.h"

namespace simu5g {

using namespace omnetpp;

class LteHarqBufferTx;
class LteHarqBufferRx;
class Binder;
class FlowControlInfo;
class LteMacBuffer;

/**
 * Map associating a nodeId with the corresponding TX H-ARQ buffer.
 * Used in eNB, where there is more than one TX H-ARQ buffer.
 */
typedef std::map<MacNodeId, LteHarqBufferTx *> HarqTxBuffers;

/**
 * Map associating a nodeId with the corresponding RX H-ARQ buffer.
 * Used in eNB, where there is more than one RX H-ARQ buffer.
 */
typedef std::map<MacNodeId, LteHarqBufferRx *> HarqRxBuffers;

/*
 * MultiMap associating a LCG group with all connections belonging to it and
 * corresponding virtual buffer pointer
 */
typedef std::pair<MacCid, LteMacBuffer *> CidBufferPair;
typedef std::pair<Lcg, CidBufferPair> LcgPair;
typedef std::multimap<Lcg, CidBufferPair> LcgMap;

// The RLC/logical-channel configuration of one logical channel, as the configuring
// entity (RRC) pushes it at bearer establishment via configureLogicalChannel().
// Mirrors the info MAC gets from RLC-BearerConfig / mac-LogicalChannelConfig in
// TS 38.331. One record per channel (MacCid = remote node + LCID), shared by the
// outgoing and incoming direction.
struct LogicalChannelConfig {
    RlcMode rlcMode = UM;            // rlc-Config: TM, UM or AM
    bool soFraming = false;             // wire format: false = LTE FI/concatenation (TS 36.322), true = NR SI/SO (TS 38.322)
    unsigned int snFieldLength = 12;    // sn-FieldLength, in bits
    Lcg lcg = Lcg(0);                   // logicalChannelGroup
};

inline std::ostream& operator<<(std::ostream& os, const LogicalChannelConfig& e) {
    os << "rlcMode=" << e.rlcMode << " soFraming=" << e.soFraming
       << " snFieldLength=" << e.snFieldLength << " lcg=" << e.lcg;
    return os;
}

/**
 * @brief MAC Layer
 *
 * This is the MAC layer of LTE Stack:
 * it performs buffering/sending packets.
 *
 * On each TTI, the handleSelfMessage() is called
 * to perform scheduling and other tasks
 */
class LteMacBase : public cSimpleModule
{
    friend class LteHarqBufferTx;
    friend class LteHarqBufferRx;
    // LteHarqBufferRxD2D needs the protected sendLowerPackets() (like LteHarqBufferRx);
    // LteHarqBufferTxD2D touches no protected LteMacBase member, so it is not a friend.
    // This is one of the three places the core names a class from the D2D package (the
    // other two are in LteSchedulerEnb.h, documented there). A name only: no include,
    // no NED import, no type lookup, so the core still builds with Simu5G_D2D disabled.
    // Dropping it would mean making sendLowerPackets() public, which would equally
    // dissolve LteHarqBufferRx's grant -- a core decision, not a D2D one.
    friend class LteHarqBufferRxD2D;

  protected:

    unsigned int totalOverflowedBytes_ = 0;
    static simsignal_t macBufferOverflowDlSignal_;
    static simsignal_t macBufferOverflowUlSignal_;
    static simsignal_t receivedPacketFromUpperLayerSignal_;
    static simsignal_t receivedPacketFromLowerLayerSignal_;
    static simsignal_t sentPacketToUpperLayerSignal_;
    static simsignal_t sentPacketToLowerLayerSignal_;

    /*
     * Data Structures
     */
    inet::ModuleRefByPar<Binder> binder_;

    /*
     * Gates
     */
    cGate *upInGate_ = nullptr;     /// MAC <-- RLC
    cGate *upOutGate_ = nullptr;    /// MAC --> RLC
    cGate *downInGate_ = nullptr;   /// MAC <-- PHY
    cGate *downOutGate_ = nullptr;  /// MAC --> PHY

    /*
     * MAC MIB Params
     */
    int harqProcesses_;

    /// TTI self message
    cMessage *ttiTick_ = nullptr;

    /// TTI for this node
    double ttiPeriod_ = TTI;

    /// MacNodeId
    MacNodeId nodeId_ = NODEID_NONE;

    opp_component_ptr<cModule> networkNode_;

    /// MacCellId
    MacCellId cellId_;

    /// Mac Buffers maximum queue size
    unsigned int queueSize_;

  public:
    /*
     * Outgoing connection information structure
     * Consolidates connection descriptor, real buffer, and virtual buffer
     */
    struct OutgoingConnectionInfo {
        FlowDescriptor flowInfo;        // Connection flow information
        LteMacQueue *queue = nullptr;   // Real MAC buffer for actual packets
        LteMacBuffer *buffer = nullptr; // Virtual buffer for scheduling decisions

        OutgoingConnectionInfo() {}
        OutgoingConnectionInfo(const FlowDescriptor& info, LteMacQueue *q, LteMacBuffer *buf) : flowInfo(info), queue(q), buffer(buf) {}
    };

  protected:
    /// Consolidated outgoing connection information (replaces mbuf_, macBuffers_, and connDesc_)
    std::map<MacCid, OutgoingConnectionInfo> connDescOut_;

    /// A MAC SDU request sent to RLC: the carrier and codeword its SDU is for, and its answer
    struct SduRequest {
        GHz carrier;
        Codeword cw = 0;
        bool answered = false;
        bool hasSdu = false;   // the answer carried an SDU, now in the connection's queue
    };

    /// The SDU requests of this slot not yet built into MAC PDUs, per connection, in the
    /// order they were sent. RLC answers every request once, in that order, so the
    /// connection's queue holds the SDUs of the answered requests in the same order.
    std::map<MacCid, std::vector<SduRequest>> sduRequests_;

    /// List of pdus finalized for each user on each codeword (one entry per carrier)
    std::map<GHz, MacPduList> macPduList_;

    /// Harq Tx Buffers (one entry per carrier)
    std::map<GHz, HarqTxBuffers> harqTxBuffers_;

    /// Harq Rx Buffers (one entry per carrier)
    std::map<GHz, HarqRxBuffers> harqRxBuffers_;

    /* Incoming Connection Descriptors:
     * a connection is stored at the first MAC SDU delivered to the RLC
     */
    std::map<MacCid, FlowDescriptor> connDescIn_;

    /// Per-channel RLC/logical-channel configuration pushed by the configuring entity
    /// (RRC) at bearer establishment; shared by the outgoing and incoming direction.
    std::map<MacCid, LogicalChannelConfig> lcConfig_;

    /* LCG to CID and buffers map - used for supporting LCG - based scheduler operations
     * TODO: delete/update entries on handover
     */
    LcgMap lcgMap_;

    // Node Type
    RanNodeType nodeType_;

    // LTE or NR
    bool isNr_ = false;

    // record the last TTI that HARQ processes for a given UE have been aborted (useful for D2D switching)
    std::map<MacNodeId, simtime_t> resetHarq_;

    // when the radio link to a node was last released: a frame of the node that started to arrive by then is not received
    std::map<MacNodeId, simtime_t> linkReleaseTime_;

    // reference to the phy layer
    opp_component_ptr<PhyBase> phy_;

    // signals for PacketFlowObserver
    static simsignal_t macPduAckedSignal_;
    static simsignal_t macPduDiscardedSignal_;
    static simsignal_t rlcPduDiscardedSignal_;
    static simsignal_t grantSentSignal_;
    static simsignal_t ulMacPduArrivedSignal_;

    // support to different numerologies
    struct NumerologyPeriodCounter {
        unsigned int max;
        unsigned int current;

        friend std::ostream& operator<<(std::ostream& os, const NumerologyPeriodCounter& e) {
            os << "max=" << e.max << " current=" << e.current;
            return os;
        }
    };
    std::map<NumerologyIndex, NumerologyPeriodCounter> numerologyPeriodCounter_;

    // statistics in visualization
    bool statDisplay_;
    uint64_t nrFromUpper_ = 0;
    uint64_t nrFromLower_ = 0;
    uint64_t nrToUpper_ = 0;
    uint64_t nrToLower_ = 0;

    // support to print harqErrorRate at the end of the simulation
    unsigned int totalHarqErrorRateDlSum_ = 0;
    unsigned int totalHarqErrorRateUlSum_ = 0;
    unsigned int totalHarqErrorRateDlCount_ = 0;
    unsigned int totalHarqErrorRateUlCount_ = 0;

  protected:

    unsigned int getNumerologyPeriodCounter(NumerologyIndex index) { return numerologyPeriodCounter_[index].current; }
    virtual void decreaseNumerologyPeriodCounter();

  public:

    /**
     * Deletes MAC Buffers
     */
    ~LteMacBase() override;

    /**
     * deleteQueues() must be called on handover
     * to delete queues for a given user
     *
     * @param nodeId Id of the node whose queues are deleted
     */
    virtual void deleteQueues(MacNodeId nodeId);

    /**
     * Tear down all MAC/HARQ/connection state for a node after an RLC-detected
     * radio link failure (TS 38.322 5.3.2 / TS 36.322 5.2.1: indicate max
     * retransmissions to upper layers). Records the release, so that the frames
     * of the node that are in the air are not received (isFrameOfReleasedLink()),
     * then calls the (virtual) deleteQueues(). Driven by
     * BearerManagement::handleRadioLinkFailure.
     */
    virtual void deleteQueuesRadioLinkFailure(MacNodeId nodeId);

    /**
     * Whether a frame of the given node that started to arrive at the given time
     * belongs to a radio link that has been released since: one that was in the
     * air, or went on air in the same instant, when the link was released.
     */
    virtual bool isFrameOfReleasedLink(MacNodeId srcId, simtime_t receptionStartTime) const;

    //* public utility function - drops ownership of an object
    void dropObj(cOwnedObject *obj)
    {
        drop(obj);
    }

    //* public utility function - takes ownership of an object
    void takeObj(cOwnedObject *obj)
    {
        take(obj);
    }

    /*
     * DRB ID <-> LCID mapping
     *
     * In the current implementation, DRB IDs (used in PDCP/RLC) map 1:1 to
     * Logical Channel IDs (used in MAC). These methods make the mapping explicit.
     */

    /**
     * Maps a DRB ID to the corresponding Logical Channel ID.
     * Currently a 1:1 mapping.
     */
    LogicalCid drbIdToLcid(DrbId drbId) { return LogicalCid(num(drbId)); }

    /**
     * Maps a Logical Channel ID to the corresponding DRB ID.
     * Currently a 1:1 mapping.
     */
    DrbId lcidToDrbId(LogicalCid lcid) { return DrbId(num(lcid)); }

    /**
     * Extracts a MacCid from FlowControlInfo.
     * Converts DrbId (from PDCP/RLC) to LogicalCid (MAC layer).
     */
    virtual MacCid ctrlInfoToMacCid(const FlowControlInfo *info) {
        return MacCid(ctrlInfoToUeId(info), drbIdToLcid(info->getDrbId()));
    }

    /*
     * Getters
     */

    double getTtiPeriod()
    {
        return ttiPeriod_;
    }

    PhyBase *getPhy()
    {
        return phy_;
    }

    MacNodeId getMacNodeId()
    {
        ASSERT(nodeId_ != NODEID_NONE);
        return nodeId_;
    }

    MacCellId getMacCellId()
    {
        return cellId_;
    }

    // Returns the virtual buffer for a specific CID
    LteMacBuffer* getMacBuffer(MacCid cid)
    {
        auto it = connDescOut_.find(cid);
        if (it == connDescOut_.end())
            throw cRuntimeError("LteMacBase::getMacBuffer - Buffer for CID %s not found", cid.str().c_str());
        return it->second.buffer;
    }

    // Returns list of active buffer CIDs
    std::vector<MacCid> getActiveMacBufferCids()
    {
        return getActiveConnectionCids();
    }

    // Returns the LCG-to-cid mapping
    const LcgMap& getLcgMap()
    {
        return lcgMap_;
    }

    // Returns flow control info for a specific CID
    const FlowDescriptor& getConnDesc(MacCid cid)
    {
        auto it = connDescOut_.find(cid);
        if (it == connDescOut_.end())
            throw cRuntimeError("LteMacBase: Connection %s not found", cid.str().c_str());
        return it->second.flowInfo;
    }

    // Returns list of active connection CIDs
    std::vector<MacCid> getActiveConnectionCids()
    {
        std::vector<MacCid> activeCids;
        activeCids.reserve(connDescOut_.size());
        for (const auto& [cid,_] : connDescOut_)
            activeCids.push_back(cid);
        return activeCids;
    }

    // Returns the harq tx buffers
    std::map<GHz, HarqTxBuffers> *getHarqTxBuffers()
    {
        return &harqTxBuffers_;
    }

    // Returns the harq rx buffers
    std::map<GHz, HarqRxBuffers> *getHarqRxBuffers()
    {
        return &harqRxBuffers_;
    }

    // Returns the harq tx buffers for the given carrier
    HarqTxBuffers *getHarqTxBuffers(GHz carrierFrequency)
    {
        if (harqTxBuffers_.find(carrierFrequency) == harqTxBuffers_.end())
            return nullptr;
        return &harqTxBuffers_[carrierFrequency];
    }

    // Returns the harq rx buffers for the given carrier
    HarqRxBuffers *getHarqRxBuffers(GHz carrierFrequency)
    {
        if (harqRxBuffers_.find(carrierFrequency) == harqRxBuffers_.end())
            return nullptr;
        return &harqRxBuffers_[carrierFrequency];
    }

    // Returns the outgoing connection information map (for iteration)
    const std::map<MacCid, OutgoingConnectionInfo>& getOutgoingConnectionInfoMap() const
    {
        return connDescOut_;
    }

    // Returns the incoming connection descriptor map (for iteration)
    const std::map<MacCid, FlowDescriptor>& getIncomingConnectionInfoMap() const
    {
        return connDescIn_;
    }

    // Returns number of Harq Processes
    unsigned int harqProcesses() const
    {
        return harqProcesses_;
    }

    RanNodeType getNodeType()
    {
        return nodeType_;
    }

    // check whether HARQ processes have been aborted during this TTI
    bool isHarqReset(MacNodeId srcId)
    {
        if (resetHarq_.find(srcId) != resetHarq_.end()) {
            if (resetHarq_[srcId] == NOW)
                return true;
        }
        return false;
    }

    // record that HARQ processes for the given node have been aborted during this TTI (e.g., D2D mode switch)
    void recordHarqReset(MacNodeId srcId)
    {
        resetHarq_[srcId] = NOW;
    }

    virtual void unregisterHarqBufferRx(MacNodeId nodeId);

    /**
     * sendUpperPackets() is used
     * to send packets to upper layer
     *
     * @param pkt Packet to send
     */
    virtual void sendUpperPackets(cPacket *pkt);

    // visualization
    void refreshDisplay() const override;

    virtual void recordHarqErrorRate(unsigned int sample, Direction dir);
    virtual double getHarqErrorRate(Direction dir);

    /*
     * @author Alessandro Noferi
     *
     * methods called by mac layer and the HarqBuffers to notify
     * MAC pdus events to packetFlowObserver
     */
    virtual void harqAckToFlowObserver(const inet::Packet *macPdu);
    virtual void discardMacPdu(const inet::Packet *macPdu);

  protected:

    int numInitStages() const override { return inet::NUM_INIT_STAGES; }

    /**
     * Grabs NED parameters, initializes gates
     * and the TTI self message
     */
    void initialize(int stage) override;

    /**
     * Analyze gate of incoming packet
     * and call proper handler
     */
    void handleMessage(cMessage *msg) override;

    /**
     * Statistics recording
     */

    /**
     * Deleting the module
     *
     * Method is overridden to cancel the periodic TTI self-message,
     * afterwards the deleteModule method of cSimpleModule is called.
     */
    void deleteModule() override;

    /**
     * Main loop of the Mac level, calls the scheduler
     * and every other function every TTI: must be reimplemented
     * by derived classes
     */
    virtual void handleSelfMessage() = 0;

    /**
     * sendLowerPackets() is used
     * to send packets to lower layer
     *
     * @param pkt Packet to send
     */
    virtual void sendLowerPackets(cPacket *pkt);

    /*
     * Functions to be redefined by derived classes
     */

    virtual void macPduMake(MacCid cid = MacCid()) = 0;
    virtual void macPduUnmake(cPacket *pkt) = 0;

    /// Records an SDU request sent to RLC for the given connection, carrier and codeword
    virtual void recordSduRequest(MacCid cid, GHz carrier, Codeword cw);

    /**
     * Records RLC's answer to the connection's oldest unanswered SDU request: an SDU
     * (buffered in the connection's queue) or an empty answer. Returns true when every
     * request of the connection has been answered. Throws if none is waiting.
     */
    virtual bool recordSduAnswer(MacCid cid, bool hasSdu);

    /// The number of the connection's answered requests for the carrier and codeword that carried an SDU
    virtual unsigned int getNumAnsweredSdus(MacCid cid, GHz carrier, Codeword cw) const;

    /// Throws if an SDU request of an earlier slot is still waiting for its answer
    virtual void checkSduRequestsAnswered() const;

  public:
    /**
     * createOutgoingConnection() creates MAC queues and buffers for a given CID
     * and registers the outgoing connection if they don't already exist
     */
    virtual void createOutgoingConnection(MacCid cid, const FlowDescriptor& connInfo);

    /**
     * deleteOutgoingConnection() deletes MAC queues and buffers for a given CID
     * and unregisters the outgoing connection
     *
     * @param cid Connection identifier to delete
     * @throw cRuntimeError if the connection does not exist
     */
    virtual void deleteOutgoingConnection(MacCid cid);

    /**
     * clearOutgoingConnectionBuffers() empties the MAC queues and virtual buffers
     * for a given CID without destroying the connection. Used during D2D mode switch
     * to preserve the connection for potential mode switch back.
     */
    virtual void clearOutgoingConnectionBuffers(MacCid cid);

    /**
     * createIncomingConnection() registers an incoming connection for a given CID
     * if it doesn't already exist
     */
    virtual void createIncomingConnection(MacCid cid, const FlowDescriptor& connInfo);

    /**
     * configureLogicalChannel() records the RLC/logical-channel configuration of a
     * channel (MacCid = remote node + LCID), as pushed by the configuring entity (RRC)
     * at bearer establishment. Upsert: re-establishment re-pushes the same values.
     */
    virtual void configureLogicalChannel(MacCid cid, const LogicalChannelConfig& cfg);

    /**
     * findLogicalChannelConfig() returns the configuration pushed for a channel,
     * or nullptr if the channel has none (e.g. a configured bearer that is not
     * established yet).
     */
    const LogicalChannelConfig *findLogicalChannelConfig(MacCid cid) const
    {
        auto it = lcConfig_.find(cid);
        return it != lcConfig_.end() ? &it->second : nullptr;
    }

    /**
     * getLogicalChannelConfig() returns the configuration pushed for a channel.
     *
     * @throw cRuntimeError if the channel has no configuration (a push path was missed)
     */
    const LogicalChannelConfig& getLogicalChannelConfig(MacCid cid) const;

  protected:
    /**
     * bufferizePacket() is called every time a packet is
     * received from the upper layer
     */
    virtual bool bufferizePacket(cPacket *pkt);

    /**
     * handleUpperMessage() is called every time a packet is
     * received from the upper layer
     */
    virtual void handleUpperMessage(cPacket *pkt)
    {
        bufferizePacket(pkt);
    }

    /**
     * macHandleFeedbackPkt is called every time a feedback pkt arrives on MAC
     */
    virtual void macHandleFeedbackPkt(cPacket *pkt)
    {
    }

    /*
     * Receives and handles scheduling grants - implemented in LteMacUe
     */
    virtual void macHandleGrant(cPacket *pkt)
    {
    }

    /*
     * Receives and handles RAC requests (eNodeB implementation) and responses (LteMacUe implementation)
     */
    virtual void macHandleRac(cPacket *pkt)
    {
    }

    /*
     * Update UserTxParam stored in every lteMacPdu when an rtx changes this information
     */
    virtual void updateUserTxParam(cPacket *pkt) = 0;

    /// Upper Layer Handler
    virtual void fromRlc(cPacket *pkt);

    /// Lower Layer Handler
    virtual void fromPhy(cPacket *pkt);

    /// Factory for the RX HARQ buffer created upon first reception from a node.
    /// The base implementation supports the DL and UL directions only.
    virtual LteHarqBufferRx *createRxHarqBuffer(MacNodeId src, const UserControlInfo *userInfo);

    /// Records the buffer-overflow statistic for a dropped packet of the given direction.
    virtual void recordBufferOverflow(Direction dir, double sample);
};

} //namespace

#endif
