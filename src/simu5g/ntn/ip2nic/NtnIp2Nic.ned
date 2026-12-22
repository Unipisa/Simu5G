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

package simu5g.ntn.ip2nic;

import simu5g.stack.ip2nic.Ip2Nic;

//
// The ~Ip2Nic of an ~NtnGNodeB. It also associates the gNodeB with its gateway and
// its satellite in the ~NtnBinder, and logs the round-trip delays of the cell.
//
simple NtnIp2Nic extends Ip2Nic
{
    parameters:
        @class("NtnIp2Nic");
        string ntnBinderModule = default("ntnBinder");
}
