//
//                  Simu5G
//
// Copyright (C) 2026 Andras Varga (OpenSim Ltd)
//
// This file is part of a software released under the license included in file
// "license.pdf". Please read LICENSE and README files before using it.
// The above files and the present reference are part of the software itself,
// and cannot be removed from it.
//

#ifndef _GTP_TUNNEL_H_
#define _GTP_TUNNEL_H_

#include <map>
#include <ostream>

#include <inet/common/packet/Message.h>
#include <inet/common/packet/Packet.h>
#include <inet/networklayer/common/Icmpv4ErrorTag_m.h>
#include <inet/networklayer/common/L3Address.h>

#include "simu5g/common/LteTypes.h"
#include "simu5g/common/SessionTag_m.h"
#include "simu5g/corenetwork/gtp/GtpUserMsg_m.h"

namespace simu5g {

/**
 * A fully qualified TEID (F-TEID, TS 29.244): the transport address of the
 * receiving end of a GTP-U tunnel, and the TEID that end allocated. The sending
 * end addresses its G-PDUs with it.
 */
struct FTeid
{
    inet::L3Address address;
    Teid teid = TEID_NONE;

    bool isSet() const { return teid != TEID_NONE; }
};

inline std::ostream& operator<<(std::ostream& os, const FTeid& fteid)
{
    return os << fteid.address.str() << "/teid=" << fteid.teid;
}

/**
 * The session a GTP-U tunnel belongs to -- the UE's PDN connection under an EPC, its
 * PDU session under a 5G core -- as the ends of the tunnel know it: the session's UE,
 * by its node id on each stack, and the session id.
 */
struct SessionRef
{
    MacNodeId lteNodeId = NODEID_NONE;
    MacNodeId nrNodeId = NODEID_NONE;
    SessionId id = SessionId(0);
};

inline bool operator<(const SessionRef& a, const SessionRef& b)
{
    if (a.lteNodeId != b.lteNodeId)
        return a.lteNodeId < b.lteNodeId;
    if (a.nrNodeId != b.nrNodeId)
        return a.nrNodeId < b.nrNodeId;
    return a.id < b.id;
}

inline bool operator==(const SessionRef& a, const SessionRef& b)
{
    return a.lteNodeId == b.lteNodeId && a.nrNodeId == b.nrNodeId && a.id == b.id;
}

inline std::ostream& operator<<(std::ostream& os, const SessionRef& session)
{
    return os << "session " << session.id << " of UE " << session.lteNodeId << "/" << session.nrNodeId;
}

/**
 * An address prefix. The UE addresses that belong to a session are given as a list
 * of these (see CoreControl::SessionPlan); a full-length prefix names one address.
 */
struct AddressPrefix
{
    inet::L3Address prefix;
    int length = 0;

    AddressPrefix() {}
    AddressPrefix(const inet::L3Address& prefix, int length) : prefix(prefix), length(length) {}
    bool matches(const inet::L3Address& address) const { return address.getType() == prefix.getType() && address.matches(prefix, length); }
};

inline std::ostream& operator<<(std::ostream& os, const AddressPrefix& p)
{
    return os << p.prefix.str() << "/" << p.length;
}

/**
 * What a tunnel end keeps of the session a tunnel ending there belongs to: the
 * session, and its type, which the session's establishment told the tunnel end
 */
struct TunnelSession
{
    SessionRef ref;
    SessionType type = IP_V4;
};

/**
 * Tells the modules after a tunnel end which session, and so which UE, a datagram
 * that arrived on the tunnel belongs to, and the session's type (see SessionTag).
 */
inline void attachSessionTag(inet::Packet *datagram, const TunnelSession& session)
{
    auto tag = datagram->addTag<SessionTag>();
    tag->setSessionId(session.ref.id);
    tag->setLteNodeId(session.ref.lteNodeId);
    tag->setNrNodeId(session.ref.nrNodeId);
    tag->setSessionType(session.type);
}

/**
 * The N6 end of an Unstructured session at its anchor UPF: a point-to-point tunnel
 * based on UDP/IP to the application server (TS 29.561 9.2). The session's address
 * on N6 is the source of its uplink datagrams and the destination of its downlink
 * ones; the UPF receives the downlink on localPort and sends the uplink to the
 * server's address and port.
 */
struct N6Tunnel
{
    inet::L3Address sessionAddress;
    int localPort = -1;
    inet::L3Address serverAddress;
    int serverPort = -1;
};

inline std::ostream& operator<<(std::ostream& os, const N6Tunnel& tunnel)
{
    return os << "[" << tunnel.sessionAddress.str() << "]:" << tunnel.localPort << " <-> [" << tunnel.serverAddress.str() << "]:" << tunnel.serverPort;
}

/**
 * The uplink tunnels of a session, for a base station to send the UE's traffic
 * into the core network through: to the anchor UPF/PGW, and to each MEC host UPF of
 * the anchor's core network, by the address of that UPF.
 */
struct UplinkTunnels
{
    FTeid anchor;
    std::map<inet::L3Address, Teid> mecHosts;
    bool toUpf = false;   // the anchor is a UPF (5GC): the G-PDUs carry a PDU Session Container
};

/**
 * A session's resources at a base station: the session and its type, its uplink
 * tunnels into the core network, and the base station's downlink F-TEID, under which
 * the session's downlink -- from the core network, or forwarded by a handover source
 * over X2-U -- enters the node (see ConnectionControlEnb::sessionTunnelSetup()).
 */
struct SessionResource
{
    SessionRef ref;
    SessionType type = IP_V4;
    UplinkTunnels uplink;
    FTeid dl;
};

/**
 * The GTP-U header of a G-PDU (TS 29.281) that carries a T-PDU of the given length on
 * the tunnel with the given TEID; with a PDU Session Container that carries the QFI
 * (TS 38.415), unless container is PDU_SESSION_CONTAINER_NONE.
 */
inline inet::Ptr<GtpUserMsg> makeGtpUserHeader(Teid teid, Qfi qfi, PduSessionContainerType container, inet::B tpduLength)
{
    auto header = inet::makeShared<GtpUserMsg>();
    header->setTeid(teid);
    header->setQfi(qfi);
    header->setPduSessionContainer(container);
    inet::B headerLength = gtpUserHeaderLength(container);
    header->setChunkLength(headerLength);
    header->setLengthField((headerLength - inet::B(8) + tpduLength).get());
    return header;
}

/**
 * Stops the simulation when UDP hands a GTP-U module an error indication: an ICMP
 * error came back for a G-PDU the module sent, so its tunnel peer was not reached.
 */
[[noreturn]] inline void throwTunnelPeerNotReached(const inet::Indication *indication)
{
    std::string cause;
    if (const auto& icmpError = indication->findTag<inet::Icmpv4ErrorInd>())
        cause = " (type " + std::to_string(icmpError->getType()) + ", code " + std::to_string(icmpError->getCode()) + ")";
    throw omnetpp::cRuntimeError("A GTP-U packet sent by this module did not reach its tunnel peer: UDP reported an ICMP error%s. "
            "Check the routes between the nodes of the core network, and their GTP-U ports (localPort, tunnelPeerPort)", cause.c_str());
}

} //namespace

#endif
