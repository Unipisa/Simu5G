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

import simu5g.stack.phy.PhyEnb;

//
// The PHY of a gNodeB that serves its cell through a transparent satellite. It
// exchanges the frames with the NTN gateway, over a wired connection, and has no
// radio on the path: the gateway decides whether an uplink frame is received.
//
// The CQI is measured on reference signals that cross the path: the UEs measure
// the downlink on the CSI-RS and report it, the gateway measures the uplink on
// the SRS of the UEs. So a CQI is always at least half a round trip old when the
// gNodeB learns it. These signals take no radio resources.
//
// The beacons and the CSI-RS reach the UEs attached to the cell only.
//
simple NtnPhyGnb extends PhyEnb
{
    parameters:
        @class("NtnPhyGnb");
        int csiRsPeriod @unit(tti) = default(10tti); // Period of the CSI-RS; 0 for none, which leaves the downlink without CQI
        int srsPeriod @unit(tti) = default(10tti);   // Period of the SRS of the cell's UEs; 0 for none, which leaves the uplink without CQI
    gates:
        input ntnIn;
        output ntnOut;
}
