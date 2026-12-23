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

package simu5g.simulations.nr.ntn_smoke;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.networklayer.ipv4.RoutingTableRecorder;
import inet.node.ethernet.Eth10G;
import inet.node.inet.Router;
import inet.node.inet.StandardHost;
import simu5g.common.binder.Binder;
import simu5g.common.carrierAggregation.CarrierAggregation;
import simu5g.corenetwork.bearerConfigurator.BearerConfigurator;
import simu5g.corenetwork.coreControl.CoreControl;
import simu5g.nodes.Upf;
import simu5g.ntn.binder.NtnBinder;
import simu5g.ntn.mobility.georeference.GeographicReferenceSystem;
import simu5g.ntn.nodes.NtnGNodeB;
import simu5g.ntn.nodes.NtnGateway;
import simu5g.ntn.nodes.NtnNrUe;
import simu5g.ntn.phy.medium.NtnRadioMedium;
import simu5g.ntn.visualizer.IWorldMapVisualizer;

//
// The part that the networks of this folder have in common: a 5G standalone
// network whose only cell is served through a transparent satellite. The
// satellite is added by the networks that extend this one.
//
network NtnBase
{
    parameters:
        int numUe = default(1);
        radioMedium.numCarriers = carrierAggregation.numComponentCarriers;
        **.cellularNic.hasSdap = default(true); // The gNodeB connects to a 5G core
        @display("i=block/network2;bgb=1000,600;bgi=background/pisa");
    submodules:
        routingRecorder: RoutingTableRecorder {
            @display("p=50,75;is=s");
        }
        configurator: Ipv4NetworkConfigurator {
            @display("p=50,125;is=s");
        }
        binder: Binder {
            @display("p=50,175;is=s");
        }
        ntnBinder: NtnBinder {
            @display("p=50,225;is=s");
        }
        coreControl: CoreControl {
            @display("p=50,275;is=s");
        }
        bearerConfigurator: BearerConfigurator {
            @display("p=50,325;is=s");
        }
        carrierAggregation: CarrierAggregation {
            @display("p=50,375;is=s");
        }
        radioMedium: NtnRadioMedium {
            @display("p=50,475;is=s");
        }
        geoRef: GeographicReferenceSystem {
            @display("p=50,425;is=s");
        }
        server: StandardHost {
            @display("p=180,120;is=n;i=device/server");
        }
        router: Router {
            @display("p=300,120;i=device/smallrouter");
        }
        upf: Upf {
            @display("p=430,120");
        }
        iUpf: Upf {
            @display("p=580,120");
        }
        gnb: NtnGNodeB {
            @display("p=720,250;is=vl");
        }
        ntnGateway: NtnGateway {
            @display("p=720,390");
        }
        ue[numUe]: NtnNrUe {
            @display("p=720,510");
        }
        worldMapVisualizer: <default("WorldMapVisualizer")> like IWorldMapVisualizer if typename != "" { // Open it in Qtenv to see the satellites on a map
            @display("p=50,575;is=s");
        }
    connections:
        server.pppg++ <--> Eth10G <--> router.pppg++;
        router.pppg++ <--> Eth10G <--> upf.dnPppg;
        upf.pppg++ <--> Eth10G <--> iUpf.pppg++;
        iUpf.pppg++ <--> Eth10G <--> gnb.ppp;
        gnb.ntn <--> ntnGateway.gnbLink;
}
