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
import simu5g.ntn.stack.NtnServiceLinkNic;

//
// A transparent (bent-pipe) satellite: it relays the frames between the feeder
// link, to the ~NtnGateway, and the service link, to the UEs. It is an analog
// repeater: it retransmits a frame while it is still receiving it, whatever the
// frame contains.
//
module Satellite
{
    parameters:
        @networkNode;
        @labels(node,wireless-node);
        @display("i=device/satellite;bgb=500,400");
        string canvasImage = default("device/satellite_vs"); // The icon that INET's network node visualizers show
        int macNodeId = default(31744 + simu5g_seq("Satellite_macNodeId")); // In the range reserved for satellites
        mobility.updateFromDisplayString = default(false); // The position is a geographic one: that of the icon must not replace it
        relay.macNodeId = this.macNodeId;
        *.radio.transparentRelay = true;
    gates:
        input serviceLinkRadioIn @directIn;
        input feederLinkRadioIn @directIn;
    submodules:
        mobility: <> like IMobility {
            @display("p=70,70;is=s");
        }
        serviceNic: NtnServiceLinkNic {
            @display("p=150,300");
        }
        relay: NtnRelay {
            @display("p=250,180");
        }
        feederNic: NtnFeederLinkNic {
            @display("p=350,300");
        }
    connections:
        serviceNic.upperLayerOut --> relay.leftNicIn;
        serviceNic.upperLayerIn <-- relay.leftNicOut;
        serviceNic.radioIn <-- serviceLinkRadioIn;
        feederNic.upperLayerOut --> relay.rightNicIn;
        feederNic.upperLayerIn <-- relay.rightNicOut;
        feederNic.radioIn <-- feederLinkRadioIn;
}

//
// A geostationary satellite.
//
module GeoSatellite extends Satellite
{
    parameters:
        mobility.typename = default("GeoSatMobility");
        *.antennaModelType = default("GeoNtnPlatformAntennaModel");
}

//
// A satellite in low Earth orbit, at an altitude of 600 km.
//
module Leo600Satellite extends Satellite
{
    parameters:
        mobility.typename = default("LeoSatMobility");
        *.antennaModelType = default("Leo600NtnPlatformAntennaModel");
}

//
// A satellite in low Earth orbit, at an altitude of 1200 km.
//
module Leo1200Satellite extends Satellite
{
    parameters:
        mobility.typename = default("LeoSatMobility");
        *.antennaModelType = default("Leo1200NtnPlatformAntennaModel");
}
