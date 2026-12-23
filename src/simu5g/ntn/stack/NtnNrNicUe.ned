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

import simu5g.ntn.phy.antennamodel.IAntennaModel;
import simu5g.stack.NrNicUe;

//
// The NIC of a UE that can be served through a transparent satellite, on its NR
// leg. The LTE leg is that of ~NrNicUe.
//
// The feedback generator of the NR leg serves the terrestrial cells only: in a
// satellite cell the PHY reports the CQI (see ~NtnPhyUe).
//
module NtnNrNicUe extends NrNicUe
{
    parameters:
        string ntnAntennaModelType = default("IsotropicAntennaModel"); // Type of the antenna on the service link
        nrMac.typename = default("NtnNrMacUe");
        nrPhy.typename = default("NtnPhyUe");
        rrc.nrConnectionControl.typename = default("NtnConnectionControlUe");

        // The timers of the bearers cover the round trip of a satellite cell
        rrc.bearerManagement.nrRlcAmEntityModuleType = default("simu5g.ntn.stack.rlc.NtnNrRlcAmEntity");
        rrc.bearerManagement.nrRlcUmEntityModuleType = default("simu5g.ntn.stack.rlc.NtnNrRlcUmEntity");
        rrc.bearerManagement.t301 = default(2000ms);    // The longest of TS 38.331
    submodules:
        ntnAntennaModel: <ntnAntennaModelType> like IAntennaModel {
            @display("p=690,850");
        }
}
