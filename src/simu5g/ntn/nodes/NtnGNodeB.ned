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

package simu5g.ntn.nodes;

import simu5g.nodes.gNodeB;
import simu5g.ntn.stack.NtnFronthaulNic;

//
// A gNodeB that serves its cell through a transparent (bent-pipe) satellite. It
// is wired to an ~NtnGateway, which has the radio on the feeder link to the
// ~Satellite; its UEs are of type ~NtnNrUe.
//
module NtnGNodeB extends gNodeB
{
    parameters:
        int ntnGatewayId;    // macNodeId of the cell's gateway, the one the gNodeB is connected to
        int satelliteId;     // macNodeId of the cell's satellite

        // The lowest elevation at which the cell uses its satellite. It sets the longest links of
        // the cell, and with them its longest round-trip delay. A frame is lost if its link is
        // longer: there is no service while the satellite is lower than this. The default is that
        // of TR 38.821, 6.1.1. From 0 to 90 degrees
        double ntnMinElevation @unit(deg) = default(10deg);

        // A satellite lower than this is an error: it is misplaced, or it has no position yet
        double ntnMinSatelliteAltitude @unit(m) = default(100km);

        // The environment of the UEs, one of those of TR 38.811. URBAN_MACROCELL is not valid: it is in
        // the list as the default of ~eNodeB, which is checked before being replaced
        scenario @enum(NTN_OPEN,NTN_RURAL,NTN_SUBURBAN,NTN_URBAN,NTN_DENSE_URBAN,URBAN_MACROCELL,-,-,-,-) = default("NTN_RURAL");

        cellularNic.typename = default("NtnNrNic");
    gates:
        inout ntn;    // To the NTN gateway
    submodules:
        ntnIf: NtnFronthaulNic {
            @display("p=1400,520");
        }
    connections:
        ntnIf.phys <--> ntn;
        ntnIf.upperLayerOut --> cellularNic.ntnIn;
        ntnIf.upperLayerIn <-- cellularNic.ntnOut;
}
