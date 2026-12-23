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

package simu5g.ntn.stack.rlc.um;

import simu5g.stack.rlc.um.NrRlcUmRxEntity;

//
// The receiving side of ~NtnNrRlcUmEntity. In a satellite cell
// ntnReassemblyTimer replaces t_Reassembly, which still applies in a terrestrial
// cell.
//
simple NtnNrRlcUmRxEntity extends NrRlcUmRxEntity
{
    parameters:
        @class("NtnNrRlcUmRxEntity");
        string ntnBinderModule = default("ntnBinder");

        // If negative, the shortest allowed that covers a round trip of the cell for each
        // transmission of H-ARQ (TR 38.821, 7.2.2.1): 2200 ms for GEO. If no H-ARQ process has
        // feedback for the data received, as in the downlink by default, it is t_Reassembly
        double ntnReassemblyTimer @unit(s) = default(-1s);
}
