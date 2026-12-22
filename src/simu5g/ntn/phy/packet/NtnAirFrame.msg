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

import simu5g.common.LteCommon;
import simu5g.stack.phy.packet.AirFrame;

cplusplus {{
#include <vector>
#include "simu5g/common/LteCommon.h"
}}

namespace simu5g;

//
// An air frame that crosses the transparent satellite path, with what its two
// radio hops have to tell each other and the terrestrial end of the path.
//
packet NtnAirFrame extends AirFrame
{
    // when the PHY at the end of the path (the gNodeB's or the UE's) sent the frame, not
    // changed by the nodes that relay it; -1 until then
    omnetpp::simtime_t originalTransmissionTime = -1;

    // how long the transmission lasts on every hop. The packet's own duration does not
    // survive the way from a radio to the next one inside a relaying node.
    omnetpp::simtime_t transmissionDuration = -1;

    // the node that transmitted the frame on the current hop. Source and destination in the
    // control info are the ends of the whole path, on every hop.
    MacNodeId radioTransmitterId = NODEID_NONE;

    // SINR per band of the first radio hop, for the receiver of the second one
    double relayHopSinr[];

    // the UEs that the satellite sends a copy of a downlink reference signal to
    MacNodeId attachedUes[];

    // whether the gateway decoded an uplink frame, for the gNodeB
    bool gatewayReceptionResultValid = false;
    bool gatewayReceptionResult = false;

    // SINR per band over both hops, measured by the gateway for the gNodeB
    double endToEndSinr[];
    bool endToEndSinrValid = false;
}


cplusplus(NtnAirFrame) {{
  public:
    /**
     * Turns the frame that the PHY at an end of the satellite path is about to send, for the given
     * duration, into one that can cross the path. Takes ownership of the frame, whose control info
     * moves into the additional info.
     */
    static NtnAirFrame *convert(AirFrame *frame, omnetpp::simtime_t duration);

    /** The gNodeB at the end of the path: the source of a downlink frame, the destination of an uplink one. */
    MacNodeId getCellId() const
    {
        const UserControlInfo& info = getAdditionalInfo();
        return getNodeTypeById(info.getSourceId()) == NODEB ? info.getSourceId() : info.getDestId();
    }

    bool hasRelayHopSinr() const { return getRelayHopSinrArraySize() > 0; }

    void clearRelayHopSinr() { setRelayHopSinrArraySize(0); }

    void setRelayHopSinrVector(const std::vector<double>& sinr)
    {
        setRelayHopSinrArraySize(sinr.size());
        for (size_t i = 0; i < sinr.size(); i++)
            setRelayHopSinr(i, sinr[i]);
    }

    std::vector<double> getRelayHopSinrVector() const
    {
        std::vector<double> sinr(getRelayHopSinrArraySize());
        for (size_t i = 0; i < sinr.size(); i++)
            sinr[i] = getRelayHopSinr(i);
        return sinr;
    }

    bool hasAttachedUes() const { return getAttachedUesArraySize() > 0; }

    void clearAttachedUes() { setAttachedUesArraySize(0); }

    void setAttachedUesVector(const std::vector<MacNodeId>& ues)
    {
        setAttachedUesArraySize(ues.size());
        for (size_t i = 0; i < ues.size(); i++)
            setAttachedUes(i, ues[i]);
    }

    std::vector<MacNodeId> getAttachedUesVector() const
    {
        std::vector<MacNodeId> ues(getAttachedUesArraySize());
        for (size_t i = 0; i < ues.size(); i++)
            ues[i] = getAttachedUes(i);
        return ues;
    }

    bool hasEndToEndSinr() const { return getEndToEndSinrValid(); }

    void clearEndToEndSinr()
    {
        setEndToEndSinrArraySize(0);
        setEndToEndSinrValid(false);
    }

    void setEndToEndSinrVector(const std::vector<double>& sinr)
    {
        setEndToEndSinrArraySize(sinr.size());
        for (size_t i = 0; i < sinr.size(); i++)
            setEndToEndSinr(i, sinr[i]);
        setEndToEndSinrValid(true);
    }

    std::vector<double> getEndToEndSinrVector() const
    {
        std::vector<double> sinr(getEndToEndSinrArraySize());
        for (size_t i = 0; i < sinr.size(); i++)
            sinr[i] = getEndToEndSinr(i);
        return sinr;
    }

    bool hasGatewayReceptionResult() const { return getGatewayReceptionResultValid(); }

    void setGatewayReceptionResultInfo(bool result)
    {
        setGatewayReceptionResult(result);
        setGatewayReceptionResultValid(true);
    }

    void clearGatewayReceptionResult()
    {
        setGatewayReceptionResult(false);
        setGatewayReceptionResultValid(false);
    }
}}

cplusplus(cc) {{
NtnAirFrame *NtnAirFrame::convert(AirFrame *frame, omnetpp::simtime_t duration)
{
    auto *ntnFrame = new NtnAirFrame(frame->getName(), frame->getKind());
    ntnFrame->AirFrame::operator=(*frame);
    ntnFrame->setAdditionalInfo(*omnetpp::check_and_cast<UserControlInfo *>(frame->getControlInfo()));
    ntnFrame->setOriginalTransmissionTime(omnetpp::simTime());
    ntnFrame->setTransmissionDuration(duration);
    delete frame;
    return ntnFrame;
}
}}
