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

package simu5g.ntn.binder;

//
// Global holder of the NTN-specific network state, separate from the core ~Binder.
//
// It keeps the NTN gateways and satellites, and which of them each gNodeB
// serves its cell through, and computes the round-trip delays of that path.
//
// Every network with NTN nodes declares one instance, normally named
// 'ntnBinder' next to the ~Binder. The module is a passive state container with
// no events, signals or statistics.
//
simple NtnBinder
{
    parameters:
        string binderModule = default("binder");
        @display("i=block/cogwheel");
}
