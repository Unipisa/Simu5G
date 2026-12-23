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

import inet.node.contract.INetworkNode;
import simu5g.ntn.mobility.satellite.SatelliteInserter.SatelliteInserter;

//
// A 5G standalone network whose only cell is served through a transparent LEO
// satellite, which moves along its orbit. ~SatelliteInserter creates the satellites
// listed in a TLE file. It puts each one in the vector of its constellation, or in
// leoSatellite if it belongs to none of those below.
//
network NtnLeo extends NtnBase
{
    parameters:
        string satelliteType = default("simu5g.ntn.nodes.Leo600Satellite");
        satelliteInserter.satelliteModuleType = this.satelliteType;
    submodules:
        satelliteInserter: SatelliteInserter {
            @display("p=50,525;is=s");
        }
        leoSatellite[0]: <default(satelliteType)> like INetworkNode {
            @display("p=900,300");
        }
        leoSTARLINK[0]: <default(satelliteType)> like INetworkNode {
            @display("p=900,330");
        }
        leoIRIDIUM[0]: <default(satelliteType)> like INetworkNode {
            @display("p=900,360");
        }
        leoONEWEB[0]: <default(satelliteType)> like INetworkNode {
            @display("p=900,390");
        }
        leoORBCOMM[0]: <default(satelliteType)> like INetworkNode {
            @display("p=900,420");
        }
        leoGLOBALSTAR[0]: <default(satelliteType)> like INetworkNode {
            @display("p=900,450");
        }
        leoSPACEBEE[0]: <default(satelliteType)> like INetworkNode {
            @display("p=900,480");
        }
        leoSPACEBEENZ[0]: <default(satelliteType)> like INetworkNode {
            @display("p=900,510");
        }
}
