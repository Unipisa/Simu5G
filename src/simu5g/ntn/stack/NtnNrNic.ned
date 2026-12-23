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

package simu5g.ntn.stack;

import simu5g.stack.NrNicEnb;

//
// The NR NIC of a gNodeB that serves its cell through a transparent satellite
// (~NtnGNodeB). The frames travel over the ntnIn and ntnOut gates instead of the
// radio.
//
module NtnNrNic extends NrNicEnb
{
    parameters:
        ip2nic.typename = default("NtnIp2Nic");
        mac.typename = default("NtnNrMacGnb");
        phy.typename = default("NtnPhyGnb");

        // The timers of the bearers cover the round trip of a satellite cell
        rrc.bearerManagement.nrRlcAmEntityModuleType = default("simu5g.ntn.stack.rlc.NtnNrRlcAmEntity");
        rrc.bearerManagement.nrRlcUmEntityModuleType = default("simu5g.ntn.stack.rlc.NtnNrRlcUmEntity");
        rrc.bearerManagement.t301 = default(2000ms);    // The longest of TS 38.331
    gates:
        input ntnIn;     // From the NTN gateway
        output ntnOut;   // To the NTN gateway
    connections:
        ntnIn --> phy.ntnIn;
        ntnOut <-- phy.ntnOut;
}
