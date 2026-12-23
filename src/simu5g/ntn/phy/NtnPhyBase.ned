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

package simu5g.ntn.phy;

import simu5g.stack.phy.PhyBase;

//
// The PHY of a radio of the nodes that relay the frames of a transparent
// satellite path: the satellite, which has one on the feeder link and one on the
// service link, and the NTN gateway, which has one on the feeder link. The PHYs
// at the ends of the path are ~NtnPhyGnb and ~NtnPhyUe.
//
// It passes the frames it receives to the other side of the node, and sends
// those that come from there with the power of its antenna, to the gateway or
// satellite of the frame's cell, or to the UEs. The satellite measures the first
// hop of a path and writes the SINR in the frame. The gateway combines it with
// the second hop and decides, with the receiver of its own radio, whether an
// uplink frame is received, for the gNodeB. In the same way it measures the
// reference signals of the UEs.
//
simple NtnPhyBase extends PhyBase
{
    parameters:
        @class("NtnPhyBase");
        string linkType @enum("feeder","service");    // The link the radio is on: feeder, between gateway and satellite, or service, between satellite and UEs
        string ntnBinderModule = default("ntnBinder");
        string antennaModelModule = default("^.antennaModel"); // The antenna the radio uses on the link
        isNr = default(true);

        // Whether a frame takes the time that light needs to cross the hop. Without, a hop
        // is instantaneous, which tells the effects of the delay from those of the channel.
        bool useGeometricPropagationDelay = default(true);

        // Largest propagation delay accepted on a hop: a longer one is an error, as a node
        // is probably misplaced. 0s disables the check. The default covers a GEO satellite
        // at the horizon (about 41700 km, 139 ms).
        double maxHopPropagationDelay @unit(s) = default(150ms);

        // The geometry of a hop is logged when it is first used, and whenever its delay has
        // changed by more than this since the last time. 0s logs it at every frame.
        double propagationDelayReportThreshold @unit(s) = default(0.1ms);

        @signal[ntnHopPropagationDelay];
        @statistic[ntnHopPropagationDelay](title="Propagation delay of the hops this radio transmits on"; unit="s"; source="ntnHopPropagationDelay"; record=mean,min,max,vector);
        @signal[ntnHopSlantRange];
        @statistic[ntnHopSlantRange](title="Slant range of the hops this radio transmits on"; unit="m"; source="ntnHopSlantRange"; record=mean,min,max,vector);
        @signal[ntnFrameOutOfCoverage](type=unsigned long);
        @statistic[ntnFrameOutOfCoverage](title="Frames not sent, as the satellite was below the lowest elevation of the cell"; source="ntnFrameOutOfCoverage"; record=count);
}
