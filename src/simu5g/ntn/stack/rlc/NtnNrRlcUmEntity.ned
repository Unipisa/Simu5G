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

package simu5g.ntn.stack.rlc;

import simu5g.stack.rlc.NrRlcUmEntity;

//
// The RLC UM entity of a bearer that can be carried through a transparent
// satellite. It is ~NrRlcUmEntity with a reassembly timer that covers the round
// trips of H-ARQ in a satellite cell (see ~NtnNrRlcUmRxEntity).
//
module NtnNrRlcUmEntity extends NrRlcUmEntity
{
    parameters:
        rx.typename = default("simu5g.ntn.stack.rlc.um.NtnNrRlcUmRxEntity");
}
