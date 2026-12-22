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

import inet.mobility.contract.IMobility;
import simu5g.ntn.stack.NtnFeederLinkNic;
import simu5g.ntn.stack.NtnFronthaulNic;

//
// The ground gateway of a transparent satellite path. It relays the frames
// between an ~NtnGNodeB, over a wired connection, and a ~Satellite, over the
// feeder link.
//
module NtnGateway
{
    parameters:
        @networkNode;
        @labels(node);
        @display("i=device/receiverdish;bgb=500,400");
        int macNodeId = default(30720 + simu5g_seq("NtnGateway_macNodeId")); // In the range reserved for NTN gateways
        feederNic.antennaModelType = default("GatewayAntennaModel");
        relay.macNodeId = this.macNodeId;
    gates:
        inout gnbLink;                    // To the gNodeB
        input feederLinkRadioIn @directIn;
    submodules:
        mobility: <default("StationaryMobility")> like IMobility {
            @display("p=70,70;is=s");
        }
        gnbNic: NtnFronthaulNic {
            @display("p=150,300");
        }
        relay: NtnRelay {
            @display("p=250,180");
        }
        feederNic: NtnFeederLinkNic {
            @display("p=350,300");
        }
    connections:
        gnbNic.phys <--> gnbLink;
        gnbNic.upperLayerOut --> relay.leftNicIn;
        gnbNic.upperLayerIn <-- relay.leftNicOut;
        feederNic.upperLayerOut --> relay.rightNicIn;
        feederNic.upperLayerIn <-- relay.rightNicOut;
        feederNic.radioIn <-- feederLinkRadioIn;
}
