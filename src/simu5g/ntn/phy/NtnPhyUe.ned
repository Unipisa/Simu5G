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

import simu5g.stack.phy.PhyUe;

//
// The NR PHY of a UE that can be served through a transparent satellite. The
// frames for a cell of an ~NtnGNodeB leave towards the satellite of the cell,
// and the frames that arrive from it are received over both hops of the path.
// The UE measures the CSI-RS of the cell and reports the CQI, and sends the SRS
// with the period that the cell tells (see ~NtnPhyGnb).
// With a terrestrial cell it works as ~PhyUe.
//
// The UE measures a satellite cell on its beacons, as the mean over the resource
// blocks of the SINR in dB over both hops, which includes the noise that the
// satellite relays from the feeder link. It is the quantity that ~PhyUe measures
// for a terrestrial cell, so cells of the two kinds can be compared, and the
// thresholds of ~ConnectionControlUe (minRssi, hysteresis) apply to both. It
// stands for the SS-SINR of TS 38.215, 5.1.5, with these simplifications:
// - it is an average of values in dB, where SS-SINR is a ratio of linear averages;
// - it covers the whole carrier, and not only the resource blocks of the SSB;
// - there is no interference on the satellite links, so it is actually a SNR;
// - each beacon is used by itself, without the layer 3 filtering and the
//   timeToTrigger of TS 38.331, 5.5.3.2 and 5.5.4.
//
// A UE that starts in a satellite cell ignores the beacons of the other cells
// until it has received one of its own, which takes at least half a round trip:
// a handover (event A3 of TS 38.331, 5.5.4.4) needs a measurement of both cells.
// So a UE that starts out of the coverage of its satellite stays in its cell: the
// selection of another one after a radio link failure is not modeled.
//
simple NtnPhyUe extends PhyUe
{
    parameters:
        @class("NtnPhyUe");
        string ntnBinderModule = default("ntnBinder");
        string ntnAntennaModelModule = default("^.ntnAntennaModel"); // The antenna the UE uses on the service link

        double targetBler = default(0.001); // Of the CQI that the UE reports; like the parameter of ~PhyEnb, which is that of the uplink

        // The propagation delay of the hop to the satellite: the parameters have the names,
        // the defaults and the meaning of those of ~NtnPhyBase, so that one assignment with
        // a wildcard configures every radio of the path.
        bool useGeometricPropagationDelay = default(true);
        double maxHopPropagationDelay @unit(s) = default(150ms);
        double propagationDelayReportThreshold @unit(s) = default(0.1ms);

        @signal[ntnHopPropagationDelay];
        @statistic[ntnHopPropagationDelay](title="Propagation delay of the hops this radio transmits on"; unit="s"; source="ntnHopPropagationDelay"; record=mean,min,max,vector);
        @signal[ntnHopSlantRange];
        @statistic[ntnHopSlantRange](title="Slant range of the hops this radio transmits on"; unit="m"; source="ntnHopSlantRange"; record=mean,min,max,vector);
        @signal[ntnFrameOutOfCoverage](type=unsigned long);
        @statistic[ntnFrameOutOfCoverage](title="Frames not sent, as the satellite was below the lowest elevation of the cell"; source="ntnFrameOutOfCoverage"; record=count);
}
